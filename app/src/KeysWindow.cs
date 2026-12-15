using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;

namespace PRDemoViewer
{
    // Settings > Viewer shortcuts: each action with its primary and secondary shortcut. A click on one waits
    // for the new key, mouse button or turn of the wheel, Esc clears it; every change is saved at once (Keys.Save).
    // The game's own keys and the mouse's sensitivity are the PR profile's while its controls are used: then
    // they show the profile's, greyed.
    sealed class KeysWindow : Window
    {
        const int Columns = 4;           // action, primary, secondary, reset
        readonly string file;
        readonly string[][] binds;
        readonly string[][] defaults = Keys.Defaults();
        readonly string[][] profileBinds;
        readonly double profileSensitivity;
        double speedStep, mouseSensitivity;
        bool useProfile, showing;
        readonly Button[,] buttons = new Button[Keys.All.Length, Keys.PerAction];
        readonly Button[] resets = new Button[Keys.All.Length];
        readonly List<UIElement>[] rows = new List<UIElement>[Keys.All.Length];
        readonly List<UIElement> stepRow = new List<UIElement>(), sensitivityRow = new List<UIElement>();
        readonly Dictionary<int, TextBlock> headings = new Dictionary<int, TextBlock>();
        readonly TextBox search, stepBox;
        readonly Button stepReset, sensitivityReset;
        readonly Slider sensitivity;
        readonly TextBlock sensitivityValue, gameNote;
        readonly TextBlock nothing, notes = new TextBlock { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 10, 0, 0) };
        int capturingAction = -1, capturingSlot;
        Key heldModifier = Key.None;     // pressed alone while waiting: it is the bind if let go alone
        bool reservedTried;

        // profile: the PR profile the game would take the controls of, or null.
        public KeysWindow(string file, Profile profile, bool profileControls, Action<bool> saveProfileControls)
        {
            this.file = file;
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
            FontFamily = new FontFamily("Segoe UI");
            FontSize = 14;
            UseLayoutRounding = true;

            var heading = new TextBlock { Text = Texts.KeysTitle, FontSize = 20, FontWeight = FontWeights.SemiBold };
            search = Field();
            search.Padding = new Thickness(30, 6, 8, 6);
            search.TextChanged += (s, e) => Filter();
            var searchBox = new Grid { Margin = new Thickness(0, 12, 0, 14) };
            searchBox.Children.Add(search);
            searchBox.Children.Add(new TextBlock { Style = (Style)FindResource("Symbol"), Text = "\uE721", FontSize = 13, Foreground = Brush("Soft"),
                                                   IsHitTestVisible = false, VerticalAlignment = VerticalAlignment.Center,
                                                   Margin = new Thickness(10, 0, 0, 0) });
            var placeholder = new TextBlock { Text = Texts.KeysSearch, Foreground = Brush("Soft"), IsHitTestVisible = false,
                                              VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(33, 0, 0, 0) };
            search.TextChanged += (s, e) => placeholder.Visibility = search.Text == "" ? Visibility.Visible : Visibility.Collapsed;
            searchBox.Children.Add(placeholder);

            stepBox = Field();
            stepBox.Width = 70;
            stepBox.Text = Keys.StepText(speedStep);
            stepBox.ToolTip = Texts.KeysSpeedStepRange;
            stepBox.TextChanged += (s, e) => StepTyped();
            stepBox.LostKeyboardFocus += (s, e) => { stepBox.Text = Keys.StepText(speedStep); ShowStep(); };
            stepReset = ResetButton();
            stepReset.Click += (s, e) => { StopCapture(); stepBox.Text = Keys.StepText(Keys.DefaultSpeedStep); };
            nothing = new TextBlock { Text = Texts.KeysNothing, Foreground = Brush("Soft"), Margin = new Thickness(0, 14, 0, 0),
                                      Visibility = Visibility.Collapsed };

            sensitivity = new Slider { Minimum = Keys.MinMouseSensitivity, Maximum = Keys.MaxMouseSensitivity, TickFrequency = 0.05,
                                       IsSnapToTickEnabled = true, SmallChange = 0.05, LargeChange = 0.25,
                                       VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(6, 2, 0, 2),
                                       ToolTip = Texts.KeysMouseSensitivityRange };
            ToolTipService.SetShowOnDisabled(sensitivity, true);
            System.Windows.Automation.AutomationProperties.SetName(sensitivity, Texts.KeysMouseSensitivity);
            sensitivity.ValueChanged += (s, e) => SensitivityMoved();
            sensitivityValue = new TextBlock { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(10, 0, 0, 0), MinWidth = 36 };
            sensitivityReset = ResetButton();
            sensitivityReset.Click += (s, e) => { StopCapture(); sensitivity.Value = Keys.DefaultMouseSensitivity; };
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
            var all = new Button { Content = Texts.KeysDefaults, Style = (Style)FindResource("Quiet") };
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
            var close = new Button { Content = Texts.KeysClose, Style = (Style)FindResource("Quiet"), Margin = new Thickness(8, 0, 0, 0),
                                     IsCancel = true };
            close.Click += (s, e) => Close();
            var buttonsRow = new DockPanel { Margin = new Thickness(0, 14, 0, 0), LastChildFill = false };
            DockPanel.SetDock(close, Dock.Right);
            DockPanel.SetDock(all, Dock.Left);
            buttonsRow.Children.Add(close);
            buttonsRow.Children.Add(all);

            var bottom = new StackPanel();
            bottom.Children.Add(notes);
            bottom.Children.Add(option);
            bottom.Children.Add(buttonsRow);

            var top = new StackPanel();
            top.Children.Add(heading);
            top.Children.Add(searchBox);

            var table = new StackPanel();
            table.Children.Add(Table());
            table.Children.Add(nothing);
            var list = new ScrollViewer { VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Content = table,
                                          Padding = new Thickness(0, 0, 8, 0) };
            var page = new DockPanel { Margin = new Thickness(22, 18, 22, 18) };
            DockPanel.SetDock(top, Dock.Top);
            DockPanel.SetDock(bottom, Dock.Bottom);
            page.Children.Add(top);
            page.Children.Add(bottom);
            page.Children.Add(list);
            Content = page;

            PreviewKeyDown += OnKeyDown;
            PreviewKeyUp += OnKeyUp;
            PreviewMouseDown += OnMouseDown;
            PreviewMouseWheel += OnWheel;
            Deactivated += (s, e) => StopCapture();
            Loaded += (s, e) => search.Focus();
            ShowAll();
        }

