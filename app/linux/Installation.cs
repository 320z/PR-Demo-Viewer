using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;

namespace PRDemoViewer
{
    // Linux path <-> Wine path translation. The engine runs under Wine in a win64 prefix whose
    // Z: drive maps to /. Everything the Windows engine opens by name goes through here.
    static class WinePaths
    {
        // "/home/me/PR/demos/x.bf2demo" -> "Z:\home\me\PR\demos\x.bf2demo"
        public static string ToWindows(string linuxPath)
        {
            if (string.IsNullOrEmpty(linuxPath)) return linuxPath;
            if (IsWindowsPath(linuxPath)) return linuxPath;
            string slashed = linuxPath.Replace('\\', '/');
            if (!slashed.StartsWith("/")) slashed = "/" + slashed;
            return "Z:" + slashed.Replace('/', '\\');
        }

        // "Z:\home\me\PR" / "Z:/home/me/PR" -> "/home/me/PR". Other drive letters map under
        // <prefixRoot>/drive_c when a prefix root is known, else are returned unchanged.
        public static string ToLinux(string path, string prefixRoot = null)
        {
            if (string.IsNullOrEmpty(path)) return path;
            string p = path.Trim();
            if (p.Length >= 3 && (p[0] == 'Z' || p[0] == 'z') && p[1] == ':' && (p[2] == '\\' || p[2] == '/'))
                return "/" + p.Substring(3).Replace('\\', '/').TrimStart('/');
            if (p.Length >= 3 && char.IsLetter(p[0]) && p[1] == ':' && (p[2] == '\\' || p[2] == '/') && prefixRoot != null)
                return Path.Combine(prefixRoot, "drive_c", p.Substring(3).Replace('/', Path.DirectorySeparatorChar));
            return p.Replace('\\', '/');
        }

        public static bool IsWindowsPath(string path) =>
            !string.IsNullOrEmpty(path) && path.Length >= 3 && char.IsLetter(path[0]) && path[1] == ':' &&
            (path[2] == '\\' || path[2] == '/');
    }

    // The player's Project Reality installation. Only ever read. Linux paths internally;
    // Wine Z:\ paths (as stored in settings.txt by the Windows build) are normalized on input.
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

