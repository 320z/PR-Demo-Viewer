using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using Avalonia.Input;

namespace PRDemoViewer
{
    sealed class KeyAction
    {
        public string Id;
        public int Group;                 // 0 camera, 1 movement, 2 playback, 3 view, 4 the game's own
        public string[] Defaults;         // up to two binds
        public Func<string> Name;
        public string Trigger;            // the game's own: its trigger in PR's Controls.con, else null

        // A key or a mouse button alone: the game's control map has no Shift, Ctrl or Alt, and the engine
        // gives it no wheel.
        public bool Game => Trigger != null;
    }

    // The viewer's shortcuts: up to two binds an action, each a key, a mouse button or a turn of the wheel, with or
    // without Shift, Ctrl and Alt. A bind is written as the engine reads it: "Shift+Key57" (the key's
    // DirectInput number), "Mouse2" (1 the left button, 2 the right, 3 the middle), "WheelUp", "WheelDown".
    // keys.txt in the data folder holds them, and the game reads it (OPENBF2_KEYS).
    static class Keys
    {
        public const int PerAction = 2;
        const string RightButton = "Mouse2";

        // How much the faster and slower shortcuts change the speed, in x: keys.txt's "speedStep".
        public const double DefaultSpeedStep = 0.25, MinSpeedStep = 0.05, MaxSpeedStep = 5;
        const string SpeedStepId = "speedStep";

        // The mouse's sensitivity, as PR's own setting: keys.txt's "mouseSensitivity" (PR's default is 1).
        public const double DefaultMouseSensitivity = 1, MinMouseSensitivity = 0.05, MaxMouseSensitivity = 3;
        const string MouseSensitivityId = "mouseSensitivity";

        // The viewer's own shortcuts, PR's for the camera's movement, and then the game's own keys the
        // viewer can change (PR's defaults).
        public static readonly KeyAction[] All =
        {
            Action("nextCamera", 0, () => Texts.KeyNextCamera, RightButton),
            Action("freeCamera", 0, () => Texts.KeyFreeCamera, "Key2"),
            Action("thirdPerson", 0, () => Texts.KeyThirdPerson, "Key3"),
            Action("firstPerson", 0, () => Texts.KeyFirstPerson, "Key4"),
            Action("nextPlayer", 0, () => Texts.KeyNextPlayer, "Key57"),
            Action("previousPlayer", 0, () => Texts.KeyPreviousPlayer, "Shift+Key57"),
            Action("playerInView", 0, () => Texts.KeyPlayerInView),
            Action("cameraLock", 0, () => Texts.KeyCameraLock, "Key18"),
            Action("lockPart", 0, () => Texts.KeyLockPart, "Shift+Key18"),
            Action("recenter", 0, () => Texts.KeyRecenter, "Key46"),
            Action("smoothing", 0, () => Texts.KeySmoothing),
            Action("flight", 0, () => Texts.KeyFlight),
            Action("forward", 1, () => Texts.KeyForward, "Key17"),
            Action("back", 1, () => Texts.KeyBack, "Key31"),
            Action("left", 1, () => Texts.KeyLeft, "Key30"),
            Action("right", 1, () => Texts.KeyRight, "Key32"),
            Action("up", 1, () => Texts.KeyUp, "Key44"),
            Action("down", 1, () => Texts.KeyDown, "Key29"),
            Action("slow", 1, () => Texts.KeySlow, "Key42"),
            Action("fast", 1, () => Texts.KeyFast),
            Action("closer", 1, () => Texts.KeyCloser, "Key200", "WheelUp"),
            Action("farther", 1, () => Texts.KeyFarther, "Key208", "WheelDown"),
            Action("pause", 2, () => Texts.KeyPause, "Key25"),
            Action("back10", 2, () => Texts.KeyBack10, "Key203"),
            Action("forward10", 2, () => Texts.KeyForward10, "Key205"),
            Action("restart", 2, () => Texts.KeyRestart, "Key199"),
            Action("live", 2, () => Texts.KeyLive, "Key207"),
            Action("faster", 2, () => Texts.KeyFaster, "Key13"),
            Action("slower", 2, () => Texts.KeySlower, "Key12"),
            Action("fovNarrower", 3, () => Texts.KeyFovNarrower, "Key51"),
            Action("fovWider", 3, () => Texts.KeyFovWider, "Key52"),
            Action("fovOriginal", 3, () => Texts.KeyFovOriginal, "Key53"),
            Action("lessFog", 3, () => Texts.KeyLessFog, "Key33"),
            Action("moreFog", 3, () => Texts.KeyMoreFog, "Shift+Key33"),
            Action("walls", 3, () => Texts.KeyWalls, "Key45"),
            Action("names", 3, () => Texts.KeyNames, "Key47"),
            Action("health", 3, () => Texts.KeyHealth, "Key35"),
            Action("tagsNearer", 3, () => Texts.KeyTagsNearer),
            Action("tagsFarther", 3, () => Texts.KeyTagsFarther),
            Action("sightLine", 3, () => Texts.KeySightLine),
            Action("roll", 3, () => Texts.KeyRoll),
            Action("cinema", 3, () => Texts.KeyCinema),
            GameAction("bar", "c_GIRadioComm", () => Texts.KeyBar, "Key16"),
            GameAction("scoreboard", "c_GIShowScoreboard", () => Texts.KeyScoreboard, "Key15"),
            GameAction("bigMap", "c_GIMapSize", () => Texts.KeyBigMap, "Key50"),
            GameAction("mapZoom", "c_GIMapZoom", () => Texts.KeyMapZoom, "Key49"),
        };

