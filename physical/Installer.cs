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
        public string build19 { get; set; }
        public string build20 { get; set; }
        public string build21 { get; set; }
        public string build22 { get; set; }
        public string build23 { get; set; }
        public string physical { get; set; }
        public string legacySchema { get; set; }
        public string legacySchema23 { get; set; }
        public string[] other21 { get; set; }
        public Dictionary<string,string> upstream { get; set; }
    }

    private readonly Manifest meta;

    internal Installer()
    {
        meta = new JavaScriptSerializer().Deserialize<Manifest>(
            File.ReadAllText(Path.Combine(Bundle, "build.json"), Utf8));
        if (meta == null || meta.build != "24" || meta.upstream == null || !meta.upstream.ContainsKey(Launcher) ||
            !meta.upstream.ContainsKey("files.zip") || !meta.upstream.ContainsKey("release.txt"))
            throw new InvalidDataException("Extract the complete Build 24 ZIP to a new folder.");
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
            client.Headers[HttpRequestHeader.UserAgent] = "DyingLightVR-Build24/1.2.7";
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

    internal void OpenLauncher(bool stock = false)
    {
        var exe = Path.Combine(ReleaseDir, stock ? Launcher : "DyingLightVR_Physical.exe");
        Verify(exe, stock ? meta.upstream[Launcher] : meta.physical);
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

    private int BuildNumber(string hash)
    {
        // Multiple verified packages can share a build number.
        if (meta.other21 != null && meta.other21.Any(value => Equal(hash, value))) return 21;
        if (Equal(hash, meta.installer02)) return 2;
        if (Equal(hash, meta.preview09)) return 9;
        string[] builds = {
            meta.build01, meta.original02, meta.build03, meta.build04, meta.build05,
            meta.build06, meta.build07, meta.build08, meta.build09, meta.build10,
            meta.build11, meta.build12, meta.build13, meta.build14, meta.build15,
            meta.build16, meta.build17, meta.build18, meta.build19, meta.build20,
            meta.build21, meta.build22, meta.build23, meta.layer
        };
        return 1 + Array.FindIndex(builds, value => Equal(hash, value));
    }

    // Local builds have a unique linker timestamp. Accept a local 21/22/23
    // upgrade only when both installer identities match the on-disk layer
    // and its full launcher schema matches the old template after normalizing the
    // DLL identity field. The original stock backup must also pass as usual.
    private int LocalBuildNumber(string dir, string dll, string recorded, string current)
    {
        if (!Equal(recorded, current)) return 0;
        var oldPath = Path.Combine(dir, "launcher_schema.json");
        if (!File.Exists(oldPath) || new FileInfo(oldPath).Length > 4194304) return 0;
        var installed = File.ReadAllText(oldPath, Utf8);
        var key = new Regex(@"""dll_md5""\s*:\s*""([0-9a-fA-F]{32})""");
        var match = key.Matches(installed);
        if (match.Count != 1) return 0;
        var identity = match[0].Groups[1];
        if (!Equal(identity.Value, Digest(dll, true))) return 0;
        var normalized = installed.Remove(identity.Index, identity.Length).Insert(identity.Index, new string('0', 32));
        using (var hash = SHA256.Create())
        {
            var schema = BitConverter.ToString(hash.ComputeHash(Utf8.GetBytes(normalized))).Replace("-", "");
            if (Equal(schema, meta.legacySchema23)) return 23;
            return Equal(schema, meta.legacySchema) ? 21 : 0;
        }
    }

    private void CheckBackup(string backup, int previous)
    {
        var original = CopyPath(backup, Files[0]);
        if (previous == 0 || !File.Exists(original) || !Equal(Digest(original, true), meta.stock))
            throw new InvalidDataException("Backup does not match a known installation. No files changed.");
        foreach (var item in Files)
        {
            var saved = CopyPath(backup, item);
            if (File.Exists(saved) == File.Exists(saved + ".absent"))
                throw new InvalidDataException("Incomplete original backup for " + item + ". No files changed.");
        }
    }

    private bool VerifiedRepair(string dir, string backup, string current)
    {
        // Repair in 1.2.7 restores the official DLL without updating our backup marker.
        // Check both the original bytes and the launcher's own installed release manifest.
        var release = ReadOptional(Path.Combine(dir, "launcher_release.txt"));
        var headers = Regex.Matches(release, @"(?m)^# release=([^\r\n]*)\r?$");
        var layers = Regex.Matches(release, @"(?im)^(\S+)[ \t]+LibOVRRT64_1\.dll[ \t]*\r?$");
        return headers.Count == 1 && headers[0].Groups[1].Value == "1.2.7" &&
            layers.Count == 1 && Equal(layers[0].Groups[1].Value, meta.stock) &&
            Equal(current, Digest(CopyPath(backup, Files[0])));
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
    private static readonly string[] ComfortDefaults = {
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
        "ui_hud_follow_deg=1",
        "comfort_eye_forward_mm=15",
        "comfort_desktop_viewer=1",
        "comfort_desktop_mode=0",
        "comfort_desktop_smooth_pct=50",
        "comfort_desktop_fov_deg=100",
        "comfort_desktop_blur_pct=0",
        "comfort_desktop_run_pct=55",
        "comfort_desktop_object_pct=35",
        "comfort_desktop_horizon=0",
        "comfort_desktop_wide=1",
        "comfort_desktop_focus_aim=1",
        "comfort_desktop_focus_x_pct=50",
        "comfort_desktop_focus_y_pct=50",
        "comfort_desktop_focus_radius_pct=7.5",
        "comfort_desktop_focus_fade_pct=34.5",
        "comfort_spine_share_pct=65",
        "comfort_chest_stability_ms=80",
        "comfort_jump_blend_ms=120",
        "comfort_reach_assist_cm=4",
        "comfort_free_reach_cm=2",
        "comfort_climb_reach_cm=2",
        "comfort_holster_entry_pct=50",
        "comfort_holster_dwell_ms=80",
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
            keys += "|" + String.Join("|", ComfortDefaults.Select(item => item.Split('=')[0]));
            tail += "\r\n" + String.Join("\r\n", ComfortDefaults);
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
            Process.GetProcessesByName("DyingLightVR_Launcher").Length != 0 ||
            Process.GetProcessesByName("DyingLightVR_Physical").Length != 0)
            throw new InvalidOperationException("Close Dying Light and both VR launchers first.");
        var dir = Path.Combine(root, "dlvr");
        var backup = Path.Combine(dir, "PhysicalTurning-127-backup");
        var ready = Path.Combine(backup, "ready");
        var dll = Path.Combine(root, Files[0]);
        var record = ReadOptional(Path.Combine(dir, "launcher_installed.txt"));
        var releases = Regex.Matches(record, @"(?m)^release=([^\r\n]*)\r?$");
        var modes = Regex.Matches(record, @"(?m)^mode=([^\r\n]*)\r?$");
        if (releases.Count != 1 || releases[0].Groups[1].Value != "1.2.7" ||
            modes.Count != 1 || modes[0].Groups[1].Value != "vr" || !File.Exists(dll) ||
            File.Exists(Path.Combine(dir, "flat_off", Files[0])))
            throw new InvalidDataException("Install the official 1.2.7 release first. If the last launch was flat, launch in VR once and close the game and launcher.");

        var current = Digest(dll);
        bool hasBackup = Directory.Exists(backup);
        var recorded = ReadOptional(ready).Trim();
        int previous = BuildNumber(recorded);
        bool repaired = hasBackup && !Equal(recorded, current);
        if (hasBackup)
        {
            if (previous == 0 && !restore)
                previous = LocalBuildNumber(dir, dll, recorded, current);
            CheckBackup(backup, previous);
            if (repaired && (previous < 2 || !VerifiedRepair(dir, backup, current)))
                throw new InvalidDataException("The installed DLL matches neither the backup marker nor a verified 1.2.7 Repair. No files changed.");
        }
        else if (!Equal(Digest(dll, true), meta.stock))
            throw new InvalidDataException("Expected official 1.2.7 or a previous build with its original backup. No files changed.");
        bool installed = previous == 24 && !repaired;
        string stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss-fff");
        if (restore)
        {
            if (!hasBackup || previous < 2)
                throw new InvalidDataException("A complete installation of Builds 02 to 24 and its original backup are required.");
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
        if (installed && !useDefaults)
            return "Build 24 is already installed. Open the launcher to adjust settings.";

        var newDll = Path.Combine(Bundle, Files[0]);
        var schema = Path.Combine(Bundle, "launcher_schema.json");
        Verify(newDll, meta.layer);
        Verify(schema, meta.schema);
        var cfg = Path.Combine(root, Files[2]);
        var binds = Path.Combine(root, Files[3]);
        var settings = Settings(cfg, useDefaults, previous == 9);
        // Migrate previous defaults once, preserving custom values and timing.
        // Repairs must retain 15 chosen in Build 23 and 90 chosen in Build 24.
        var edits = new List<string>();
        if (!useDefaults && previous < 23)
        {
            var old = settings;
            settings = Regex.Replace(settings, @"^([ \t]*ui_hud_follow_deg[ \t]*=[ \t]*)15(?:\.0+)?(?=[ \t]*\r?$)",
                "${1}1", RegexOptions.IgnoreCase | RegexOptions.Multiline | RegexOptions.CultureInvariant);
            if (old != settings) edits.Add("HUD follow moved from 15 to 1 degree.");
        }
        if (!useDefaults && previous < 24)
        {
            var old = settings;
            settings = Regex.Replace(settings, @"^([ \t]*comfort_desktop_fov_deg[ \t]*=[ \t]*)90(?:\.0+)?(?=[ \t]*\r?$)",
                "${1}100", RegexOptions.IgnoreCase | RegexOptions.Multiline | RegexOptions.CultureInvariant);
            if (old != settings) edits.Add("Desktop FOV moved from 90 to 100 degrees.");
        }
        if (installed && ReadOptional(cfg) == settings)
            return "Build 24 VR Comfort defaults already active.";
        var controls = Updated(binds, @"^[ \t]*_ACTION_ROTATE_(LEFT|RIGHT)\b[^\r\n]*(?:\r?\n|$)",
            "_ACTION_ROTATE_LEFT - -\r\n_ACTION_ROTATE_RIGHT - -");
        string source = (repaired ? "repaired-" : "") + previous.ToString("00");
        var snapshot = hasBackup ? Path.Combine(dir, "PhysicalTurning-" + source + "-" + stamp) : backup;
        Snapshot(root, snapshot, current);
        try
        {
            File.WriteAllText(cfg, settings, Utf8);
            if (installed) return "Build 24 VR Comfort defaults applied. Your previous settings are in " + snapshot;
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
            if (hasBackup) File.WriteAllText(ready, recorded, Utf8);
            else Directory.Move(backup, Path.Combine(dir, "PhysicalTurning-failed-" + stamp));
            throw;
        }
        if (!useDefaults && previous == 9) edits.Add("Independent eye position switched off.");
        edits.Add(useDefaults ? "Defaults applied." : "Other settings kept.");
        return (repaired ? "Reapplied Build 24 after 1.2.7 Repair. " : "Build 24 installed. ") +
            String.Join(" ", edits) + " Skip Repair and Update.";
    }
}
