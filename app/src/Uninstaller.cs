using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using System.Windows;

namespace PRDemoViewer
{
    // Removes the program and what it wrote. A running program cannot delete itself, so a copy of it in
    // Windows' temporary folder does it, once the program has closed.
    //
    // The program folder may hold files of the player's (a zip extracted on the desktop, say): only the
    // files the package listed in files.txt are deleted, and a folder only when nothing is left in it.
    static class Uninstaller
    {
        const string Argument = "--remove";

        public static void Start(string program, string data)
        {
            string copy = Path.Combine(Path.GetTempPath(), "PRDemoViewer-uninstall.exe");
            File.Copy(Process.GetCurrentProcess().MainModule.FileName, copy, true);
            Process.Start(new ProcessStartInfo
            {
                FileName = copy,
                Arguments = Argument + " " + Process.GetCurrentProcess().Id + " " + Texts.Current.Code +
                            " \"" + program.TrimEnd('\\') + "\" \"" + data.TrimEnd('\\') + "\"",
                WorkingDirectory = Path.GetTempPath(),      // a folder in use cannot be deleted
                UseShellExecute = false,
            });
        }

        // True when this process is that copy; it has then done its work.
        public static bool Run(string[] arguments)
        {
            if (arguments.Length != 5 || arguments[0] != Argument) return false;
            try { Process.GetProcessById(int.Parse(arguments[1])).WaitForExit(15000); }
            catch (ArgumentException) { }                   // it has already closed
            Texts.Use(arguments[2]);

            string program = arguments[3], data = arguments[4];
            RemoveListed(program);
            // The data folder is entirely the program's, whatever is in it; one with another name was
            // chosen with --data and is left alone.
            if (Path.GetFileName(data) == "PRDemoViewer" && Directory.Exists(data))
                Try(() => Directory.Delete(data, true));

            string[] left = new[] { program, data }.Where(Directory.Exists).ToArray();
            MessageBox.Show(left.Length == 0 ? Texts.Uninstalled : Texts.LeftBehind(string.Join("\n", left)), "PR Demo Viewer");
            return true;
        }

        static void RemoveListed(string program)
        {
            string list = Path.Combine(program, "files.txt");
            if (!File.Exists(list)) return;
            string[] files = File.ReadAllLines(list).Where(f => f.Length > 0 && !f.Contains("..") && !Path.IsPathRooted(f)).ToArray();
            foreach (string file in files.Concat(new[] { "files.txt" }))
                Try(() => File.Delete(Path.Combine(program, file)));
            foreach (string folder in files.Select(Path.GetDirectoryName).Distinct().OrderByDescending(f => f.Length))
                Try(() => Directory.Delete(Path.Combine(program, folder)));    // refuses a folder that is not empty
        }

        // A file can stay in use for a moment after its program closes.
        static void Try(Action remove)
        {
            for (int attempt = 0; attempt < 10; attempt++)
            {
                try { remove(); return; }
                catch (DirectoryNotFoundException) { return; }
                catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { Thread.Sleep(200); }
            }
        }
    }
}