        static KeyAction Action(string id, int group, Func<string> name, params string[] defaults) =>
            new KeyAction { Id = id, Group = group, Name = name, Defaults = defaults };

        static KeyAction GameAction(string id, string trigger, Func<string> name, params string[] defaults) =>
            new KeyAction { Id = id, Group = 4, Name = name, Defaults = defaults, Trigger = trigger };

        // A bind the action can have: the game's own take a key or a mouse button alone.
        public static bool Fits(KeyAction action, string bind)
        {
            Bind b = Parse(bind);
            return b != null && (!action.Game || (b.Mods == BindMods.None && (b.Kind == "Key" || b.Kind == "Mouse")));
        }

        public static string[][] Defaults() =>
            All.Select(a => Enumerable.Range(0, PerAction).Select(i => i < a.Defaults.Length ? a.Defaults[i] : "").ToArray())
               .ToArray();

        // The saved binds, or the defaults for an action the file does not have.
        public static string[][] Load(string file)
        {
            string[][] binds = Defaults();
            if (!File.Exists(file)) return binds;
            foreach (string line in File.ReadAllLines(file))
            {
                int at = line.IndexOf('=');
                if (at <= 0) continue;
                int index = Array.FindIndex(All, a => a.Id == line.Substring(0, at));
                if (index < 0) continue;
                string[] parts = line.Substring(at + 1).Split('|');
                for (int i = 0; i < PerAction; i++)
                    binds[index][i] = i < parts.Length && Fits(All[index], parts[i]) ? parts[i] : "";
            }
            return binds;
        }

        // The saved speed step, or the default.
        public static double LoadSpeedStep(string file) => LoadNumber(file, SpeedStepId, TryParseStep, DefaultSpeedStep);

        // The saved mouse sensitivity, or the default.
        public static double LoadMouseSensitivity(string file) =>
            LoadNumber(file, MouseSensitivityId, TryParseSensitivity, DefaultMouseSensitivity);

        delegate bool NumberParser(string text, out double value);

        static double LoadNumber(string file, string id, NumberParser parse, double otherwise)
        {
            if (!File.Exists(file)) return otherwise;
            foreach (string line in File.ReadAllLines(file))
            {
                double value;
                if (line.StartsWith(id + "=") && parse(line.Substring(id.Length + 1), out value))
                    return value;
            }
            return otherwise;
        }

        // "0.25" or "0,25", with or without the x; from MinSpeedStep to MaxSpeedStep.
        public static bool TryParseStep(string text, out double step)
        {
            text = (text ?? "").Trim().TrimEnd('x', 'X').Trim().Replace(',', '.');
            return double.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out step) &&
                   step >= MinSpeedStep - 1e-9 && step <= MaxSpeedStep + 1e-9;
        }

        static bool TryParseSensitivity(string text, out double sensitivity) =>
            double.TryParse((text ?? "").Trim().Replace(',', '.'), NumberStyles.Float, CultureInfo.InvariantCulture, out sensitivity) &&
            sensitivity >= MinMouseSensitivity - 1e-9 && sensitivity <= MaxMouseSensitivity + 1e-9;

