using System;
using System.Drawing;
using System.IO;
using System.Threading.Tasks;
using System.Windows.Forms;

internal sealed class BuildWindow : Form
{
    private readonly Installer installer;
    private readonly CheckBox comfortDefaults = new CheckBox();
    private readonly Label status = new Label();
    private readonly Panel actions = new Panel();
    private bool busy;

    private void Section(string text, int y)
    {
        var title = new Label {
            Text = text, ForeColor = Color.FromArgb(25, 42, 58),
            Font = new Font("Segoe UI", 11, FontStyle.Bold),
            Bounds = new Rectangle(22, y, 540, 26)
        };
        actions.Controls.Add(title);
    }

    private void Row(string title, string note, int y, EventHandler action)
    {
        var button = new Button {
            Text = title, UseVisualStyleBackColor = true, Bounds = new Rectangle(22, y, 174, 42)
        };
        button.Click += action;
        var caption = new Label {
            Text = note, TextAlign = ContentAlignment.MiddleLeft,
            Bounds = new Rectangle(212, y - 3, 353, 48)
        };
        actions.Controls.Add(button);
        actions.Controls.Add(caption);
    }

    internal BuildWindow(Installer program)
    {
        installer = program;
        Text = "Dying Light VR   /   Build 24";
        AutoScaleDimensions = new SizeF(96, 96);
        AutoScaleMode = AutoScaleMode.Dpi;
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        ClientSize = new Size(588, 522);
        Font = new Font("Segoe UI", 10);
        BackColor = Color.White;
        actions.Bounds = new Rectangle(0, 0, 588, 438);
        Controls.Add(actions);

        Section("First time on this PC", 16);
        Row("Set up 1.2.7", "Download and verify the official files, then open the launcher. Choose Install.", 49, Prepare);
        Section("Already have 1.2.7 or Builds 01 to 23", 111);
        comfortDefaults.Text = "Reset VR Comfort, HUD angle and Desktop Camera to Build 24 defaults";
        comfortDefaults.Bounds = new Rectangle(22, 140, 540, 26);
        actions.Controls.Add(comfortDefaults);
        actions.Controls.Add(new Label {
            Text = "Leave unchecked to keep edits. Desktop FOV moves from 90 to 100 degrees. The pre-23 HUD limit moves from 15 to 1.",
            Bounds = new Rectangle(42, 168, 527, 44)
        });
        Row("Apply Build 24", "Close the game and launcher in VR mode. Select DyingLightGame.exe to apply the patch.", 212,
            delegate { Change(false); });
        Row("Open launcher", "Includes Desktop Camera, Launch in VR and Launch Flat. Skip Repair and Update.", 268,
            delegate { try { installer.OpenLauncher(); } catch (Exception ex) { ShowError(ex); } });
        Section("Rollback", 331);
        Row("Restore 1.2.7", "Restore the files, settings and controls saved before the first patch.", 363,
            delegate { Change(true); });
        status.Bounds = new Rectangle(0, 438, 588, 84);
        status.Padding = new Padding(22, 5, 22, 5);
        status.TextAlign = ContentAlignment.MiddleLeft;
        status.BackColor = Color.FromArgb(232, 240, 248);
        status.Text = "Run 1.2.7 in VR once before applying Build 24. After a 1.2.7 Repair, close the launcher and apply Build 24 again. A friend on a monitor only needs 1.2.7 and Launch Flat.";
        Controls.Add(status);
        FormClosing += delegate(object sender, FormClosingEventArgs e) {
            if (busy && e.CloseReason == CloseReason.UserClosing) e.Cancel = true;
        };
    }

    private void ShowError(Exception error)
    {
        status.Text = "Could not finish. " + error.Message;
        MessageBox.Show(this, error.Message, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
    }

    private void Working(bool active)
    {
        busy = active;
        actions.Enabled = !active;
        UseWaitCursor = active;
    }

    private async void Prepare(object sender, EventArgs e)
    {
        Working(true);
        try {
            var progress = new Progress<string>(text => status.Text = text);
            await Task.Run(() => installer.Prepare(((IProgress<string>)progress).Report));
            installer.OpenLauncher(true);
            status.Text = "Choose Install in the launcher. For VR, launch once, close the game and launcher, then choose Apply Build 24 here.";
        }
        catch (Exception ex) { ShowError(ex); }
        finally { Working(false); }
    }

    private async void Change(bool restore)
    {
        using (var select = new OpenFileDialog {
            Title = "Select DyingLightGame.exe in your Dying Light folder",
            Filter = "Dying Light (DyingLightGame.exe)|DyingLightGame.exe",
            CheckFileExists = true, RestoreDirectory = true
        })
        {
            if (select.ShowDialog(this) != DialogResult.OK) return;
            var root = Path.GetDirectoryName(select.FileName);
            if (restore && MessageBox.Show(this, "Restore the saved 1.2.7 files and settings in " + root + "?",
                Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question, MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                return;
            Working(true);
            try {
                status.Text = "Checking the selected installation and backup...";
                bool useDefaults = !restore && comfortDefaults.Checked;
                status.Text = await Task.Run(() => installer.Apply(root, restore, useDefaults));
                comfortDefaults.Checked = false;
            }
            catch (Exception ex) { ShowError(ex); }
            finally { Working(false); }
        }
    }

    [STAThread]
    private static int Main(string[] args)
    {
        try {
            var program = new Installer();
            if (args.Length == 1 && args[0] == "--prepare") {
                program.Prepare(Console.WriteLine);
                return 0;
            }
            if (args.Length == 2 && (args[0] == "--install" || args[0] == "--install-defaults" || args[0] == "--restore")) {
                string result = program.Apply(args[1], args[0] == "--restore", args[0] == "--install-defaults");
                Console.WriteLine(result);
                return 0;
            }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            using (var form = new BuildWindow(program)) {
                if (args.Length == 1 && args[0] == "--check-ui") {
                    form.Shown += delegate { form.BeginInvoke(new Action(form.Close)); };
                }
                else if (args.Length != 0) return 2;
                Application.Run(form);
            }
            return 0;
        }
        catch (Exception ex) {
            if (args.Length == 0) MessageBox.Show(ex.Message, "Build 24", MessageBoxButtons.OK, MessageBoxIcon.Error);
            else Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
