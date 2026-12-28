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

    // Opens a demo: the bundled engine (engine/BF2.exe) under Wine, inside this program's own data
    // folder. Everything the game writes lands there; what it does not find there it reads from the
    // PR installation (OPENBF2_CONTENT, as a Wine Z: path).
    static class Game
    {
        // Third-party libraries the game needs and this program does not carry: copied from the
        // player's own installation into the data folder, where Wine looks for them.
        static readonly string[] Libraries = { "binkw32.dll", "NovintHFX.dll", "BF2OpenAL.dll" };

        // Goes up when a change to the engine's shaders, or to how it compiles them, makes the stored ones useless.
        const int ShaderFormat = 1;

        // $PRDV_ENGINE_DIR (a folder holding BF2.exe, or the exe itself), else <app dir>/engine/BF2.exe.
        static string EngineExe
        {
            get
            {
                string env = Environment.GetEnvironmentVariable("PRDV_ENGINE_DIR");
                if (!string.IsNullOrWhiteSpace(env))
                    return env.EndsWith(".exe", StringComparison.OrdinalIgnoreCase)
                        ? env : Path.Combine(env, "BF2.exe");
                return Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "engine", "BF2.exe");
            }
        }

        static string WineExe => Environment.GetEnvironmentVariable("PRDV_WINE_EXE") is { Length: > 0 } e ? e : "wine";

        // $PRDV_WINEPREFIX, else ~/.local/share/PRDemoViewer/wine-engine. The engine prefix carries
        // only what BF2.exe needs (no .NET): d3dx9, vcrun2022, dxvk, win10.
        public static string WinePrefix
        {
            get
            {
                string env = Environment.GetEnvironmentVariable("PRDV_WINEPREFIX");
                if (!string.IsNullOrWhiteSpace(env)) return env;
                env = Environment.GetEnvironmentVariable("WINEPREFIX");
                if (!string.IsNullOrWhiteSpace(env)) return env;
                return Path.Combine(App.DefaultDataDir(), "wine-engine");
            }
        }

        // Opens the demo with the graphics, sound and window of a PR profile, or full screen without one, and
        // the viewer's keys (keys: their file, written again for the names in the current language).
        // profileControls: the profile's controls too (mouse sensitivity, the game's own keys).
        // live: this program is still writing the demo, a round on the air. The viewer plays it from its newest
        // moment and waits for more until the file is closed.
        // messages: what the game says, written to engine.log until it closes.
        public static Process Open(Demo demo, Installation pr, string data, Profile profile, string keys, bool profileControls,
                                   bool live, Reports reports, out Task messages)
        {
            if (!File.Exists(EngineExe)) throw new GameException(Texts.EngineMissing);
            if (EngineRunning()) throw new GameException(Texts.GameAlreadyOpen);
            CheckWineComponents();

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
                    source.CopyTo(copy.FullName, true);      // or it could be neither updated nor uninstalled
            }
            File.WriteAllText(Path.Combine(data, "demos", "current.con"),
                "demo.demoMode playback\r\ndemo.cameraMode user\r\ndemo.demoFile " + WinePaths.ToWindows(demo.Path).Replace('\\', '/') + "\r\n",
                new UTF8Encoding(false));

            // Full screen is a window without a frame over the whole screen.
            int[] window = profile?.WindowSize;
            int[] size = window ?? new[] { Screen.Width, Screen.Height };
            var start = new ProcessStartInfo
            {
                FileName = WineExe,
                WorkingDirectory = data,
                UseShellExecute = false,
                RedirectStandardError = true,
            };
            start.ArgumentList.Add(EngineExe);
            start.ArgumentList.Add("+modPath"); start.ArgumentList.Add("mods/pr");
            start.ArgumentList.Add("+fullscreen"); start.ArgumentList.Add("0");
            start.ArgumentList.Add("+szx"); start.ArgumentList.Add(size[0].ToString());
            start.ArgumentList.Add("+szy"); start.ArgumentList.Add(size[1].ToString());
            start.ArgumentList.Add("+restart"); start.ArgumentList.Add("1");
            start.ArgumentList.Add("+demo"); start.ArgumentList.Add("demos/current.con");
            FillEnvironment(start, pr, data, keys, window == null, profileControls, live);
            reports.Begin(demo, pr, size[0] + "x" + size[1] + (window == null ? ", the whole screen" : ", in a window"), profile != null, profileControls);
            Process game = Process.Start(start);
            string versions = "PR Demo Viewer " + Update.Current.ToString(3) + ", PR " + pr.Version + ", demo of PR " +
                              demo.Version + " on " + demo.Map + ", " + Environment.OSVersion;
            messages = Task.Run(() => SaveMessages(game, versions, Path.Combine(data, "engine.log")));
            return game;
        }

        // The child's environment: ours, minus the uppercase proxy spellings and minus any
        // case-duplicate keys (a Linux parent can pass both NO_PROXY and no_proxy; keep the
        // lowercase spelling), plus the viewer's own. WINEPREFIX pins the engine prefix.
        static void FillEnvironment(ProcessStartInfo start, Installation pr, string data, string keys,
                                    bool borderless, bool profileControls, bool live)
        {
            var dropUppercase = new HashSet<string>(StringComparer.Ordinal)
                { "NO_PROXY", "HTTP_PROXY", "HTTPS_PROXY", "FTP_PROXY", "ALL_PROXY" };
            var chosen = new Dictionary<string, KeyValuePair<string, string>>(StringComparer.OrdinalIgnoreCase);
            foreach (System.Collections.DictionaryEntry entry in Environment.GetEnvironmentVariables())
            {
                string key = (string)entry.Key, value = (string)entry.Value;
                if (dropUppercase.Contains(key)) continue;
                KeyValuePair<string, string> existing;
                if (!chosen.TryGetValue(key, out existing) ||
                    (existing.Key != key && key == key.ToLowerInvariant()))
                    chosen[key] = new KeyValuePair<string, string>(key, value);
            }
            start.Environment.Clear();
            foreach (var pair in chosen.Values) start.Environment[pair.Key] = pair.Value;
            start.Environment["WINEPREFIX"] = WinePrefix;
            start.Environment["WINEARCH"] = "win64";
            start.Environment["OPENBF2_CONTENT"] = WinePaths.ToWindows(pr.Folder);
            start.Environment["OPENBF2_HOME"] = WinePaths.ToWindows(Path.Combine(data, "profile"));
            start.Environment["OPENBF2_BORDERLESS"] = borderless ? "1" : "0";
            start.Environment["OPENBF2_LANGUAGE"] = Texts.Current.Code;      // the bar's texts
            start.Environment["OPENBF2_KEYS"] = WinePaths.ToWindows(keys);
            start.Environment["OPENBF2_PROFILE_CONTROLS"] = profileControls ? "1" : "0";
            start.Environment["OPENBF2_DEMO_LIVE"] = live ? "1" : "0";
            // Real pixels on a scaled screen, instead of a smaller picture stretched by Wine.
            start.Environment["__COMPAT_LAYER"] = "HighDpiAware";
        }

        // BF2.exe or PRBF2.exe already running (ours under Wine, or the game itself): scan /proc,
        // whose cmdlines carry the .exe names Process.GetProcessesByName would miss under Wine.
        public static bool EngineRunning()
        {
            try
            {
                foreach (string dir in Directory.GetDirectories("/proc"))
                {
                    string cmdline = Path.Combine(dir, "cmdline");
                    try
                    {
                        if (!File.Exists(cmdline)) continue;
                        byte[] bytes = File.ReadAllBytes(cmdline);
                        if (bytes.Length == 0) continue;
                        string first = Encoding.UTF8.GetString(bytes).Split('\0')[0];
                        string name = Path.GetFileName(first);
                        if (string.Equals(name, "BF2.exe", StringComparison.OrdinalIgnoreCase) ||
                            string.Equals(name, "PRBF2.exe", StringComparison.OrdinalIgnoreCase))
                            return true;
                    }
                    catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
                }
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
            return false;
        }

        static void CheckWineComponents()
        {
            string syswow64 = Path.Combine(WinePrefix, "drive_c", "windows", "syswow64");
            string[] required = { "d3dx9_24.dll", "d3dx9_25.dll", "msvcp140.dll", "vcruntime140.dll" };
            string[] missing = required.Where(n => !File.Exists(Path.Combine(syswow64, n))).ToArray();
            if (missing.Length == 0) return;
            throw new GameException(
                "Wine prefix " + WinePrefix + " is missing: " + string.Join(", ", missing) + ". " +
                "Install them with winetricks d3dx9 vcrun2022 (dxvk is recommended) in that prefix, " +
                "or point PRDV_WINEPREFIX at a prefix that has them.");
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
    }
}