        public static string StepText(double step) => step.ToString("0.##", CultureInfo.InvariantCulture);

        // Only what the player changed: an action, a speed step or a sensitivity the file leaves out takes the
        // default of the version that reads it, so a default a later version changes reaches whoever kept it.
        // Every action's names, in the current language, for the bar's descriptions.
        public static void Save(string file, string[][] binds, double speedStep, double mouseSensitivity)
        {
            var text = new StringBuilder("# PR Demo Viewer shortcuts: only the ones changed; the others are the defaults\r\n");
            if (Math.Abs(speedStep - DefaultSpeedStep) > 1e-9)
                text.Append(SpeedStepId).Append('=').Append(StepText(speedStep)).Append("\r\n");
            if (Math.Abs(mouseSensitivity - DefaultMouseSensitivity) > 1e-9)
                text.Append(MouseSensitivityId).Append('=').Append(StepText(mouseSensitivity)).Append("\r\n");
            string[][] defaults = Defaults();
            for (int a = 0; a < All.Length; a++)
            {
                if (!binds[a].SequenceEqual(defaults[a]))
                    text.Append(All[a].Id).Append('=').Append(string.Join("|", binds[a])).Append("\r\n");
                text.Append(All[a].Id).Append(".name=").Append(string.Join("|", binds[a].Select(Name))).Append("\r\n");
            }
            File.WriteAllText(file, text.ToString(), new UTF8Encoding(false));
        }

        // ---- a PR profile's own controls ----

        // What a PR profile's Controls.con gives the game's own keys (the rows of All's game actions; the
        // others are null) and the mouse's sensitivity in a demo (the infantry's control map's). Without the
        // file, PR's defaults: the game takes them then too.
        public static string[][] ProfileGameBinds(string controls, out double sensitivity)
        {
            sensitivity = DefaultMouseSensitivity;
            string[][] binds = All.Select(a => a.Game ? Enumerable.Range(0, PerAction).Select(i => i < a.Defaults.Length ? a.Defaults[i] : "").ToArray()
                                                       : null).ToArray();
            if (controls == null || !File.Exists(controls)) return binds;
            foreach (string[] row in binds.Where(r => r != null))
                for (int i = 0; i < PerAction; i++) row[i] = "";
            string map = null;
            foreach (string line in File.ReadAllLines(controls))
            {
                string[] words = line.Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                if (words.Length < 2) continue;
                if (words[0] == "ControlMap.create") { map = words[1]; continue; }
                double value;
                if (map == "InfantryPlayerInputControlMap" && words[0] == "ControlMap.mouseSensitivity" &&
                    double.TryParse(words[1], NumberStyles.Float, CultureInfo.InvariantCulture, out value))
                    sensitivity = value;
                if (map != "defaultGameControlMap" || words.Length < 6) continue;
                bool alternate = words[words.Length - 1] == "1";
                int code;
                switch (words[0])
                {
                    case "ControlMap.addKeyToTriggerMapping":
                        if (PrKeys.TryGetValue(words[3].Replace("IDKey_", ""), out code)) Put(binds, words[1], alternate, "Key" + code);
                        break;
                    case "ControlMap.addButtonToTriggerMapping":
                        if (words[3].StartsWith("IDButton_") && int.TryParse(words[3].Substring(9), out code))
                            Put(binds, words[1], alternate, "Mouse" + (code + 1));
                        break;
                    case "ControlMap.addAxisToTriggerMapping":   // the wheel: the trigger of a turn up, then down
                        if (words[3] == "IDFMouse" && words[4] == "IDAxis_2")
                        {
                            Put(binds, words[1], alternate, "WheelUp");
                            Put(binds, words[2], alternate, "WheelDown");
                        }
                        break;
                }
            }
            return binds;
        }

        static void Put(string[][] binds, string trigger, bool alternate, string bind)
        {
            int index = Array.FindIndex(All, a => a.Trigger == trigger);
            if (index >= 0) binds[index][alternate ? 1 : 0] = bind;
        }

