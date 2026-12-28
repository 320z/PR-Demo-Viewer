using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform.Storage;

namespace PRDemoViewer
{
    // A row of the list.
    sealed class Row : INotifyPropertyChanged
    {
        public Demo Demo;
        public string Name { get; set; }
        public string When => Demo.Recorded.ToString("dd/MM/yyyy HH:mm", CultureInfo.InvariantCulture) + "   " +
                              (Minutes == 0 ? "" : Minutes + " min   ") + (Demo.Size / 1048576.0).ToString("0") + " MB";
        public string Where => Demo.ServerShort;

        Bitmap picture;
        public Bitmap Picture
        {
            get { return picture; }
            set { picture = value; PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(Picture))); }
        }

        // Zero while it is not known.
        int minutes;
        public int Minutes
        {
            get { return minutes; }
            set { minutes = value; PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(nameof(When))); }
        }
        public event PropertyChangedEventHandler PropertyChanged;
    }

    public partial class MainWindow : Window
    {
        readonly string data;
        readonly Reports reports;
        readonly Dictionary<string, string> settings = new Dictionary<string, string>();
        readonly ObservableCollection<Row> rows = new ObservableCollection<Row>();
        readonly Durations durations;
        readonly Dictionary<string, Bitmap> thumbnails = new Dictionary<string, Bitmap>(StringComparer.OrdinalIgnoreCase);
        Installation pr;
        Process game;
        bool filling;    // the profiles are being filled: a selection is not the player's
        bool updateDismissed;
        Update update;

        internal const string DiscordName = "samwka";

        internal MainWindow(string data, string file, Reports reports)
        {
            this.data = data;
            this.reports = reports;
            durations = new Durations(Path.Combine(data, "durations.txt"));
            InitializeComponent();
            List.ItemsSource = rows;
            GitHubPath.Data = StreamGeometry.Parse(Brands.GitHub);
            YouTubePath.Data = StreamGeometry.Parse(Brands.YouTube);
            TikTokPath.Data = StreamGeometry.Parse(Brands.TikTok);
            DiscordPath.Data = StreamGeometry.Parse(Brands.Discord);
            TrySetIcon();
            if (Screens.Primary != null)
            {
                Screen.Width = Screens.Primary.Bounds.Width;
                Screen.Height = Screens.Primary.Bounds.Height;
            }
            AddHandler(DragDrop.DropEvent, OnDrop);
            PropertyChanged += OnWindowPropertyChanged;   // the custom title bar's border and glyphs

            LoadSettings();
            Texts.Use(Setting("language"));
            foreach (UiLanguage language in UiLanguage.All)
            {
                var item = new MenuItem { Header = language.Name, Tag = language, ToggleType = MenuItemToggleType.Radio };
                item.Click += OnLanguage;
                LanguageItem.Items.Add(item);
            }

            pr = Installation.At(Setting("folder")) ?? Installation.Find();
            Fill();
            StartLive();
            if (!DemoOpen) Task.Run(reports.GatherUnfinished);
            ShowTexts();
            if (file != null) Add(file);
            FindUpdate();
        }

        void TrySetIcon()
        {
            try
            {
                // app.png is the 256px PNG frame extracted from app.ico: Avalonia decodes PNG
                // reliably on Linux, where .ico support is best-effort. ICO stays as fallback.
                var png = new Uri("avares://PRDemoViewer.Linux/app.png");
                if (Avalonia.Platform.AssetLoader.Exists(png))
                    using (var stream = Avalonia.Platform.AssetLoader.Open(png))
                    {
                        Icon = new WindowIcon(stream);
                        return;
                    }
                var uri = new Uri("avares://PRDemoViewer.Linux/app.ico");
                if (Avalonia.Platform.AssetLoader.Exists(uri))
                    using (var stream = Avalonia.Platform.AssetLoader.Open(uri))
                        Icon = new WindowIcon(stream);
            }
            catch (Exception)
            {
                // The icon is a nicety; the desktop theme's default will do.
            }
        }

        // Every text that does not depend on a demo, in the current language.
        void ShowTexts()
        {
            OpenText.Text = Texts.OpenFile;
            ToolTip.SetTip(RefreshButton, Texts.Refresh);
            SettingsItem.Header = Texts.Settings;
            LanguageItem.Header = Texts.Language;
            foreach (MenuItem item in LanguageItem.Items) item.IsChecked = item.Tag == Texts.Current;
            KeysItem.Header = Texts.KeysItem;
            FolderItem.Header = Texts.ChangeFolder;
            UpdatesItem.Header = Texts.LookForUpdates;
            UpdatesItem.IsChecked = LooksForUpdates;
            ReportsItem.Header = Texts.OpenReports;
            UninstallItem.Header = Texts.Uninstall;
            ExitItem.Header = Texts.Exit;
            ChooseFolderButton.Content = Texts.ChangeFolder;
            ProfileLabel.Text = Texts.ProfileLabel;
            ProfileNote.Text = Texts.ProfileNote;
            ShowAuthor();
            ShowLiveTexts();
            ToolTip.SetTip(DiscordButton, "Discord: " + DiscordName);
            ShowUpdate();
            ShowStatus();
            ShowDetails();
        }

        // Upstream credit (GPL-3.0) kept; the Linux port adds its own name beside it.
        void ShowAuthor() => CreatedBy.Text = "Created by samu · Linux port by 320z  v" + Update.Current.ToString(3);

        void OnLanguage(object sender, RoutedEventArgs e)
        {
            string code = ((UiLanguage)((MenuItem)sender).Tag).Code;
            Save("language", code);
            Texts.Use(code);
            ShowTexts();
        }

        static void OpenExternal(string url)
        {
            try { Process.Start(new ProcessStartInfo("xdg-open", "\"" + url.Replace("\"", "") + "\"") { UseShellExecute = false }); }
            catch (Exception) { /* no browser/xdg-open: nothing to do */ }
        }

        void OnSiteUpdate(object sender, RoutedEventArgs e) => OpenExternal(Update.Page);

        void OnMark(object sender, RoutedEventArgs e) => OpenExternal((string)((Button)sender).Tag);

        async void OnDiscord(object sender, RoutedEventArgs e)
        {
            // Another program may hold the clipboard: the name is in the text either way.
            try { await Clipboard.SetTextAsync(DiscordName); CreatedBy.Text = Texts.DiscordCopied(DiscordName); }
            catch (Exception) { CreatedBy.Text = Texts.DiscordCopied(DiscordName); }
        }

        bool LooksForUpdates => Setting("updates") != "off";

        async void FindUpdate()
        {
            if (Directory.Exists(Update.Folder(data)))
                try { Directory.Delete(Update.Folder(data), true); }
                catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }
            if (!LooksForUpdates) return;
            update = await Task.Run(Update.Find);
            ShowUpdate();
        }

        void ShowUpdate()
        {
            UpdateBar.IsVisible = update != null && !updateDismissed;
            if (update == null) return;
            UpdateText.Text = Texts.UpdateFound(update.Version) + " · see the releases page for details";
            UpdatePage.Content = Texts.WhatChanged;
            UpdateButton.Content = Texts.Download;    // on Linux, the releases page is the download
        }

        void OnUpdate(object sender, RoutedEventArgs e) => OpenExternal(Update.Page);

        void OnNotNow(object sender, RoutedEventArgs e)
        {
            updateDismissed = true;
            ShowUpdate();
        }

        void OnUpdates(object sender, RoutedEventArgs e)
        {
            Save("updates", LooksForUpdates ? "off" : "on");
            UpdatesItem.IsChecked = LooksForUpdates;
            if (LooksForUpdates) FindUpdate();
        }

        void OnReports(object sender, RoutedEventArgs e) => reports.Show(reports.Newest());

        // The viewer's keys, and whether the game takes the PR profile's own controls (mouse, Q, Tab...).
        string KeysFile => Path.Combine(data, "keys.txt");
        bool ProfileControls => Setting("profilecontrols") == "on";

        async void OnKeys(object sender, RoutedEventArgs e) =>
            await new KeysWindow(KeysFile, (Profile)Profiles.SelectedItem, ProfileControls,
                                 on => Save("profilecontrols", on ? "on" : "off")).ShowDialog(this);

        // settings.txt holds one key=value per line.
        string SettingsFile => Path.Combine(data, "settings.txt");

        string Setting(string key)
        {
            string value;
            return settings.TryGetValue(key, out value) ? value : null;
        }

        void LoadSettings()
        {
            if (!File.Exists(SettingsFile)) return;
            foreach (string line in File.ReadAllLines(SettingsFile))
            {
                int at = line.IndexOf('=');
                if (at > 0) settings[line.Substring(0, at)] = line.Substring(at + 1);
            }
        }

        void Save(string key, string value)
        {
            settings[key] = value;
            File.WriteAllLines(SettingsFile, settings.Select(p => p.Key + "=" + p.Value));
        }

        async Task<bool> Ask(string text)
        {
            var dialog = new Window
            {
                Title = Title, Width = 440, Height = 180, WindowStartupLocation = WindowStartupLocation.CenterOwner,
                Content = new StackPanel
                {
                    Margin = new Thickness(18), Spacing = 14,
                    Children =
                    {
                        new TextBlock { Text = text, TextWrapping = TextWrapping.Wrap },
                        new StackPanel
                        {
                            Orientation = Avalonia.Layout.Orientation.Horizontal, HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Right, Spacing = 8,
                            Children =
                            {
                                new Button { Content = Texts.CloseDemoFirst, IsCancel = true },
                            },
                        },
                    },
                },
            };
            var panel = (StackPanel)dialog.Content;
            var row = (StackPanel)panel.Children[1];
            var no = (Button)row.Children[0];
            no.Content = "No";
            no.Click += (s, e) => dialog.Close(false);
            var yes = new Button { Content = "Yes", Classes = { "primary" } };
            yes.Click += (s, e) => dialog.Close(true);
            row.Children.Insert(0, yes);
            return await dialog.ShowDialog<bool>(this);
        }

        async void AskMessage(string text)
        {
            var dialog = new Window
            {
                Title = Title, Width = 440, Height = 180, WindowStartupLocation = WindowStartupLocation.CenterOwner,
                Content = new StackPanel
                {
                    Margin = new Thickness(18), Spacing = 14,
                    Children =
                    {
                        new TextBlock { Text = text, TextWrapping = TextWrapping.Wrap },
                        new Button { Content = "OK", Classes = { "primary" }, HorizontalAlignment = Avalonia.Layout.HorizontalAlignment.Right, IsDefault = true },
                    },
                },
            };
            ((Button)((StackPanel)dialog.Content).Children[1]).Click += (s, e) => dialog.Close();
            await dialog.ShowDialog(this);
        }

        // The PR profiles. The last one used in PR is selected until the player picks another here.
        void FillProfiles()
        {
            filling = true;
            Profiles.ItemsSource = Profile.All();
            Profiles.SelectedItem = Profiles.Items.Cast<Profile>().FirstOrDefault(p => p.Key == Setting("profile"))
                                    ?? Profiles.Items.Cast<Profile>().FirstOrDefault();
            filling = false;
            ProfilePanel.IsVisible = Profiles.Items.Count > 0;
        }

        void OnProfile(object sender, SelectionChangedEventArgs e)
        {
            if (filling || Profiles.SelectedItem == null) return;
            Save("profile", ((Profile)Profiles.SelectedItem).Key);
        }

        void Fill()
        {
            FillProfiles();
            string selected = (List.SelectedItem as Row)?.Demo.Path;
            rows.Clear();
            foreach (Demo demo in Installation.DemoFolders().Where(Directory.Exists)
                         .SelectMany(f => Directory.GetFiles(f, "*.bf2demo"))
                         .Select(Demo.Read).Where(d => d != null).OrderByDescending(d => d.Recorded))
                rows.Add(NewRow(demo));
            List.SelectedItem = rows.FirstOrDefault(r => r.Demo.Path == selected) ?? rows.FirstOrDefault();
            ShowStatus();
            ShowDetails();
        }

        void ShowStatus()
        {
            string text = pr == null ? Texts.NotFound : rows.Count == 0 ? Texts.NoDemos : Texts.Ready(rows.Count);
            if (text.Contains("{0}"))
            {
                string folders = string.Join(", ", Installation.DemoFolders());
                text = text.Replace("{0}", rows.Count.ToString() + " (" + folders + ")");
            }
            Status.Text = text;
            ToolTip.SetTip(Status, text);
            EmptyStatePanel.IsVisible = pr == null;
            NoDemosHint.IsVisible = pr != null && rows.Count == 0;
        }

        Row NewRow(Demo demo)
        {
            var row = new Row { Demo = demo, Name = pr == null ? demo.Map : pr.MapName(demo.Map) };
            if (pr != null) LoadThumbnail(row);
            LoadDuration(row);
            return row;
        }

        async void LoadDuration(Row row)
        {
            int minutes = await durations.Minutes(row.Demo);
            if (minutes == 0) return;
            row.Minutes = minutes;
            if (List.SelectedItem == row) WhenLabel.Text = row.When;
        }

        async void LoadThumbnail(Row row) => row.Picture = await Thumbnail(row.Demo.Map);

        async Task<Bitmap> Thumbnail(string map)
        {
            Bitmap picture;
            if (!thumbnails.TryGetValue(map, out picture))
            {
                string path = pr.MapPicture(map);
                picture = thumbnails[map] = await Task.Run(() => MapPicture.Load(path, true));
            }
            return picture;
        }

        // The large picture of the right panel; the last one is kept, as it is asked for again and again.
        string largePath;
        Bitmap largePicture;

        async Task<Bitmap> LargePicture(string path)
        {
            if (path == largePath) return largePicture;
            Bitmap picture = await Task.Run(() => MapPicture.Load(path, false));
            largePath = path;
            return largePicture = picture;
        }

        // Selects a demo from anywhere on the disk, adding it to the list when it is not there.
        void Add(string path)
        {
            path = Path.GetFullPath(path);
            Row row = rows.FirstOrDefault(r => string.Equals(r.Demo.Path, path, StringComparison.OrdinalIgnoreCase));
            if (row == null)
            {
                Demo demo = Demo.Read(path);
                if (demo == null) { Status.Text = Texts.BadDemo(Path.GetFileName(path)); return; }
                rows.Insert(0, row = NewRow(demo));
            }
            List.SelectedItem = row;
            List.ScrollIntoView(row);
        }

        void OnSelect(object sender, SelectionChangedEventArgs e) => ShowDetails();

        void ShowDetails()
        {
            if (LiveShown) ShowLiveDetails();
            else ShowDemoDetails();
        }

        async void ShowDemoDetails()
        {
            LiveActions.IsVisible = false;
            var row = List.SelectedItem as Row;
            Details.IsVisible = row != null;
            WarningLabel.Text = "";
            WatchButton.Content = game == null ? Texts.Watch : Texts.Running;
            WatchButton.IsEnabled = row != null && pr != null && game == null && pr.HasMap(row.Demo.Map);
            ToolTip.SetTip(WatchButton,
                row == null ? "Select a demo first"
                : pr == null ? "Choose your Project Reality folder first"
                : game != null ? "A demo is already open"
                : !pr.HasMap(row.Demo.Map) ? Texts.MapMissing(row.Name)
                : Texts.Watch + ": " + row.Name);
            if (row == null) { Picture.Source = null; return; }

            Demo demo = row.Demo;
            MapLabel.Text = row.Name;
            WhenLabel.Text = row.When;
            ServerLabel.Text = demo.ServerShort;
            FileLabel.Text = demo.FileName;
            if (pr == null) { Picture.Source = null; return; }
            if (!pr.HasMap(demo.Map)) WarningLabel.Text = Texts.MapMissing(row.Name);
            else if (demo.Version != null && pr.Version != null && demo.Version != pr.Version)
                WarningLabel.Text = Texts.OtherVersion(demo.Version, pr.Version);

            Bitmap picture = await LargePicture(pr.MapPicture(demo.Map));
            if (!LiveShown && List.SelectedItem == row) Picture.Source = picture;
        }

        void OnRefresh(object sender, RoutedEventArgs e) => Fill();

        async void OnOpenFile(object sender, RoutedEventArgs e)
        {
            var files = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
            {
                Title = Texts.DemoFiles,
                AllowMultiple = false,
                FileTypeFilter = new[] { new FilePickerFileType(Texts.DemoFiles) { Patterns = new[] { "*.bf2demo" } } },
            });
            if (files.Count > 0 && files[0].Path.IsFile) Add(files[0].Path.LocalPath);
        }

        void OnDrop(object sender, DragEventArgs e)
        {
            var files = e.Data.GetFiles();
            if (files == null) return;
            foreach (var file in files)
                if (file.Path.IsFile) Add(file.Path.LocalPath);
        }

        void OnListDoubleClick(object sender, TappedEventArgs e) => Watch();

        void OnListKey(object sender, KeyEventArgs e)
        {
            if (e.Key == Key.Enter) Watch();
        }

        async void OnChooseFolder(object sender, RoutedEventArgs e)
        {
            IStorageFolder start = pr != null ? await StorageProvider.TryGetFolderFromPathAsync(pr.Folder) : null;
            var folders = await StorageProvider.OpenFolderPickerAsync(new FolderPickerOpenOptions
            {
                Title = Texts.ChooseFolder,
                AllowMultiple = false,
                SuggestedStartLocation = start,
            });
            if (folders.Count == 0) return;
            Installation chosen = Installation.At(folders[0].Path.LocalPath);
            if (chosen == null) { AskMessage(Texts.WrongFolder); return; }
            pr = chosen;
            Save("folder", WinePaths.ToWindows(pr.Folder));
            thumbnails.Clear();
            Fill();
        }

        void OnExit(object sender, RoutedEventArgs e) => Close();

        // --- The custom title bar (SystemDecorations=None): drag, resize strips, window buttons. ---

        void OnWindowPropertyChanged(object sender, AvaloniaPropertyChangedEventArgs e)
        {
            if (e.Property != WindowStateProperty) return;
            bool maximized = WindowState == WindowState.Maximized;
            OuterBorder.BorderThickness = new Thickness(maximized ? 0 : 1);
            MaximizeGlyph.IsVisible = !maximized;
            RestoreGlyph.IsVisible = maximized;
        }

        void OnMinimize(object sender, RoutedEventArgs e) => WindowState = WindowState.Minimized;

        void OnToggleMaximize(object sender, RoutedEventArgs e) =>
            WindowState = WindowState == WindowState.Maximized ? WindowState.Normal : WindowState.Maximized;

        void OnCloseWindow(object sender, RoutedEventArgs e) => Close();

        void OnTitleDrag(object sender, PointerPressedEventArgs e)
        {
            if (e.GetCurrentPoint(this).Properties.IsLeftButtonPressed) BeginMoveDrag(e);
        }

        void OnTitleDoubleTap(object sender, TappedEventArgs e) => OnToggleMaximize(sender, e);

        void OnResizeDrag(object sender, PointerPressedEventArgs e)
        {
            if (WindowState != WindowState.Normal) return;
            if (!e.GetCurrentPoint(this).Properties.IsLeftButtonPressed) return;
            BeginResizeDrag(Enum.Parse<Avalonia.Controls.WindowEdge>((string)((Control)sender).Tag), e);
        }

        bool DemoOpen => game != null || Game.EngineRunning();

        async void OnUninstall(object sender, RoutedEventArgs e)
        {
            if (DemoOpen) { AskMessage(Texts.CloseDemoFirst); return; }
            string program = AppDomain.CurrentDomain.BaseDirectory;
            if (!await Ask(Texts.AskUninstall(program, data))) return;
            try
            {
                // The zip's file list, when there is one: only plain names inside the app folder.
                string list = Path.Combine(program, "files.txt");
                if (File.Exists(list))
                    foreach (string line in File.ReadAllLines(list))
                    {
                        string name = line.Trim();
                        if (name.Length == 0 || name.Contains("/") || name.Contains("\\") || name.Contains("..")) continue;
                        string target = Path.Combine(program, name);
                        if (File.Exists(target)) File.Delete(target);
                    }
                string full = Path.GetFullPath(data);
                if (full.Length > 10 && full != "/" && Directory.Exists(full)) Directory.Delete(full, true);
            }
            catch (Exception ex) when (ex is IOException || ex is UnauthorizedAccessException)
            {
                AskMessage(ex.Message);
                return;
            }
            AskMessage(Texts.Uninstalled);
            Close();
        }

        void OnWatch(object sender, RoutedEventArgs e) => Watch();

        void Watch()
        {
            if (LiveShown) { WatchLive(); return; }
            var row = List.SelectedItem as Row;
            if (row == null || !WatchButton.IsEnabled) return;
            Watch(row.Demo, false);
        }

        // live: see Game.Open.
        async void Watch(Demo demo, bool live)
        {
            Task messages;
            try
            {
                game = Game.Open(demo, pr, data, (Profile)Profiles.SelectedItem, KeysFile, ProfileControls, live, reports, out messages);
            }
            catch (GameException error)
            {
                AskMessage(error.Message);
                return;
            }
            catch (Exception error) when (error is IOException || error is UnauthorizedAccessException || error is Win32Exception)
            {
                AskMessage(error.Message);
                return;
            }
            gamePath = demo.Path;
            ShowDetails();
            Process running = game;
            int code = await Task.Run(() => { running.WaitForExit(); return running.ExitCode; });
            await Task.WhenAny(messages, Task.Delay(3000));         // its last words are still being written
            bool closedHere = reopening;
            if (reopening) code = 0;                                // closed by this app, not a crash
            reopening = false;
            string report = await Task.Run(() => reports.End(code));
            if (game == running)
            {
                game = null;
                gamePath = null;
            }
            if (IsReceived(demo.Path)) OnReceivedClosed(demo.Path, closedHere);
            ShowDetails();
            if (report == null) Status.Text = LiveStatus.Text = Texts.ReportFailed(reports.Folder);
            else if (code != 0 && await new CrashWindow(Texts.DemoCrashed, report, DiscordName).ShowDialog<bool>(this))
                reports.Show(report);
        }
    }
}
