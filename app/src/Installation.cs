using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using Microsoft.Win32;

namespace PRDemoViewer
{
    // The player's Project Reality installation. Only ever read.
    sealed class Installation
    {
        public string Folder { get; }
        public string Version { get; }
        readonly Dictionary<string, string> names = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);

        Installation(string folder)
        {
            Folder = folder;
            Version = Tag(Path.Combine(folder, "mods", "pr", "mod.desc"), "version");
        }

        // Null when the folder does not hold Project Reality.
        public static Installation At(string folder)
        {
            if (string.IsNullOrWhiteSpace(folder)) return null;
            return File.Exists(Path.Combine(folder, "mods", "pr", "mod.desc")) &&
                   File.Exists(Path.Combine(folder, "mods", "pr", "clientarchives.con"))
                ? new Installation(folder.TrimEnd('\\', '/')) : null;
        }

        // The entry PR's installer leaves in Windows' list of programs, then the usual folder.
        public static Installation Find()
        {
            foreach (RegistryView view in new[] { RegistryView.Registry32, RegistryView.Registry64 })
                using (RegistryKey machine = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, view))
                using (RegistryKey list = machine.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall"))
                {
                    if (list == null) continue;
                    foreach (string id in list.GetSubKeyNames())
                        using (RegistryKey entry = list.OpenSubKey(id))
                        {
                            string name = entry?.GetValue("DisplayName") as string;
                            if (name == null || !name.StartsWith("Project Reality", StringComparison.OrdinalIgnoreCase)) continue;
                            Installation found = At(entry.GetValue("InstallLocation") as string);
                            if (found != null) return found;
                        }
                }
            return At(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
                                   "Project Reality", "Project Reality BF2"));
        }

        string MapInfo(string map) => Path.Combine(Folder, "mods", "pr", "levels", map, "info");

        public bool HasMap(string map) => Directory.Exists(MapInfo(map));

        public string MapName(string map)
        {
            string name;
            if (!names.TryGetValue(map, out name))
                names[map] = name = Tag(Path.Combine(MapInfo(map), map + ".desc"), "name") ?? map;
            return name;
        }

        public string MapPicture(string map) => Path.Combine(MapInfo(map), "loadBackground1.png");

        // The folders where PR records demos, one per profile.
        public static List<string> DemoFolders()
        {
            string profiles = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),
                                           "ProjectReality", "Profiles");
            var folders = new List<string>();
            if (Directory.Exists(profiles))
                folders.AddRange(Directory.GetDirectories(profiles).Select(p => Path.Combine(p, "demos")).Where(Directory.Exists));
            if (folders.Count == 0) folders.Add(Path.Combine(profiles, "Default", "demos"));
            return folders;
        }

        static string Tag(string file, string tag)
        {
            try
            {
                Match m = Regex.Match(File.ReadAllText(file), "<" + tag + @">\s*(.*?)\s*</" + tag + ">",
                                      RegexOptions.IgnoreCase | RegexOptions.Singleline);
                return m.Success && m.Groups[1].Value.Length > 0 ? m.Groups[1].Value : null;
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException)
            {
                return null;
            }
        }
    }
}