        // PR's names of the keys (IDKey_ less), by their DirectInput numbers (Code/BF2/IO/Input/Input.h).
        static readonly Dictionary<string, int> PrKeys = (
            "Escape=1 1=2 2=3 3=4 4=5 5=6 6=7 7=8 8=9 9=10 0=11 Minus=12 Equals=13 Backspace=14 Tab=15 Q=16 W=17 E=18 R=19 " +
            "T=20 Y=21 U=22 I=23 O=24 P=25 LeftBracket=26 RightBracket=27 Enter=28 LeftCtrl=29 A=30 S=31 D=32 F=33 G=34 H=35 " +
            "J=36 K=37 L=38 Semicolon=39 Apostrophe=40 Grave=41 LeftShift=42 Backslash=43 Z=44 X=45 C=46 V=47 B=48 N=49 M=50 " +
            "Comma=51 Period=52 Slash=53 RightShift=54 Multiply=55 LeftAlt=56 Space=57 Capital=58 F1=59 F2=60 F3=61 F4=62 " +
            "F5=63 F6=64 F7=65 F8=66 F9=67 F10=68 Numlock=69 ScrollLock=70 Numpad7=71 Numpad8=72 Numpad9=73 Subtract=74 " +
            "Numpad4=75 Numpad5=76 Numpad6=77 Add=78 Numpad1=79 Numpad2=80 Numpad3=81 Numpad0=82 Decimal=83 OEM_102=86 " +
            "F11=87 F12=88 F13=100 F14=101 F15=102 Kana=112 Convert=121 NoConvert=123 Yen=125 NumpadEquals=141 " +
            "PrevTrack=144 At=145 Colon=146 Underline=147 Kanji=148 Stop=149 Ax=150 Unlabeled=151 NextTrack=153 " +
            "NumpadEnter=156 RightCtrl=157 Mute=160 Calculator=161 PlayPause=162 MediaStop=164 VolumeDown=174 VolumeUp=176 " +
            "WebHome=178 NumpadComma=179 Divide=181 PrintScreen=183 RightAlt=184 Pause=197 Home=199 ArrowUp=200 PageUp=201 " +
            "ArrowLeft=203 ArrowRight=205 End=207 ArrowDown=208 PageDown=209 Insert=210 Delete=211 LeftWin=219 RightWin=220 " +
            "AppMenu=221 Power=222 Sleep=223 Wake=227 WebSearch=229 WebFavorites=230 WebRefresh=231 WebStop=232 " +
            "WebForward=233 WebBack=234 MyComputer=235 Mail=236 MediaSelect=237")
            .Split(' ').Select(p => p.Split('='))
            .ToDictionary(p => p[0], p => int.Parse(p[1]), StringComparer.OrdinalIgnoreCase);

        // ---- one bind ----

        [Flags]
        public enum BindMods { None = 0, Shift = 1, Ctrl = 2, Alt = 4 }

        sealed class Bind
        {
            public BindMods Mods;
            public string Kind;           // Key, Mouse, WheelUp, WheelDown
            public int Code;
        }

        static Bind Parse(string text)
        {
            if (string.IsNullOrEmpty(text)) return null;
            var bind = new Bind();
            foreach (var mod in new[] { Tuple.Create("Shift+", BindMods.Shift), Tuple.Create("Ctrl+", BindMods.Ctrl),
                                        Tuple.Create("Alt+", BindMods.Alt) })
                if (text.StartsWith(mod.Item1)) { bind.Mods |= mod.Item2; text = text.Substring(mod.Item1.Length); }
            int code;
            if (text == "WheelUp" || text == "WheelDown") bind.Kind = text;
            else if (text.StartsWith("Key") && int.TryParse(text.Substring(3), out code) && code > 0 && code < 255)
            { bind.Kind = "Key"; bind.Code = code; }
            else if (text.StartsWith("Mouse") && int.TryParse(text.Substring(5), out code) && code >= 1 && code <= 8)
            { bind.Kind = "Mouse"; bind.Code = code; }
            else return null;
            return bind;
        }

        static string Prefix(BindMods mods) =>
            ((mods & BindMods.Shift) != 0 ? "Shift+" : "") + ((mods & BindMods.Ctrl) != 0 ? "Ctrl+" : "") +
            ((mods & BindMods.Alt) != 0 ? "Alt+" : "");

        public static BindMods ModsFrom(KeyModifiers mods) =>
            (mods.HasFlag(KeyModifiers.Shift) ? BindMods.Shift : BindMods.None) |
            (mods.HasFlag(KeyModifiers.Control) ? BindMods.Ctrl : BindMods.None) |
            (mods.HasFlag(KeyModifiers.Alt) ? BindMods.Alt : BindMods.None);

