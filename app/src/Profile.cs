using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;

namespace PRDemoViewer
{
    // One of the player's PR profiles: its graphics, sound and window settings. Only ever read.
    sealed class Profile
    {
        readonly string folder;

        Profile(string folder)
        {
            this.folder = folder;
            Name = Value(Path.Combine(folder, "Profile.con"), @"LocalProfile\.setName\s+""([^""]+)""");
        }

        static string Folder => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
                                             "ProjectReality", "Profiles");

        // Every profile PR's launcher shows: one whose Profile.con gives its name (a damaged one does
        // not). The one PR used last comes first (Global.con names it). PR's Default profile is a
        // template, so it is only offered when there is no other.
        public static List<Profile> All()
        {
            string current = Value(Path.Combine(Folder, "Global.con"), @"setDefaultUser\s+""([0-9A-Za-z]+)""");
            List<Profile> all = !Directory.Exists(Folder) ? new List<Profile>()
                : Directory.GetDirectories(Folder).Select(f => new Profile(f))
                           .Where(p => p.Name != null && File.Exists(Path.Combine(p.folder, "Video.con"))).ToList();
            if (all.Count > 1) all.RemoveAll(p => p.Key == "Default");
            return all.OrderByDescending(p => p.Key == current).ThenBy(p => p.Name).ToList();
        }

        // The folder's name ("0003"), which PR never changes.
        public string Key => Path.GetFileName(folder);

        // Its controls (the keys, the mouse's sensitivity), when the player changed any in PR.
        public string ControlsFile => Path.Combine(folder, "Controls.con");
        public string Name { get; }
        public override string ToString() => Name;

        // The window PR opens for this profile, or null when it fills the screen.
        public int[] WindowSize
        {
            get
            {
                string launcher = Path.Combine(folder, "Launcher.con");
                if (Value(launcher, @"setFullscreen\s+(\d+)") != "0") return null;
                int[] size =
                {
                    Number(Value(launcher, @"setCustomHorizontalResolution\s+(\d+)")),
                    Number(Value(launcher, @"setCustomVerticalResolution\s+(\d+)")),
                };
                if (size[0] == 0 || size[1] == 0)
                {
                    string video = Path.Combine(folder, "Video.con");
                    size[0] = Number(Value(video, @"setResolution\s+(\d+)x\d+"));
                    size[1] = Number(Value(video, @"setResolution\s+\d+x(\d+)"));
                }
                if (size[0] == 0 || size[1] == 0) return new[] { 1280, 720 };
                return size[0] >= Screen.Width && size[1] >= Screen.Height ? null : size;
            }
        }

        // Writes the profile the game will load: the graphics and sound of this PR profile, or, without
        // one, high sound quality (the game's own default is low). controls: its controls too, else PR's
        // defaults (the game falls back on them without the file).
        public static void Write(Profile source, string target, bool controls)
        {
            Directory.CreateDirectory(target);
            WriteIfMissing(Path.Combine(target, "Profile.con"),
                           "LocalProfile.setName \"Default\"\r\nLocalProfile.setNick \"Default\"\r\n");
            foreach (string name in new[] { "Video.con", "Audio.con" })
            {
                string from = source == null ? null : Path.Combine(source.folder, name);
                if (from != null && File.Exists(from)) File.WriteAllText(Path.Combine(target, name), File.ReadAllText(from));
                else if (name == "Audio.con")
                    WriteIfMissing(Path.Combine(target, name),
                                   "AudioSettings.setProvider \"software\"\r\nAudioSettings.setSoundQuality \"High\"\r\n");
            }
            string ownControls = source == null ? null : Path.Combine(source.folder, "Controls.con");
            string gameControls = Path.Combine(target, "Controls.con");
            if (controls && ownControls != null && File.Exists(ownControls))
                File.WriteAllText(gameControls, File.ReadAllText(ownControls));
            else if (File.Exists(gameControls))
                File.Delete(gameControls);
        }

        static void WriteIfMissing(string path, string text)
        {
            if (!File.Exists(path)) File.WriteAllText(path, text);
        }

        static int Number(string text)
        {
            int value;
            return int.TryParse(text, out value) ? value : 0;
        }

        static string Value(string file, string pattern)
        {
            try
            {
                Match m = Regex.Match(File.ReadAllText(file), pattern);
                return m.Success ? m.Groups[1].Value : null;
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException)
            {
                return null;
            }
        }
    }
}
