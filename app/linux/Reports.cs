using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;

namespace PRDemoViewer
{
    // What a player sends when something goes wrong: one zip with the logs of one demo, its crash file and a
    // summary of the computer and the demo. Every demo leaves one when it closes; nothing is sent anywhere.
    //
    // The game writes its logs loose in the data folder and starts them again with each demo. summary.txt is
    // written there when a demo opens and gets its last lines when it closes: one without them is of a demo
    // this program did not see the end of.
    //
    // The Linux port of app/src/Reports.cs: same zip layout, summary format and retention; only the
    // computer summary (no registry) and opening the folder (xdg-open) differ.
    sealed class Reports
    {
        public enum Kind { Session, Crash, Interrupted }

        const int Kept = 5;                     // of the ordinary sessions, and as many of the others
        const string Prefix = "PRDemoViewer-", Session = Prefix + "session-";
        const string Ended = "Ended: ";
        static readonly string[] Logs = { "engine.log", "RendDX9Rebuilt.log", "SwiffPlayerRebuilt.log", "app.log" };

        readonly string data;
        public Reports(string data) { this.data = data; }

        public string Folder => Path.Combine(data, "reports");
        string Summary => Path.Combine(data, "summary.txt");
        string Dumps => Path.Combine(data, "profile", "dmp");

        // A demo is about to open: what an earlier one left is gathered, and this one's summary begun.
        public void Begin(Demo demo, Installation pr, string window, bool profile, bool profileControls)
        {
            GatherUnfinished();
            foreach (string log in Logs.Where(l => l != "app.log")) Try(() => File.Delete(Path.Combine(data, log)));
            Try(() => File.WriteAllLines(Summary, Computer().Concat(new[]
            {
                "Project Reality: " + (pr.Version ?? "unknown"),
                "Demo: " + demo.FileName + ", " + (demo.Size / 1048576.0).ToString("0.0", CultureInfo.InvariantCulture) + " MB",
                "Demo's version of PR: " + (demo.Version ?? "unknown"),
                "Map: " + demo.Map,
                "Window: " + window,
                "Graphics of a PR profile: " + (profile ? "yes" : "no") + ", its controls: " + (profileControls ? "yes" : "no"),
                "Started: " + Time(DateTime.Now),
            })));
        }

        // The demo has closed. Null when the zip could not be written.
        public string End(int code)
        {
            AddToSummary(Ended + Time(DateTime.Now));
            AddToSummary("Exit code: " + code + " (0x" + code.ToString("X8") + ")" + (code == 0 ? ", closed normally" : ""));
            return Create(code == 0 ? Kind.Session : Kind.Crash);
        }

        // The summary of a demo whose end was not seen: this program closed before it, or the computer did.
        public void GatherUnfinished()
        {
            if (!File.Exists(Summary) || ReadLines(Summary).Any(l => l.StartsWith(Ended))) return;
            AddToSummary(Ended + "not seen by the viewer");
            Create(Kind.Interrupted);
        }

        public string Newest() => Directory.Exists(Folder)
            ? new DirectoryInfo(Folder).GetFiles(Prefix + "*.zip").OrderByDescending(f => f.LastWriteTimeUtc).FirstOrDefault()?.FullName
            : null;

        // Opens the reports folder in the file manager.
        public void Show(string report)
        {
            Directory.CreateDirectory(Folder);
            try
            {
                Process.Start(new ProcessStartInfo("xdg-open", "\"" + Folder.Replace("\"", "") + "\"") { UseShellExecute = false });
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException || e is Win32Exception || e is InvalidOperationException) { }
        }

        // An error of this program itself.
        public void Note(Exception error) => Try(() =>
        {
            var log = new FileInfo(Path.Combine(data, "app.log"));
            if (log.Exists && log.Length > 256 * 1024) log.Delete();
            File.AppendAllText(log.FullName, Time(DateTime.Now) + "  PR Demo Viewer " + Update.Current.ToString(3) + "\r\n" + error + "\r\n\r\n");
        });

        public string Create(Kind kind)
        {
            string[] summary = File.Exists(Summary) ? ReadLines(Summary) : Computer().ToArray();
            string map = summary.Where(l => l.StartsWith("Map: ")).Select(l => "-" + l.Substring(5)).FirstOrDefault() ?? "";
            DateTime started = Started(summary);
            string name = Prefix + kind.ToString().ToLowerInvariant() + "-" +
                          DateTime.Now.ToString("yyyy-MM-dd_HH-mm-ss", CultureInfo.InvariantCulture) + Safe(map) + ".zip";
            string path = Path.Combine(Folder, name), part = path + ".part";
            try
            {
                Directory.CreateDirectory(Folder);
                using (var zip = ZipFile.Open(part, ZipArchiveMode.Create))
                {
                    using (var text = new StreamWriter(zip.CreateEntry("summary.txt").Open(), new UTF8Encoding(false)))
                        foreach (string line in summary) text.WriteLine(line);
                    foreach (string log in Logs) AddFile(zip, Path.Combine(data, log), log);
                    AddFile(zip, Path.Combine(data, "profile", "Profiles", "Default", "Video.con"), "Video.con");
                    AddFile(zip, Path.Combine(data, "keys.txt"), "keys.txt");
                    foreach (FileInfo dump in NewDumps(started)) AddFile(zip, dump.FullName, "crash.dmp");
                }
                File.Move(part, path);
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException || e is InvalidDataException)
            {
                Note(e);
                Try(() => File.Delete(part));
                return null;
            }
            // The zip has them now.
            foreach (FileInfo dump in NewDumps(started)) Try(dump.Delete);
            Prune();
            return path;
        }

