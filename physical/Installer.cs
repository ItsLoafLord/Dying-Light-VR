// Shared by the installer window and the CI command line. No script host required.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

internal sealed class Installer
{
    private const string Release = "https://github.com/bymodify-ux/Dying-Light-VR/releases/download/1.2.7/";
    private const string Launcher = "DyingLightVR_Launcher.exe";
    private static readonly string[] Files = {
        "LibOVRRT64_1.dll", @"dlvr\launcher_schema.json", @"dlvr\ovr2xr.txt", @"dlvr\binds.txt"
    };
    private static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);
    private static readonly string Bundle = AppDomain.CurrentDomain.BaseDirectory;
    private static readonly string ReleaseDir = Path.Combine(Bundle, "Launcher");

    public sealed class Manifest
    {
        public string build { get; set; }
        public string layer { get; set; }
        public string schema { get; set; }
        public string stock { get; set; }
        public string build01 { get; set; }
        public string original02 { get; set; }
        public string installer02 { get; set; }
        public string build03 { get; set; }
        public string build04 { get; set; }
        public string build05 { get; set; }
        public string build06 { get; set; }
        public string build07 { get; set; }
        public string build08 { get; set; }
        public string preview09 { get; set; }
        public string build09 { get; set; }
        public string build10 { get; set; }
        public string build11 { get; set; }
        public string build12 { get; set; }
        public string build13 { get; set; }
        public string build14 { get; set; }
        public string build15 { get; set; }
        public string build16 { get; set; }
        public string build17 { get; set; }
        public string build18 { get; set; }
        public Dictionary<string,string> upstream { get; set; }
    }

    private readonly Manifest meta;

    internal Installer()
    {
        meta = new JavaScriptSerializer().Deserialize<Manifest>(
            File.ReadAllText(Path.Combine(Bundle, "build.json"), Utf8));
        if (meta == null || meta.build != "19" || meta.upstream == null || !meta.upstream.ContainsKey(Launcher) ||
            !meta.upstream.ContainsKey("files.zip") || !meta.upstream.ContainsKey("release.txt"))
            throw new InvalidDataException("Extract the complete Build 19 ZIP to a new folder.");
    }

    private static bool Equal(string a, string b)
    {
        return !String.IsNullOrEmpty(a) && String.Equals(a, b, StringComparison.OrdinalIgnoreCase);
    }

    private static string Digest(string file, bool stock = false)
    {
        // Stock 1.2.7 records an MD5 for the original DLL. All download checks use SHA-256.
        using (HashAlgorithm hash = stock ? (HashAlgorithm)MD5.Create() : SHA256.Create())
        using (var input = File.OpenRead(file))
            return BitConverter.ToString(hash.ComputeHash(input)).Replace("-", "").ToLowerInvariant();
    }

    private static void Verify(string file, string expected)
    {
        if (!File.Exists(file) || !Equal(Digest(file), expected))
            throw new InvalidDataException("Verification failed for " + Path.GetFileName(file) +
                ". Extract the ZIP into a clean folder and retry.");
    }

    internal void Prepare(Action<string> report)
    {
        Directory.CreateDirectory(ReleaseDir);
        ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
        using (var client = new WebClient())
        {
            client.Headers[HttpRequestHeader.UserAgent] = "DyingLightVR-Build19/1.2.7";
            // The stock launcher treats release.txt as the availability signal.
            foreach (var item in meta.upstream.OrderBy(entry => entry.Key == "release.txt" ? 1 : 0))
            {
                var name = item.Key;
                if (!Regex.IsMatch(name, @"\A[a-zA-Z0-9_][a-zA-Z0-9_.-]*\z"))
                    throw new InvalidDataException("Unexpected release file name.");
                var file = Path.Combine(ReleaseDir, name);
                if (File.Exists(file))
                {
                    report("Checking " + name);
                    Verify(file, item.Value);
                    continue;
                }
                var part = file + "." + Guid.NewGuid().ToString("N") + ".part";
                try
                {
                    report("Downloading " + name + " from the official 1.2.7 release");
                    client.DownloadFile(Release + name, part);
                    Verify(part, item.Value);
                    File.Move(part, file);
                }
                finally { if (File.Exists(part)) File.Delete(part); }
            }
        }
        report("All official 1.2.7 files verified.");
    }

    internal void OpenLauncher()
    {
        var exe = Path.Combine(ReleaseDir, Launcher);
        Verify(exe, meta.upstream[Launcher]);
        Process.Start(new ProcessStartInfo(exe) { WorkingDirectory = ReleaseDir, UseShellExecute = false });
    }

    private static string ReadOptional(string file)
    {
        return File.Exists(file) ? File.ReadAllText(file, Utf8) : "";
    }

    private static string CopyPath(string folder, string item)
    {
        return Path.Combine(folder, Path.GetFileName(item));
    }

    private static void CheckBackup(string backup, string current, string stock)
    {
        if (!Equal(ReadOptional(Path.Combine(backup, "ready")).Trim(), current) ||
            !File.Exists(CopyPath(backup, Files[0])) || !Equal(Digest(CopyPath(backup, Files[0]), true), stock))
            throw new InvalidDataException("Backup does not match this installation. No files changed.");
        foreach (var item in Files)
        {
            var saved = CopyPath(backup, item);
            if (File.Exists(saved) == File.Exists(saved + ".absent"))
                throw new InvalidDataException("Incomplete original backup for " + item + ". No files changed.");
        }
    }

    private static void Snapshot(string root, string folder, string digest)
    {
        // Publish only complete snapshots. An interrupted copy cannot become the restore source.
        var temp = folder + ".partial-" + Guid.NewGuid().ToString("N");
        Directory.CreateDirectory(temp);
        foreach (var item in Files)
        {
            var source = Path.Combine(root, item);
            var saved = CopyPath(temp, item);
            if (File.Exists(source)) File.Copy(source, saved);
            else File.WriteAllText(saved + ".absent", "", Utf8);
        }
        File.WriteAllText(Path.Combine(temp, "ready"), digest, Utf8);
        Directory.Move(temp, folder);
    }

    private static void Recover(string root, string folder)
    {
        foreach (var item in Files)
        {
            var saved = CopyPath(folder, item);
            var target = Path.Combine(root, item);
            if (File.Exists(saved)) File.Copy(saved, target, true);
            else if (File.Exists(saved + ".absent")) File.Delete(target);
            else throw new InvalidDataException("Incomplete backup for " + item + ".");
        }
    }

    private static string Updated(string file, string pattern, string tail)
    {
        var retained = Regex.Replace(ReadOptional(file), pattern, "",
            RegexOptions.IgnoreCase | RegexOptions.Multiline | RegexOptions.CultureInvariant).TrimEnd();
        return (retained.Length == 0 ? "" : retained + "\r\n") + tail + "\r\n";
    }

    // Opt-in only. Unset values already inherit the defaults in the DLL and launcher.
    private static readonly string[] MovementDefaults = {
        "comfort_deadzone_stand_deg=5", "comfort_deadzone_walk_deg=5", "comfort_deadzone_sprint_deg=5",
        "comfort_stand_follow_ms=30", "comfort_walk_follow_ms=60", "comfort_sprint_follow_ms=60",
        "comfort_direction_deg=5", "comfort_body_lock=1", "comfort_body_lock_lean_cm=0",
        "comfort_straight_deg=15", "comfort_strafe_pct=100", "comfort_forced_rotation=0",
        "comfort_animation_lock=1", "comfort_stabilize_pct=100", "comfort_bob_pct=0", "comfort_sway_pct=0",
        "comfort_vr_torso=1",
        "comfort_torso_follow_pct=100",
        "comfort_torso_deadzone_deg=0",
        "comfort_torso_smoothing_ms=0",
        "comfort_torso_twist_deg=35",
        "comfort_torso_upright=1",
        "comfort_torso_grab_lock=1",
        "comfort_body_position_lock=1",
        "comfort_body_side_pct=100",
        "comfort_body_depth_pct=100",
        "comfort_body_distance_cm=18",
        "comfort_body_return_ms=120",
        "comfort_spine_share_pct=65",
        "comfort_chest_stability_ms=80",
        "comfort_jump_blend_ms=120",
        "comfort_reach_assist_cm=4",
        "comfort_elbow_stability=1",
        "comfort_body_alignment_pct=100",
        "comfort_body_alignment_return_ms=120",
        "comfort_direct_pelvis=1",
        "comfort_hip_center_pct=100",
        "comfort_chest_clearance_cm=18",
        "comfort_shared_heading=1",
        "comfort_armed_heading=1",
        "comfort_down_deg=65",
        "comfort_eye_anchor=0",
        "comfort_ground_anchor=1",
        "comfort_camera_gap_ms=80",
        "comfort_crouch_blend_ms=100",
        "comfort_forward_pct=100",
        "comfort_reuse_neutral=1",
        "comfort_early_posture=1",
        "comfort_parkour_ms=150",
        "comfort_correction_log=1",
        "comfort_motion_trace=0"
    };

    private static string Settings(string file, bool useDefaults, bool migrateEye)
    {
        string keys = "comfort_body_follows_head|comfort_turn_mode|comfort_snap_angle|comfort_snap_repeat_ms|vr_turn";
        string tail = "comfort_body_follows_head=1";
        if (useDefaults)
        {
            keys += "|" + String.Join("|", MovementDefaults.Select(item => item.Split('=')[0]));
            tail += "\r\n" + String.Join("\r\n", MovementDefaults);
        }
        else if (migrateEye)
        {
            // Build 09 persisted the old independent eye path by default.
            // Turn it off once, preserving edits on upgrades from Build 10 or later.
            keys += "|comfort_eye_anchor";
            tail += "\r\ncomfort_eye_anchor=0";
        }
        return Updated(file, @"^[ \t]*(?:" + keys + @")[ \t]*=[^\r\n]*(?:\r?\n|$)", tail);
    }

    internal string Apply(string directory, bool restore, bool useDefaults)
    {
        var root = Path.GetFullPath(directory.Trim().Trim('"'));
        if (!File.Exists(Path.Combine(root, "DyingLightGame.exe")))
            throw new InvalidDataException("Select DyingLightGame.exe in the game folder.");
        if (Process.GetProcessesByName("DyingLightGame").Length != 0 ||
            Process.GetProcessesByName("DyingLightVR_Launcher").Length != 0)
            throw new InvalidOperationException("Close Dying Light and the official VR launcher first.");
        var dir = Path.Combine(root, "dlvr");
        var backup = Path.Combine(dir, "PhysicalTurning-127-backup");
        var ready = Path.Combine(backup, "ready");
        var dll = Path.Combine(root, Files[0]);
        var record = ReadOptional(Path.Combine(dir, "launcher_installed.txt"));
        if (!Regex.IsMatch(record, @"(?m)^release=1\.2\.7\s*$") || Regex.IsMatch(record, @"(?m)^mode=flat(?:coop)?\s*$") ||
            !File.Exists(dll) ||
            File.Exists(Path.Combine(dir, "flat_off", Files[0])))
            throw new InvalidDataException("Install the official 1.2.7 release first. If the last launch was flat, launch in VR once and close the game and launcher.");

        var current = Digest(dll);
        bool hasBackup = Directory.Exists(backup);
        if (hasBackup) CheckBackup(backup, current, meta.stock);
        bool is02 = Equal(current, meta.original02) || Equal(current, meta.installer02);
        bool is03 = Equal(current, meta.build03);
        bool is04 = Equal(current, meta.build04);
        bool is05 = Equal(current, meta.build05);
        bool is06 = Equal(current, meta.build06);
        bool is07 = Equal(current, meta.build07);
        bool is08 = Equal(current, meta.build08);
        bool is09 = Equal(current, meta.preview09) || Equal(current, meta.build09);
        bool is10 = Equal(current, meta.build10);
        bool is11 = Equal(current, meta.build11);
        bool is12 = Equal(current, meta.build12);
        bool is13 = Equal(current, meta.build13);
        bool is14 = Equal(current, meta.build14);
        bool is15 = Equal(current, meta.build15);
        bool is16 = Equal(current, meta.build16);
        bool is17 = Equal(current, meta.build17);
        bool is18 = Equal(current, meta.build18);
        bool is19 = Equal(current, meta.layer);
        bool prior = is02 || is03 || is04 || is05 || is06 || is07 || is08 || is09 || is10 || is11 || is12 || is13 || is14 || is15 || is16 || is17 || is18;
        string stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss-fff");
        if (restore)
        {
            if (!hasBackup || !(prior || is19))
                throw new InvalidDataException("A complete installation of Builds 02 to 19 and its original backup are required.");
            var undo = Path.Combine(dir, "PhysicalTurning-before-restore-" + stamp);
            Snapshot(root, undo, current);
            try
            {
                Recover(root, backup);
                if (!Equal(Digest(dll, true), meta.stock)) throw new IOException("Could not verify the restored DLL.");
                Directory.Move(backup, Path.Combine(dir, "PhysicalTurning-restored-" + stamp));
            }
            catch
            {
                Recover(root, undo);
                throw;
            }
            return "Restored the original 1.2.7 files. A copy of the previous profile is in " + undo;
        }
        if (hasBackup && is19 && !useDefaults)
            return "Build 19 is already installed. Adjust your torso, movement and camera in VR Comfort.";
        if (hasBackup ? !(prior || is19 || Equal(current, meta.build01)) : !Equal(Digest(dll, true), meta.stock))
            throw new InvalidDataException("Expected official 1.2.7 or a previous build with its original backup. No files changed.");

        var newDll = Path.Combine(Bundle, Files[0]);
        var schema = Path.Combine(Bundle, "launcher_schema.json");
        Verify(newDll, meta.layer);
        Verify(schema, meta.schema);
        var cfg = Path.Combine(root, Files[2]);
        var binds = Path.Combine(root, Files[3]);
        var settings = Settings(cfg, useDefaults, is09);
        if (is19 && ReadOptional(cfg) == settings)
            return "Build 19 movement defaults already active.";
        var controls = Updated(binds, @"^[ \t]*_ACTION_ROTATE_(LEFT|RIGHT)\b[^\r\n]*(?:\r?\n|$)",
            "_ACTION_ROTATE_LEFT - -\r\n_ACTION_ROTATE_RIGHT - -");
        string previous = is19 ? "19" : is18 ? "18" : is17 ? "17" : is16 ? "16" : is15 ? "15" : is14 ? "14" : is13 ? "13" : is12 ? "12" : is11 ? "11" : is10 ? "10" : is09 ? "09" : is08 ? "08" : is07 ? "07" : is06 ? "06" : is05 ? "05" : is04 ? "04" : is03 ? "03" : is02 ? "02" : "01";
        var snapshot = hasBackup ? Path.Combine(dir, "PhysicalTurning-" + previous + "-" + stamp) : backup;
        Snapshot(root, snapshot, current);
        try
        {
            File.WriteAllText(cfg, settings, Utf8);
            if (is19) return "Build 19 movement defaults applied. Your previous settings are in " + snapshot;
            File.WriteAllText(binds, controls, Utf8);
            File.Copy(schema, Path.Combine(root, Files[1]), true);
            File.Copy(newDll, dll, true);
            Verify(dll, meta.layer);
            Verify(Path.Combine(root, Files[1]), meta.schema);
            File.WriteAllText(ready, meta.layer, Utf8);
        }
        catch
        {
            Recover(root, snapshot);
            if (hasBackup) File.WriteAllText(ready, current, Utf8);
            else Directory.Move(backup, Path.Combine(dir, "PhysicalTurning-failed-" + stamp));
            throw;
        }
        return (useDefaults ? "Build 19 installed with movement defaults." :
            is09 ? "Build 19 installed. Independent eye position switched off. Other settings kept." :
            "Build 19 installed. Saved movement settings kept.") +
            " Adjust your torso, movement and camera in VR Comfort. Skip Repair and Update.";
    }
}