        Brush Brush(string name) => (Brush)FindResource(name);

        TextBox Field() => new TextBox
        {
            Background = Brush("Panel"), Foreground = Brush("Text"), BorderBrush = Brush("Line"), CaretBrush = Brush("Text"),
            SelectionBrush = Brush("Accent"), Padding = new Thickness(6, 5, 6, 5), VerticalContentAlignment = VerticalAlignment.Center
        };

        Button ResetButton()
        {
            var reset = new Button { Style = (Style)FindResource("Quiet"), Padding = new Thickness(8, 5, 8, 5), Margin = new Thickness(6, 2, 0, 2),
                                     ToolTip = Texts.KeysReset, Focusable = false, VerticalAlignment = VerticalAlignment.Center,
                                     Content = new TextBlock { Style = (Style)FindResource("Symbol"), Text = "\uE7A7", FontSize = 12 } };
            ToolTipService.SetShowOnDisabled(reset, true);
            System.Windows.Automation.AutomationProperties.SetName(reset, Texts.KeysReset);
            return reset;
        }

        static void Copy(string[][] from, string[][] to)
        {
            for (int a = 0; a < to.Length; a++)
                for (int i = 0; i < Keys.PerAction; i++) to[a][i] = from[a][i];
        }

        Grid Table()
        {
            var grid = new Grid();
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(200) });
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(200) });
            grid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            Action<UIElement, int, int, List<UIElement>> place = (element, row, column, owner) =>
            {
                while (grid.RowDefinitions.Count <= row) grid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
                Grid.SetRow(element, row);
                Grid.SetColumn(element, column);
                grid.Children.Add(element);
                if (owner != null) owner.Add(element);
            };
            int at = 0;
            string[] titles = { Texts.KeysAction, Texts.KeysFirst, Texts.KeysSecond };
            for (int c = 0; c < titles.Length; c++)
                place(new TextBlock { Text = titles[c], Foreground = Brush("Soft"), FontSize = 12, Margin = new Thickness(c == 0 ? 0 : 6, 0, 0, 4) },
                      at, c, null);
            at++;
            int group = -1;
            for (int a = 0; a < Keys.All.Length; a++)
            {
                KeyAction action = Keys.All[a];
                if (action.Group != group)
                {
                    group = action.Group;
                    var title = new TextBlock { Text = Texts.KeysGroup(group), FontSize = 16, FontWeight = FontWeights.SemiBold,
                                                Foreground = Brush("Accent"), Margin = new Thickness(0, 14, 0, 6) };
                    Grid.SetColumnSpan(title, Columns);
                    headings[group] = title;
                    place(title, at++, 0, null);
                    if (action.Game)
                    {
                        Grid.SetColumnSpan(gameNote, Columns);
                        place(gameNote, at++, 0, null);
                    }
                }
                rows[a] = new List<UIElement>();
                place(Label(action.Name()), at, 0, rows[a]);
                for (int i = 0; i < Keys.PerAction; i++)
                    place(Cell(a, i), at, 1 + i, rows[a]);
                int index = a;
                resets[a] = ResetButton();
                resets[a].Click += (s, e) =>
                {
                    StopCapture();
                    for (int i = 0; i < Keys.PerAction; i++) binds[index][i] = defaults[index][i];
                    Changed();
                };
                place(resets[a], at, 3, rows[a]);
                at++;
                if (action.Id == "slower")
                {
                    var field = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(6, 2, 0, 2) };
                    field.Children.Add(stepBox);
                    field.Children.Add(new TextBlock { Text = "x", Foreground = Brush("Soft"), VerticalAlignment = VerticalAlignment.Center,
                                                       Margin = new Thickness(6, 0, 0, 0) });
                    place(Label(Texts.KeysSpeedStep), at, 0, stepRow);
                    place(field, at, 1, stepRow);
                    place(stepReset, at, 3, stepRow);
                    at++;
                }
            }
            var slide = new DockPanel();
            DockPanel.SetDock(sensitivityValue, Dock.Right);
            slide.Children.Add(sensitivityValue);
            slide.Children.Add(sensitivity);
            Grid.SetColumnSpan(slide, 2);
            place(Label(Texts.KeysMouseSensitivity), at, 0, sensitivityRow);
            place(slide, at, 1, sensitivityRow);
            place(sensitivityReset, at, 3, sensitivityRow);
            return grid;
        }

        // The game's own keys and the mouse's sensitivity are the profile's while its controls are used.
        bool Editable(int action) => !useProfile || !Keys.All[action].Game;

        string[] Shown(int action) => Editable(action) ? binds[action] : profileBinds[action];

        double ShownSensitivity => useProfile ? profileSensitivity : mouseSensitivity;

        static TextBlock Label(string text) => new TextBlock { Text = text, VerticalAlignment = VerticalAlignment.Center,
                                                               TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 2, 10, 2) };

        FrameworkElement Cell(int action, int slot)
        {
            var bind = new Button { Style = (Style)FindResource("Quiet"), Padding = new Thickness(8, 5, 8, 5), Margin = new Thickness(6, 2, 0, 2) };
            bind.Click += (s, e) => StartCapture(action, slot);
            buttons[action, slot] = bind;
            return bind;
        }

        // ---- search ----

        // Without accents and case: "veloc" finds "Aumentar velocidade".
        static string Plain(string text)
        {
            var plain = new StringBuilder();
            foreach (char c in (text ?? "").Normalize(NormalizationForm.FormD))
                if (CharUnicodeInfo.GetUnicodeCategory(c) != UnicodeCategory.NonSpacingMark) plain.Append(char.ToLowerInvariant(c));
            return plain.ToString();
        }

        bool Matches(string words, IEnumerable<string> texts)
        {
            string all = Plain(string.Join(" ", texts));
            return words.Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries).All(all.Contains);
        }

        // The actions whose name or shortcuts have every word typed, and their groups' titles.
        void Filter()
        {
            StopCapture();
            string words = Plain(search.Text);
            var shownGroups = new HashSet<int>();
            for (int a = 0; a < Keys.All.Length; a++)
            {
                bool shown = Matches(words, new[] { Keys.All[a].Name() }.Concat(Shown(a).Select(Keys.Name)));
                foreach (UIElement element in rows[a]) element.Visibility = shown ? Visibility.Visible : Visibility.Collapsed;
                if (shown) shownGroups.Add(Keys.All[a].Group);
                if (Keys.All[a].Id == "slower")
                {
                    bool step = shown || Matches(words, new[] { Texts.KeysSpeedStep });
                    foreach (UIElement element in stepRow) element.Visibility = step ? Visibility.Visible : Visibility.Collapsed;
                    if (step) shownGroups.Add(Keys.All[a].Group);
                }
            }
            bool feel = Matches(words, new[] { Texts.KeysMouseSensitivity });
            foreach (UIElement element in sensitivityRow) element.Visibility = feel ? Visibility.Visible : Visibility.Collapsed;
            if (feel) shownGroups.Add(Keys.All.Last().Group);
            foreach (var pair in headings) pair.Value.Visibility = shownGroups.Contains(pair.Key) ? Visibility.Visible : Visibility.Collapsed;
            gameNote.Visibility = shownGroups.Contains(Keys.All.Last().Group) ? Visibility.Visible : Visibility.Collapsed;
            nothing.Visibility = shownGroups.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
        }

        // ---- showing ----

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
                    button.ToolTip = shown[i] == "" || waiting ? null : Keys.Name(shown[i]);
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
            // A key of the game's own is down whatever else is held: Shift+Q is the game's Q too.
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
            notes.Visibility = lines.Count == 0 ? Visibility.Collapsed : Visibility.Visible;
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
            heldModifier = Key.None;
            reservedTried = false;
            ShowAll();
        }

        void StopCapture()
        {
            if (capturingAction < 0) return;
            capturingAction = -1;
            heldModifier = Key.None;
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
            heldModifier = Key.None;
            Changed();
        }

        static bool IsModifier(Key key) => key == Key.LeftShift || key == Key.RightShift || key == Key.LeftCtrl ||
                                           key == Key.RightCtrl || key == Key.LeftAlt || key == Key.RightAlt;

        static ModifierKeys ModifierOf(Key key) =>
            key == Key.LeftShift || key == Key.RightShift ? ModifierKeys.Shift
            : key == Key.LeftCtrl || key == Key.RightCtrl ? ModifierKeys.Control
            : key == Key.LeftAlt || key == Key.RightAlt ? ModifierKeys.Alt : ModifierKeys.None;

        static ModifierKeys Held => Keyboard.Modifiers & (ModifierKeys.Shift | ModifierKeys.Control | ModifierKeys.Alt);

        // Waiting, Esc clears the shortcut; otherwise it empties the search first, then closes the window.
        void OnKeyDown(object sender, KeyEventArgs e)
        {
            Key key = e.Key == Key.System ? e.SystemKey : e.Key;
            if (capturingAction < 0)
            {
                if (key == Key.Escape && search.IsKeyboardFocusWithin && search.Text != "")
                {
                    search.Text = "";
                    e.Handled = true;
                }
                return;
            }
            e.Handled = true;
            if (e.IsRepeat || key == Key.ImeProcessed || key == Key.DeadCharProcessed) return;
            if (key == Key.Escape) { Finish(""); return; }
            if (Keys.Reserved(key)) { reservedTried = true; ShowNotes(); return; }
            if (IsModifier(key)) { heldModifier = key; return; }
            Finish(Keys.FromKey(key, Held));
        }

        // A modifier pressed and let go alone is the bind itself, with any others still held.
        void OnKeyUp(object sender, KeyEventArgs e)
        {
            if (capturingAction < 0) return;
            e.Handled = true;
            Key key = e.Key == Key.System ? e.SystemKey : e.Key;
            if (key == heldModifier && key != Key.None)
                Finish(Keys.FromKey(key, Held & ~ModifierOf(key)));
        }

        // The left button is the bind on the waiting shortcut's own box; elsewhere it gives up waiting.
        void OnMouseDown(object sender, MouseButtonEventArgs e)
        {
            if (capturingAction < 0) return;
            if (e.ChangedButton == MouseButton.Left && !buttons[capturingAction, capturingSlot].IsMouseOver)
            {
                StopCapture();
                return;
            }
            e.Handled = true;
            Finish(Keys.FromButton(e.ChangedButton, Held));
        }

        void OnWheel(object sender, MouseWheelEventArgs e)
        {
            if (capturingAction < 0 || e.Delta == 0) return;
            e.Handled = true;
            Finish(Keys.FromWheel(e.Delta, Held));
        }
    }
}