        // The bind for a pressed key: its DirectInput number (PC set-1 scancode, +128 for the keys
        // the keyboard sends with a prefix), from the physical key where there is one.
        public static string FromPhysical(PhysicalKey physical, Key logical, BindMods modifiers)
        {
            int code = CodeFor(physical, logical);
            return code == 0 ? null : Prefix(modifiers) + "Key" + code;
        }

        public static int CodeFor(PhysicalKey physical, Key logical)
        {
            int code = ScanCodeFromName(physical.ToString());
            return code != 0 ? code : ScanCodeFromName(logical.ToString());
        }

        public static string FromButtonNumber(int number, BindMods mods) =>
            number < 1 || number > 8 ? null : Prefix(mods) + "Mouse" + number;

        public static string FromWheel(double deltaY, BindMods mods) =>
            deltaY == 0 ? null : Prefix(mods) + (deltaY > 0 ? "WheelUp" : "WheelDown");

        // The key or button without its modifiers: two binds on it are told apart by them.
        public static string Input(string bind)
        {
            Bind b = Parse(bind);
            return b == null ? "" : b.Kind == "Key" || b.Kind == "Mouse" ? b.Kind + b.Code : b.Kind;
        }

        // The console's key opens the console: it cannot be chosen (Esc clears a shortcut).
        public static bool Reserved(int code) => code == ConsoleKey;
        const int ConsoleKey = 41;

        public static bool IsModifier(int code) => code == 42 || code == 54 || code == 29 || code == 157 || code == 56 || code == 184;

        public static BindMods ModifierOf(int code) =>
            code == 42 || code == 54 ? BindMods.Shift :
            code == 29 || code == 157 ? BindMods.Ctrl :
            code == 56 || code == 184 ? BindMods.Alt : BindMods.None;

        // A key's DirectInput number from an Avalonia key name (physical SDL-style or logical),
        // layout-independent: letters and digits by position, extended keys at +128.
        static int ScanCodeFromName(string name)
        {
            if (string.IsNullOrEmpty(name) || name == "None") return 0;
            string n = name.Trim();
            if (n.Length == 4 && n.StartsWith("Key", StringComparison.OrdinalIgnoreCase)) n = n.Substring(3);
            if (n.Length == 1 && char.IsLetter(n[0]))
            {
                char c = char.ToUpperInvariant(n[0]);
                string[] rows = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
                int[] starts = { 2, 16, 30, 44 };
                for (int r = 0; r < rows.Length; r++)
                {
                    int at = rows[r].IndexOf(c);
                    if (at >= 0) return starts[r] + at;
                }
                return 0;
            }
            if (n.Length == 2 && char.IsDigit(n[0]) && n[1] == '0') return 11;
            if (n.Length == 1 && char.IsDigit(n[0])) return n[0] == '0' ? 11 : n[0] - '0' + 1;
            if (n.StartsWith("D", StringComparison.OrdinalIgnoreCase) && n.Length == 2 && char.IsDigit(n[1]))
                return n[1] == '0' ? 11 : n[1] - '0' + 1;
            if (n.StartsWith("Digit", StringComparison.OrdinalIgnoreCase) && n.Length == 6 && char.IsDigit(n[5]))
                return n[5] == '0' ? 11 : n[5] - '0' + 1;
            if (n.StartsWith("F", StringComparison.OrdinalIgnoreCase) && int.TryParse(n.Substring(1), out int f))
            {
                if (f >= 1 && f <= 10) return 58 + f;
                if (f == 11) return 87;
                if (f == 12) return 88;
                if (f >= 13 && f <= 24) return 87 + f;
                return 0;
            }
            int code;
            if (PrKeys.TryGetValue(n, out code)) return code;
            if (Aliases.TryGetValue(n, out code)) return code;
            return 0;
        }

