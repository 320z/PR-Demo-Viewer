using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;

namespace PRDemoViewer
{
    // The viewer's shortcuts window: every action with its two binds, the speed step, the mouse
    // sensitivity, and whether the game takes the PR profile's own controls.
    sealed class KeysWindow : Window
    {
        readonly string file;
        readonly string[][] binds;
        readonly string[][] defaults = Keys.Defaults();
        readonly string[][] profileBinds;
        readonly double profileSensitivity;
        bool useProfile;
        double speedStep, mouseSensitivity;
        readonly Action<bool> saveProfileControls;

        int capturingAction = -1, capturingSlot;
        int heldModifier;
        bool reservedTried, showing;
        readonly HashSet<int> downCodes = new HashSet<int>();

        readonly Button[,] buttons = new Button[Keys.All.Length, Keys.PerAction];
        readonly Button[] resets = new Button[Keys.All.Length];
        readonly List<Control> actionRows = new List<Control>();
        readonly List<Control> groupTitles = new List<Control>();
        TextBox search, stepBox;
        Slider sensitivity;
        TextBlock sensitivityValue, nothing, notes = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 10, 0, 0) };
        TextBlock gameNote;
        Button stepReset, sensitivityReset;

        static IBrush Brush(string key) => (IBrush)Application.Current.FindResource(key);

        static TextBox Field()
        {
            var box = new TextBox { Background = Brush("Panel"), BorderBrush = Brush("Line"), Foreground = Brush("Text") };
            return box;
        }

        static Button Quiet(string text) =>
            new Button { Content = text, Classes = { "quiet" } };

        static Button ResetButton()
        {
            var reset = new Button { Classes = { "quiet" }, Padding = new Thickness(8, 5, 8, 5), Margin = new Thickness(6, 2, 0, 2),
                                     Content = "⟲" };
            ToolTip.SetTip(reset, Texts.KeysReset);
            return reset;
        }

        static TextBlock Label(string text) =>
            new TextBlock { Text = text, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 8, 0) };

        public KeysWindow(string file, Profile profile, bool profileControls, Action<bool> saveProfileControls)
        {
            this.file = file;
            this.saveProfileControls = saveProfileControls;
            binds = Keys.Load(file);
            speedStep = Keys.LoadSpeedStep(file);
            mouseSensitivity = Keys.LoadMouseSensitivity(file);
            profileBinds = Keys.ProfileGameBinds(profile?.ControlsFile, out profileSensitivity);
            useProfile = profileControls;
            Title = Texts.KeysTitle;
            Width = 820;
            Height = 760;
            MinWidth = 660;
            MinHeight = 480;
            WindowStartupLocation = WindowStartupLocation.CenterOwner;
            ShowInTaskbar = false;
            Background = Brush("Back");
            Foreground = Brush("Text");
            FontSize = 14;

            var heading = new TextBlock { Text = Texts.KeysTitle, FontSize = 20, FontWeight = FontWeight.SemiBold };
            search = Field();
            search.Padding = new Thickness(30, 6, 8, 6);
            search.Watermark = Texts.KeysSearch;
            search.Margin = new Thickness(0, 12, 0, 14);
            search.TextChanged += (s, e) => Filter();

            stepBox = Field();
            stepBox.Width = 70;
            stepBox.Text = Keys.StepText(speedStep);
            ToolTip.SetTip(stepBox, Texts.KeysSpeedStepRange);
            stepBox.TextChanged += (s, e) => StepTyped();
            stepBox.LostFocus += (s, e) => { stepBox.Text = Keys.StepText(speedStep); ShowStep(); };
            stepReset = ResetButton();
            stepReset.Click += (s, e) => { StopCapture(); stepBox.Text = Keys.StepText(Keys.DefaultSpeedStep); };
            var stepRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 8) };
            stepRow.Children.Add(Label(Texts.KeysSpeedStep));
            stepRow.Children.Add(stepBox);
            stepRow.Children.Add(new TextBlock { Text = "x", Foreground = Brush("Soft"), VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(6, 0, 0, 0) });
            stepRow.Children.Add(stepReset);

            nothing = new TextBlock { Text = Texts.KeysNothing, Foreground = Brush("Soft"), Margin = new Thickness(0, 14, 0, 0),
                                      IsVisible = false };

            sensitivity = new Slider { Minimum = Keys.MinMouseSensitivity, Maximum = Keys.MaxMouseSensitivity, TickFrequency = 0.05,
                                       IsSnapToTickEnabled = true, SmallChange = 0.05, LargeChange = 0.25,
                                       VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(6, 2, 0, 2),
                                       Width = 220 };
            ToolTip.SetTip(sensitivity, Texts.KeysMouseSensitivityRange);
            sensitivity.ValueChanged += (s, e) => SensitivityMoved();
            sensitivityValue = new TextBlock { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(10, 0, 0, 0), MinWidth = 36 };
            sensitivityReset = ResetButton();
            sensitivityReset.Click += (s, e) => { StopCapture(); sensitivity.Value = Keys.DefaultMouseSensitivity; };
            var sensitivityRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 8) };
            sensitivityRow.Children.Add(Label(Texts.KeysMouseSensitivity));
            sensitivityRow.Children.Add(sensitivity);
            sensitivityRow.Children.Add(sensitivityValue);
            sensitivityRow.Children.Add(sensitivityReset);

            gameNote = new TextBlock { Foreground = Brush("Soft"), FontSize = 12, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 6) };

            var option = new CheckBox { IsChecked = profileControls, Foreground = Brush("Text"), Margin = new Thickness(0, 14, 0, 0),
                                        Content = new TextBlock { Text = Texts.KeysProfileControls, TextWrapping = TextWrapping.Wrap } };
            option.Click += (s, e) =>
            {
                StopCapture();
                useProfile = option.IsChecked == true;
                saveProfileControls(useProfile);
                ShowAll();
            };

            // While the profile's controls are used, what is greyed stays as it is.
            var all = Quiet(Texts.KeysDefaults);
            all.Click += (s, e) =>
            {
                StopCapture();
                for (int a = 0; a < Keys.All.Length; a++)
                    if (Editable(a))
                        for (int i = 0; i < Keys.PerAction; i++) binds[a][i] = defaults[a][i];
                speedStep = Keys.DefaultSpeedStep;
                stepBox.Text = Keys.StepText(speedStep);
                if (!useProfile) mouseSensitivity = Keys.DefaultMouseSensitivity;
                Changed();
            };
            var close = Quiet(Texts.KeysClose);
            close.IsCancel = true;
            close.Click += (s, e) => Close();
            var buttonsRow = new DockPanel { Margin = new Thickness(0, 14, 0, 0) };
            DockPanel.SetDock(close, Dock.Right);
            buttonsRow.Children.Add(close);
            buttonsRow.Children.Add(all);

            var table = new StackPanel { Margin = new Thickness(0, 10, 0, 0) };
            BuildTable(table);

            var root = new StackPanel { Margin = new Thickness(18) };
            root.Children.Add(heading);
            root.Children.Add(search);
            root.Children.Add(stepRow);
            root.Children.Add(sensitivityRow);
            root.Children.Add(nothing);
            root.Children.Add(notes);
            root.Children.Add(option);
            root.Children.Add(gameNote);
            root.Children.Add(table);
            root.Children.Add(buttonsRow);
            Content = new ScrollViewer { Content = root };

            ShowAll();

            // Losing focus mid-press can lose the matching KeyUp: forget every held modifier (and the
            // capture) so nothing stays stuck down.
            Deactivated += (s, e) => { downCodes.Clear(); heldModifier = 0; if (capturingAction >= 0) StopCapture(); };

            AddHandler(InputElement.KeyDownEvent, OnKeyDown, RoutingStrategies.Tunnel, handledEventsToo: true);
            AddHandler(InputElement.KeyUpEvent, OnKeyUp, RoutingStrategies.Tunnel, handledEventsToo: true);
            AddHandler(InputElement.PointerPressedEvent, OnPointerPressed, RoutingStrategies.Tunnel, handledEventsToo: true);
            AddHandler(InputElement.PointerWheelChangedEvent, OnWheel, RoutingStrategies.Tunnel, handledEventsToo: true);
        }

        void BuildTable(StackPanel table)
        {
            int group = -1;
            for (int a = 0; a < Keys.All.Length; a++)
            {
                if (Keys.All[a].Group != group)
                {
                    group = Keys.All[a].Group;
                    var title = new TextBlock { Text = Texts.KeysGroup(group), FontSize = 16, FontWeight = FontWeight.SemiBold,
                                                Margin = new Thickness(0, 16, 0, 6) };
                    groupTitles.Add(title);
                    table.Children.Add(title);
                    var header = new Grid { Margin = new Thickness(0, 0, 0, 4) };
                    header.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                    header.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(200) });
                    header.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(200) });
                    header.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
                    string[] titles = { "", Texts.KeysFirst, Texts.KeysSecond, "" };
                    for (int c = 0; c < 4; c++)
                    {
                        var cell = new TextBlock { Text = titles[c], Foreground = Brush("Soft"), FontSize = 12,
                                                   Margin = new Thickness(c == 0 ? 0 : 6, 0, 0, 4) };
                        Grid.SetColumn(cell, c);
                        header.Children.Add(cell);
                    }
                    if (groupTitles.Count > 1) { /* header rows follow their group title */ }
                    new List<Control> { header }.ForEach(h => { h.Tag = "header" + group; table.Children.Add(h); groupTitles.Add(h); });
                }
                int action = a;
                var grid = new Grid { Margin = new Thickness(0, 2, 0, 2) };
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(200) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(200) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
                var name = Label(Keys.All[action].Name());
                name.TextTrimming = TextTrimming.CharacterEllipsis;
                Grid.SetColumn(name, 0);
                grid.Children.Add(name);
                for (int i = 0; i < Keys.PerAction; i++)
                {
                    int slot = i;
                    var button = new Button { Classes = { "quiet" }, Padding = new Thickness(8, 5, 8, 5), Margin = new Thickness(6, 2, 0, 2) };
                    button.Click += (s, e) => StartCapture(action, slot);
                    buttons[action, slot] = button;
                    Grid.SetColumn(button, slot + 1);
                    grid.Children.Add(button);
                }
                var reset = ResetButton();
                reset.Click += (s, e) =>
                {
                    StopCapture();
                    for (int i = 0; i < Keys.PerAction; i++) binds[action][i] = defaults[action][i];
                    Changed();
                };
                resets[action] = reset;
                Grid.SetColumn(reset, 3);
                grid.Children.Add(reset);
                actionRows.Add(grid);
                table.Children.Add(grid);
            }
        }

        string[] Shown(int a) => useProfile && profileBinds[a] != null ? profileBinds[a] : binds[a];

        double ShownSensitivity => useProfile ? profileSensitivity : mouseSensitivity;

        bool Editable(int a) => !(useProfile && Keys.All[a].Game);

        void Filter()
        {
            string query = (search.Text ?? "").Trim().ToLowerInvariant();
            bool any = false;
            var groupVisible = new bool[5];
            for (int a = 0; a < Keys.All.Length; a++)
            {
                bool show = query.Length == 0 ||
                            Keys.All[a].Name().ToLowerInvariant().Contains(query) ||
                            Shown(a).Any(b => Keys.Name(b).ToLowerInvariant().Contains(query));
                actionRows[a].IsVisible = show;
                if (show) { any = true; groupVisible[Keys.All[a].Group] = true; }
            }
            for (int g = 0; g < 5; g++)
            {
                int titleIndex = g * 2, headerIndex = g * 2 + 1;
                if (titleIndex < groupTitles.Count) groupTitles[titleIndex].IsVisible = groupVisible[g];
                if (headerIndex < groupTitles.Count) groupTitles[headerIndex].IsVisible = groupVisible[g];
            }
            nothing.IsVisible = !any;
        }

        void ShowAll()
        {
            for (int a = 0; a < Keys.All.Length; a++)
            {
                bool editable = Editable(a);
                string[] shown = Shown(a);
                for (int i = 0; i < Keys.PerAction; i++)
                {
                    bool waiting = a == capturingAction && i == capturingSlot;
                    Button button = buttons[a, i];
                    button.Content = new TextBlock { Text = waiting ? Texts.KeysPress : Keys.Name(shown[i]),
                                                     TextTrimming = TextTrimming.CharacterEllipsis,
                                                     Foreground = waiting ? Brush("Accent") : Brush("Text") };
                    button.BorderBrush = waiting ? Brush("Accent") : Brush("Line");
                    ToolTip.SetTip(button, shown[i] == "" || waiting ? null : Keys.Name(shown[i]));
                    button.IsEnabled = editable;
                }
                resets[a].IsEnabled = editable && !binds[a].SequenceEqual(defaults[a]);
            }
            gameNote.Text = useProfile ? Texts.KeysGameFromProfile : Texts.KeysGameNote;
            ShowStep();
            ShowSensitivity();
            ShowNotes();
        }

        void ShowSensitivity()
        {
            showing = true;
            sensitivity.Value = ShownSensitivity;
            showing = false;
            sensitivity.IsEnabled = !useProfile;
            sensitivity.Opacity = useProfile ? 0.4 : 1;
            sensitivityValue.Text = ShownSensitivity.ToString("0.00", CultureInfo.CurrentCulture);
            sensitivityValue.Foreground = useProfile ? Brush("Soft") : Brush("Text");
            sensitivityReset.IsEnabled = !useProfile && Math.Abs(mouseSensitivity - Keys.DefaultMouseSensitivity) > 1e-9;
        }

        // Moved by the player: saved at once, at the slider's step.
        void SensitivityMoved()
        {
            if (showing || useProfile) return;
            double value = Math.Round(sensitivity.Value / 0.05) * 0.05;
            if (Math.Abs(value - mouseSensitivity) < 1e-9) return;
            mouseSensitivity = value;
            Save();
            ShowSensitivity();
        }

        void ShowStep()
        {
            double typed;
            stepBox.BorderBrush = Keys.TryParseStep(stepBox.Text, out typed) ? Brush("Line") : Brush("Warn");
            stepReset.IsEnabled = Math.Abs(speedStep - Keys.DefaultSpeedStep) > 1e-9;
        }

        // Binds on more than one action, keys the game uses too, and the console's key just tried.
        void ShowNotes()
        {
            var lines = new List<string>();
            if (reservedTried) lines.Add(Texts.KeysReserved);
            var gameInputs = new HashSet<string>(Enumerable.Range(0, Keys.All.Length).Where(a => Keys.All[a].Game)
                                                           .SelectMany(a => Shown(a)).Where(b => b != "").Select(Keys.Input));
            foreach (string input in gameInputs)
            {
                var actions = Enumerable.Range(0, Keys.All.Length).Where(a => Shown(a).Any(b => b != "" && Keys.Input(b) == input))
                                        .Select(a => Keys.All[a].Name()).ToList();
                if (actions.Count > 1)
                    lines.Add(Texts.KeysTwice(Keys.SentenceName(Keys.Name(input)), string.Join(", ", actions)));
            }
            var used = new Dictionary<string, List<string>>();
            for (int a = 0; a < Keys.All.Length; a++)
                foreach (string bind in Shown(a).Where(b => b != "").Distinct())
                {
                    if (!used.ContainsKey(bind)) used[bind] = new List<string>();
                    used[bind].Add(Keys.All[a].Name());
                }
            foreach (var pair in used.Where(p => p.Value.Count > 1 && !gameInputs.Contains(Keys.Input(p.Key))))
                lines.Add(Texts.KeysTwice(Keys.SentenceName(Keys.Name(pair.Key)), string.Join(", ", pair.Value)));
            foreach (string bind in used.Keys)
            {
                string use = Keys.GameUse(bind);
                if (use != null) lines.Add(Texts.KeysGameToo(Keys.SentenceName(Keys.Name(bind)), use));
            }
            notes.Text = string.Join("\n", lines);
            notes.Foreground = Brush("Warn");
            notes.IsVisible = lines.Count != 0;
        }

        void Save() => Keys.Save(file, binds, speedStep, mouseSensitivity);

        void Changed()
        {
            Save();
            ShowAll();
        }

        void StepTyped()
        {
            double step;
            if (Keys.TryParseStep(stepBox.Text, out step) && Math.Abs(step - speedStep) > 1e-9)
            {
                speedStep = step;
                Save();
            }
            ShowStep();
        }

        // ---- waiting for a shortcut ----

        void StartCapture(int action, int slot)
        {
            capturingAction = action;
            capturingSlot = slot;
            heldModifier = 0;
            reservedTried = false;
            ShowAll();
        }

        void StopCapture()
        {
            if (capturingAction < 0) return;
            capturingAction = -1;
            heldModifier = 0;
            ShowAll();
        }

        void Finish(string bind)
        {
            if (capturingAction < 0 || bind == null) return;
            if (bind != "" && Keys.All[capturingAction].Game)
            {
                bind = Keys.Input(bind);                                      // without Shift, Ctrl and Alt
                if (!Keys.Fits(Keys.All[capturingAction], bind)) return;      // the wheel: still waiting
            }
            string[] own = binds[capturingAction];
            own[capturingSlot] = bind;
            for (int i = 0; i < Keys.PerAction; i++)
                if (i != capturingSlot && bind != "" && own[i] == bind) own[i] = "";
            capturingAction = -1;
            heldModifier = 0;
            Changed();
        }

        // The modifiers currently held down (Avalonia 11.2 key/pointer events carry none),
        // tracked from the keys seen going down and up.
        Keys.BindMods HeldMods()
        {
            var mods = Keys.BindMods.None;
            foreach (int code in downCodes) mods |= Keys.ModifierOf(code);
            return mods;
        }

        // Waiting, Esc clears the shortcut; otherwise it empties the search first, then closes the window.
        void OnKeyDown(object sender, KeyEventArgs e)
        {
            int code = Keys.CodeFor(e.PhysicalKey, e.Key);
            if (capturingAction < 0)
            {
                if (e.Key == Key.Escape && search.IsKeyboardFocusWithin && !string.IsNullOrEmpty(search.Text))
                {
                    search.Text = "";
                    e.Handled = true;
                }
                return;
            }
            e.Handled = true;
            if (code == 0 || !downCodes.Add(code)) return;
            if (e.Key == Key.Escape) { Finish(""); return; }
            if (Keys.Reserved(code)) { reservedTried = true; ShowNotes(); return; }
            if (Keys.IsModifier(code)) { heldModifier = code; return; }
            Finish(Keys.FromPhysical(e.PhysicalKey, e.Key, HeldMods()));
        }

        // A modifier pressed and let go alone is the bind itself, with any others still held
        // (downCodes has just lost this key, so HeldMods is already without it).
        void OnKeyUp(object sender, KeyEventArgs e)
        {
            int code = Keys.CodeFor(e.PhysicalKey, e.Key);
            downCodes.Remove(code);
            if (capturingAction < 0) return;
            e.Handled = true;
            if (code == heldModifier && code != 0)
                Finish(Keys.FromPhysical(e.PhysicalKey, e.Key, HeldMods()));
        }

        // The left button is the bind on the waiting shortcut's own box; elsewhere it gives up waiting.
        void OnPointerPressed(object sender, PointerPressedEventArgs e)
        {
            if (capturingAction < 0) return;
            var props = e.GetCurrentPoint(this).Properties;
            PointerUpdateKind kind = props.PointerUpdateKind;
            int number = kind == PointerUpdateKind.LeftButtonPressed ? 1
                       : kind == PointerUpdateKind.RightButtonPressed ? 2
                       : kind == PointerUpdateKind.MiddleButtonPressed ? 3
                       : kind == PointerUpdateKind.XButton1Pressed ? 4
                       : kind == PointerUpdateKind.XButton2Pressed ? 5 : 0;
            if (number == 0) return;
            if (number == 1 && !buttons[capturingAction, capturingSlot].IsPointerOver)
            {
                StopCapture();
                return;
            }
            e.Handled = true;
            Finish(Keys.FromButtonNumber(number, HeldMods()));
        }

        void OnWheel(object sender, PointerWheelEventArgs e)
        {
            if (capturingAction < 0 || e.Delta.Y == 0) return;
            e.Handled = true;
            Finish(Keys.FromWheel(e.Delta.Y, HeldMods()));
        }
    }
}
