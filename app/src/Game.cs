using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;

namespace PRDemoViewer
{
    // A problem to show the player; Download is where the missing piece can be found, or null.
    sealed class GameException : Exception
    {
        public string Download { get; }
        public GameException(string message, string download = null) : base(message) { Download = download; }
    }

    // Opens a demo. The game runs inside this program's own data folder: everything it writes lands
    // there, and what it does not find there it reads from the PR installation (OPENBF2_CONTENT).
    static class Game
    {
        // Third-party libraries the game needs and this program does not carry: copied from the
        // player's own installation into the data folder, where Windows looks for them.
        static readonly string[] Libraries = { "binkw32.dll", "NovintHFX.dll", "BF2OpenAL.dll" };

        // Goes up when a change to the engine's shaders, or to how it compiles them, makes the stored ones useless.
        const int ShaderFormat = 1;

        static string Engine => Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "engine", "BF2.exe");

        // Opens the demo with the graphics, sound and window of a PR profile, or full screen without one, and
        // the viewer's keys (keys: their file, written again for the names in the current language).
        // profileControls: the profile's controls too (mouse sensitivity, the game's own keys).
        // live: this program is still writing the demo, a round on the air. The viewer plays it from its newest
        // moment and waits for more until the file is closed.
        // messages: what the game says, written to engine.log until it closes.
        public static Process Open(Demo demo, Installation pr, string data, Profile profile, string keys, bool profileControls,
                                   bool live, Reports reports, out Task messages)
        {
            if (!File.Exists(Engine)) throw new GameException(Texts.EngineMissing);
            if (Process.GetProcessesByName("BF2").Any() || Process.GetProcessesByName("PRBF2").Any())
                throw new GameException(Texts.GameAlreadyOpen);
            CheckWindowsComponents();

            Directory.CreateDirectory(Path.Combine(data, "demos"));
            DropOldShaders(pr, data);
            Profile.Write(profile, Path.Combine(data, "profile", "Profiles", "Default"), profileControls);
            Keys.Save(keys, Keys.Load(keys), Keys.LoadSpeedStep(keys), Keys.LoadMouseSensitivity(keys));
            foreach (string name in Libraries)
            {
                var source = new FileInfo(Path.Combine(pr.Folder, name));
                var copy = new FileInfo(Path.Combine(data, name));
                if (!source.Exists) throw new GameException(Texts.LibraryMissing(name));
                if (!copy.Exists || copy.Length != source.Length || copy.LastWriteTimeUtc != source.LastWriteTimeUtc)
                    source.CopyTo(copy.FullName, true).IsReadOnly = false;      // or it could be neither updated nor uninstalled
            }
            File.WriteAllText(Path.Combine(data, "demos", "current.con"),
                "demo.demoMode playback\r\ndemo.cameraMode user\r\ndemo.demoFile " + demo.Path.Replace('\\', '/') + "\r\n",
                new UTF8Encoding(false));

            // Full screen is a window without a frame over the whole screen.
            int[] window = profile?.WindowSize;
            int[] size = window ?? new[] { Screen.Width, Screen.Height };
            var start = new ProcessStartInfo
            {
                FileName = Engine,
                Arguments = "+modPath mods/pr +fullscreen 0 +szx " + size[0] + " +szy " + size[1] +
                            " +restart 1 +demo demos/current.con",
                WorkingDirectory = data,
                UseShellExecute = false,
                RedirectStandardError = true,
            };
            DeduplicateEnvironment();
            start.EnvironmentVariables["OPENBF2_CONTENT"] = pr.Folder;
            start.EnvironmentVariables["OPENBF2_HOME"] = Path.Combine(data, "profile");
            start.EnvironmentVariables["OPENBF2_BORDERLESS"] = window == null ? "1" : "0";
            start.EnvironmentVariables["OPENBF2_LANGUAGE"] = Texts.Current.Code;      // the bar's texts
            start.EnvironmentVariables["OPENBF2_KEYS"] = keys;
            start.EnvironmentVariables["OPENBF2_PROFILE_CONTROLS"] = profileControls ? "1" : "0";
            start.EnvironmentVariables["OPENBF2_DEMO_LIVE"] = live ? "1" : "0";
            // Real pixels on a scaled screen, instead of a smaller picture stretched by Windows.
            start.EnvironmentVariables["__COMPAT_LAYER"] = "HighDpiAware";
            reports.Begin(demo, pr, size[0] + "x" + size[1] + (window == null ? ", the whole screen" : ", in a window"), profile != null, profileControls);
            Process game = Process.Start(start);
            string versions = "PR Demo Viewer " + Update.Current.ToString(3) + ", PR " + pr.Version + ", demo of PR " +
                              demo.Version + " on " + demo.Map + ", " + Environment.OSVersion;
            messages = Task.Run(() => SaveMessages(game, versions, Path.Combine(data, "engine.log")));
            return game;
        }

        // [CHOSEN, not recovered] (Issue #3) Under Wine the inherited Linux environment can
        // hold keys that differ only by case (NO_PROXY and no_proxy); reading
        // ProcessStartInfo.EnvironmentVariables then throws ArgumentException before the
        // game starts. Drop each later duplicate from this process's environment; on
        // native Windows keys cannot collide, so nothing is modified.
        static void DeduplicateEnvironment()
        {
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (string name in Environment.GetEnvironmentVariables().Keys)
                if (!seen.Add(name)) Environment.SetEnvironmentVariable(name, null);
        }

        // The game keeps the shaders it compiled and goes by the files' dates, which an update of PR can
        // leave older than them: another version of PR starts without any.
        static void DropOldShaders(Installation pr, string data)
        {
            string note = Path.Combine(data, "shaders.txt"), current = ShaderFormat + " " + pr.Version;
            string cache = Path.Combine(data, "profile", "mods", "pr", "cache");
            if (File.Exists(note) && File.ReadAllText(note) == current) return;
            if (File.Exists(note) && Directory.Exists(cache)) Directory.Delete(cache, true);
            File.WriteAllText(note, current);
        }

        static void SaveMessages(Process game, string versions, string path)
        {
            using (var log = new StreamWriter(path, false) { AutoFlush = true })
            {
                log.WriteLine(versions);
                for (string line; (line = game.StandardError.ReadLine()) != null;)
                    log.WriteLine(line);
            }
        }

        static void CheckWindowsComponents()
        {
            string system = Environment.GetFolderPath(Environment.SpecialFolder.SystemX86);
            Func<string, bool> has = name => File.Exists(Path.Combine(system, name));
            if (!has("d3dx9_24.dll") || !has("d3dx9_25.dll"))
                throw new GameException(Texts.DirectXMissing, "https://www.microsoft.com/download/details.aspx?id=8109");
            if (!has("msvcp140.dll") || !has("vcruntime140.dll"))
                throw new GameException(Texts.RuntimeMissing, "https://aka.ms/vs/17/release/vc_redist.x86.exe");
        }
    }
}