        // The same path with every component's case resolved against the directory listing:
        // BF2/PR content comes from Windows, so names in the wild differ in case from the paths
        // the game records (map names especially). The path itself when nothing matches.
        internal static string ResolvePath(string path)
        {
            if (string.IsNullOrEmpty(path)) return path;
            string full;
            try { full = Path.GetFullPath(path); }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException || e is ArgumentException) { return path; }
            if (Directory.Exists(full) || File.Exists(full)) return full;
            string current = Path.DirectorySeparatorChar.ToString();
            foreach (string part in full.Split(new[] { Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar },
                                               StringSplitOptions.RemoveEmptyEntries))
            {
                try
                {
                    string match = Directory.GetDirectories(current).Concat(Directory.GetFiles(current))
                        .FirstOrDefault(p => string.Equals(Path.GetFileName(p), part, StringComparison.OrdinalIgnoreCase));
                    if (match == null) return full;
                    current = match;
                }
                catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { return full; }
            }
            return current;
        }

        // Null when the folder does not hold Project Reality.
        public static Installation At(string folder, string prefixRoot = null)
        {
            if (string.IsNullOrWhiteSpace(folder)) return null;
            string linux = WinePaths.ToLinux(folder.Trim(), prefixRoot);
            linux = linux.TrimEnd('/', '\\');
            if (linux.Length == 0) linux = "/";
            linux = ResolvePath(linux);
            return File.Exists(ResolvePath(Path.Combine(linux, "mods", "pr", "mod.desc"))) &&
                   File.Exists(ResolvePath(Path.Combine(linux, "mods", "pr", "clientarchives.con")))
                ? new Installation(linux) : null;
        }

        // $PRDV_PR_FOLDER, then a Project Reality entry a Wine prefix's registry knows (the
        // InstallLocation a PR installer left in that prefix), then the usual places a Linux
        // player keeps the game: a prefix's drive_c, ~/Games, ~/Games/<prefix>/drive_c.
        public static Installation Find()
        {
            Installation found = At(Environment.GetEnvironmentVariable("PRDV_PR_FOLDER"));
            if (found != null) return found;

            foreach (string prefix in PrefixRoots())
            {
                foreach (string location in RegistryInstallLocations(Path.Combine(prefix, "system.reg")))
                {
                    found = At(location, prefix);
                    if (found != null) return found;
                }
                found = At(Path.Combine(prefix, "drive_c", "Program Files (x86)", "Project Reality", "Project Reality BF2"));
                if (found != null) return found;
            }

            string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
            found = At(Path.Combine(home, "Games", "Project Reality BF2"));
            return found;
        }

        // ~/.wine, $WINEPREFIX, and every first-level entry of ~/Games that looks like a prefix.
        static IEnumerable<string> PrefixRoots()
        {
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
            var candidates = new List<string>();
            string env = Environment.GetEnvironmentVariable("PRDV_WINEPREFIX");
            if (!string.IsNullOrWhiteSpace(env)) candidates.Add(env);
            env = Environment.GetEnvironmentVariable("WINEPREFIX");
            if (!string.IsNullOrWhiteSpace(env)) candidates.Add(env);
            candidates.Add(Path.Combine(home, ".wine"));
            try
            {
                string games = Path.Combine(home, "Games");
                if (Directory.Exists(games))
                    candidates.AddRange(Directory.GetDirectories(games));
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
            foreach (string c in candidates)
                if (!string.IsNullOrEmpty(c) && seen.Add(Path.GetFullPath(c))) yield return Path.GetFullPath(c);
        }

        // The InstallLocation values of entries in one prefix's system.reg whose DisplayName
        // starts with "Project Reality" (both native and Wow6432Node uninstall lists).
        static IEnumerable<string> RegistryInstallLocations(string systemReg)
        {
            var results = new List<string>();
            try
            {
                if (!File.Exists(systemReg)) return results;
                string name = null, location = null;
                void Flush()
                {
                    if (name != null && name.StartsWith("Project Reality", StringComparison.OrdinalIgnoreCase) &&
                        !string.IsNullOrWhiteSpace(location))
                        results.Add(location);
                    name = null;
                    location = null;
                }
                foreach (string line in File.ReadLines(systemReg))
                {
                    if (line.StartsWith("["))
                    {
                        Flush();
                        continue;
                    }
                    if (line.StartsWith("\"DisplayName\"="))
                        name = Unquote(line.Substring(line.IndexOf('=') + 1));
                    else if (line.StartsWith("\"InstallLocation\"="))
                        location = Unquote(line.Substring(line.IndexOf('=') + 1));
                }
                Flush();
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
            return results;
        }

        static string Unquote(string value)
        {
            value = value.Trim();
            return value.Length >= 2 && value[0] == '"' && value[value.Length - 1] == '"'
                ? value.Substring(1, value.Length - 2) : value;
        }

        string MapInfo(string map) => ResolvePath(Path.Combine(Folder, "mods", "pr", "levels", map, "info"));

        public bool HasMap(string map) => Directory.Exists(MapInfo(map));

        public string MapName(string map)
        {
            string name;
            if (!names.TryGetValue(map, out name))
                names[map] = name = Tag(ResolvePath(Path.Combine(MapInfo(map), map + ".desc")), "name") ?? map;
            return name;
        }

        public string MapPicture(string map) => ResolvePath(Path.Combine(MapInfo(map), "loadBackground1.png"));

        // The folders where PR records demos, one per profile (~/Documents, XDG-aware).
        public static List<string> DemoFolders()
        {
            string profiles = Path.Combine(DocumentsFolder(), "ProjectReality", "Profiles");
            var folders = new List<string>();
            if (Directory.Exists(profiles))
                folders.AddRange(Directory.GetDirectories(profiles).Select(p => Path.Combine(p, "demos")).Where(Directory.Exists));
            if (folders.Count == 0) folders.Add(Path.Combine(profiles, "Default", "demos"));
            return folders;
        }

        public static string DocumentsFolder()
        {
            string docs = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
            if (!string.IsNullOrWhiteSpace(docs) && docs != "/") return docs;
            string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
            string xdg = Environment.GetEnvironmentVariable("XDG_DOCUMENTS_DIR");
            if (!string.IsNullOrWhiteSpace(xdg)) return xdg;
            return Path.Combine(home, "Documents");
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