        // An ordinary session never takes the place of a crash.
        void Prune()
        {
            foreach (var group in new DirectoryInfo(Folder).GetFiles(Prefix + "*.zip").GroupBy(f => f.Name.StartsWith(Session)))
                foreach (FileInfo old in group.OrderByDescending(f => f.LastWriteTimeUtc).Skip(Kept))
                    Try(old.Delete);
        }

        // The game writes at most one as it crashes; more than one is of the same moment.
        IEnumerable<FileInfo> NewDumps(DateTime started) => Directory.Exists(Dumps)
            ? new DirectoryInfo(Dumps).GetFiles("*.dmp").Where(f => f.LastWriteTime >= started && f.Length > 0)
                  .OrderByDescending(f => f.LastWriteTime).Take(1).ToArray()
            : new FileInfo[0];

        static DateTime Started(string[] summary)
        {
            string line = summary.FirstOrDefault(l => l.StartsWith("Started: "));
            DateTime time;
            return line != null && DateTime.TryParseExact(line.Substring(9), TimeFormat, CultureInfo.InvariantCulture,
                                                          DateTimeStyles.None, out time) ? time : DateTime.MaxValue;
        }

        const string TimeFormat = "yyyy-MM-dd HH:mm:ss";
        static string Time(DateTime time) => time.ToString(TimeFormat, CultureInfo.InvariantCulture);

        static string Safe(string name) => new string(name.Select(c => char.IsLetterOrDigit(c) || c == '-' || c == '_' ? c : '_').ToArray());

        // The computer, as far as it matters to the game. Nothing here names its user.
        static IEnumerable<string> Computer()
        {
            yield return "PR Demo Viewer " + Update.Current.ToString(3);
            yield return "System: " + OperatingSystem() + " " + Environment.OSVersion +
                         (Environment.Is64BitOperatingSystem ? ", 64-bit" : ", 32-bit");
            string cpu = Processor();
            yield return "Processor: " + (cpu.Length > 0 ? cpu + ", " : "") + Environment.ProcessorCount + " threads";
            long total, free;
            if (Memory(out total, out free))
                yield return "Memory: " + total / 1048576 + " MB, " + free / 1048576 + " MB free";
            foreach (string card in GraphicsCards()) yield return "Graphics card: " + card;
            yield return "Screen: " + Screen.Width + "x" + Screen.Height;
            yield return "Language: " + Texts.Current.Code;
        }

        static string OperatingSystem()
        {
            try
            {
                foreach (string line in File.ReadLines("/etc/os-release"))
                {
                    if (!line.StartsWith("PRETTY_NAME=")) continue;
                    string name = line.Substring("PRETTY_NAME=".Length).Trim().Trim('"');
                    if (name.Length > 0) return name;
                }
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
            return RuntimeInformation.OSDescription;
        }

        static string Processor()
        {
            try
            {
                foreach (string line in File.ReadLines("/proc/cpuinfo"))
                {
                    if (!line.StartsWith("model name")) continue;
                    int at = line.IndexOf(':');
                    if (at >= 0) return line.Substring(at + 1).Trim();
                }
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
            return "";
        }

        static bool Memory(out long totalBytes, out long freeBytes)
        {
            totalBytes = freeBytes = 0;
            try
            {
                foreach (string line in File.ReadLines("/proc/meminfo"))
                {
                    long kb;
                    if (line.StartsWith("MemTotal:") && long.TryParse(Fields(line), out kb)) totalBytes = kb * 1024;
                    else if (line.StartsWith("MemAvailable:") && long.TryParse(Fields(line), out kb)) freeBytes = kb * 1024;
                    if (totalBytes > 0 && freeBytes > 0) return true;
                }
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
            return totalBytes > 0 && freeBytes > 0;
        }

        // The number in "MemTotal: 16384000 kB" (the unit is dropped).
        static string Fields(string line)
        {
            string[] parts = line.Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            return parts.Length > 1 ? parts[1] : "";
        }

        // VGA/3D controllers from lspci, when it is there; nothing when it is not.
        static IEnumerable<string> GraphicsCards()
        {
            var cards = new List<string>();
            try
            {
                var start = new ProcessStartInfo("lspci") { UseShellExecute = false, RedirectStandardOutput = true };
                using (Process lspci = Process.Start(start))
                {
                    string line;
                    while ((line = lspci.StandardOutput.ReadLine()) != null)
                    {
                        int at = line.IndexOf(" controller: ", StringComparison.Ordinal);
                        if (at < 0) continue;
                        string name = line.Substring(at + " controller: ".Length).Trim();
                        int rev = name.IndexOf(" (rev ", StringComparison.Ordinal);
                        if (rev >= 0) name = name.Substring(0, rev).Trim();
                        if (name.Length > 0 && !cards.Contains(name)) cards.Add(name);
                    }
                    lspci.WaitForExit(2000);
                }
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException || e is Win32Exception || e is InvalidOperationException) { }
            return cards;
        }

        void AddToSummary(string line) => Try(() => File.AppendAllText(Summary, line + "\r\n"));

        // The game may still have its logs open for writing.
        static Stream OpenShared(string path) => new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);

        static string[] ReadLines(string path)
        {
            try { using (var reader = new StreamReader(OpenShared(path))) return reader.ReadToEnd().Split(new[] { "\r\n" }, StringSplitOptions.RemoveEmptyEntries); }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { return new string[0]; }
        }

        // One that cannot be read is left out: the others may say enough.
        static void AddFile(ZipArchive zip, string path, string name)
        {
            if (!File.Exists(path)) return;
            try
            {
                using (Stream source = OpenShared(path))
                using (Stream target = zip.CreateEntry(name, CompressionLevel.Optimal).Open())
                    source.CopyTo(target);
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
        }

        static void Try(Action action)
        {
            try { action(); }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
        }
    }
}