        // Avalonia/SDL spellings of the same keys, where they differ from PR's IDKey names.
        static readonly Dictionary<string, int> Aliases = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase)
        {
            { "BracketLeft", 26 }, { "BracketRight", 27 },
            { "ControlLeft", 29 }, { "ControlRight", 157 },
            { "ShiftLeft", 42 }, { "ShiftRight", 54 },
            { "AltLeft", 56 }, { "AltRight", 184 },
            { "MetaLeft", 219 }, { "MetaRight", 220 }, { "LeftWin", 219 }, { "RightWin", 220 },
            { "ContextMenu", 221 }, { "Menu", 221 }, { "Apps", 221 },
            { "CapsLock", 58 }, { "Equal", 13 }, { "Quote", 40 }, { "Backquote", 41 }, { "Backtick", 41 },
            { "Up", 200 }, { "Down", 208 }, { "Left", 203 }, { "Right", 205 },
            { "Decimal", 83 }, { "NumpadMultiply", 55 }, { "NumpadDivide", 181 },
            { "Return", 28 }, { "OemTilde", 41 }, { "Oem102", 86 },
        };

        // What the game itself does with a key the player gives the viewer too, of PR's own keys the window
        // does not list (the game's group has the others).
        public static string GameUse(string bind) => Input(bind) == "Key207" ? Texts.GameKeyConsole : null;   // End

        // ---- names ----

        // In a sentence, a name that ends in a mark (",", ".", Shift+-) goes in quotes.
        public static string SentenceName(string name) =>
            name.Length > 0 && !char.IsLetterOrDigit(name[name.Length - 1]) ? "\"" + name + "\"" : name;

        public static string Name(string bind)
        {
            Bind b = Parse(bind);
            if (b == null) return "";
            string prefix = Prefix(b.Mods);
            switch (b.Kind)
            {
                case "WheelUp": return prefix + Texts.WheelUp;
                case "WheelDown": return prefix + Texts.WheelDown;
                case "Mouse":
                    return prefix + (b.Code == 1 ? Texts.MouseLeft : b.Code == 2 ? Texts.MouseRight : b.Code == 3 ? Texts.MouseMiddle
                                     : Texts.MouseButton + " " + b.Code);
            }
            switch (b.Code)
            {
                case 57: return prefix + Texts.KeySpace;
                case 200: return prefix + Texts.KeyArrowUp;
                case 208: return prefix + Texts.KeyArrowDown;
                case 203: return prefix + Texts.KeyArrowLeft;
                case 205: return prefix + Texts.KeyArrowRight;
                case 42: return prefix + Texts.KeyLeftShift;
                case 54: return prefix + Texts.KeyRightShift;
                case 29: return prefix + Texts.KeyLeftCtrl;
                case 157: return prefix + Texts.KeyRightCtrl;
                case 56: return prefix + Texts.KeyLeftAlt;
                case 184: return prefix + Texts.KeyRightAlt;
            }
            return prefix + KeyName(b.Code);
        }

        // Letters, digits and F keys by their own names; the others by PR's name for the key.
        static string KeyName(int code)
        {
            string[] rows = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
            int[] starts = { 2, 16, 30, 44 };
            for (int r = 0; r < rows.Length; r++)
                if (code >= starts[r] && code < starts[r] + rows[r].Length) return rows[r][code - starts[r]].ToString();
            if (code >= 59 && code <= 68) return "F" + (code - 58);
            if (code == 87 || code == 88) return "F" + (code - 76);
            if (code >= 100 && code <= 111) return "F" + (code - 87);
            if (code >= 71 && code <= 83)
                return "Num " + "789-456+1230."[code - 71];
            switch (code)
            {
                case 1: return "Esc";
                case 14: return "Backspace";
                case 15: return "Tab";
                case 28: return "Enter";
                case 58: return "Caps Lock";
                case 69: return "Num Lock";
                case 70: return "Scroll Lock";
                case 86: return "<>\\";
                case 141: return "Num =";
                case 156: return "Num Enter";
                case 179: return "Num ,";
                case 181: return "Num /";
                case 183: return "Print Screen";
                case 197: return "Pause";
                case 199: return "Home";
                case 207: return "End";
                case 210: return "Insert";
                case 211: return "Delete";
                case 219: return "Left Win";
                case 220: return "Right Win";
                case 221: return "Menu";
                case 13: return "=";
                case 26: return "[";
                case 27: return "]";
                case 39: return ";";
                case 40: return "'";
                case 41: return "`";
                case 43: return "\\";
                case 51: return ",";
                case 52: return ".";
                case 53: return "/";
            }
            string name;
            return PrNamesByCode.TryGetValue(code, out name) ? name : "#" + code;
        }

        static readonly Dictionary<int, string> PrNamesByCode = BuildPrNamesByCode();

        static Dictionary<int, string> BuildPrNamesByCode()
        {
            var byCode = new Dictionary<int, string>();
            foreach (var pair in PrKeys)
                if (!byCode.ContainsKey(pair.Value)) byCode[pair.Value] = pair.Key;
            return byCode;
        }
    }
}
