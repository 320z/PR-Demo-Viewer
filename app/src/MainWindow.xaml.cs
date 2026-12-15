using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Media;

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

        ImageSource picture;
        public ImageSource Picture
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
        readonly Dictionary<string, string> settings = new Dictionary<string, string>();
        readonly ObservableCollection<Row> rows = new ObservableCollection<Row>();
        readonly Durations durations;
        readonly Dictionary<string, ImageSource> thumbnails = new Dictionary<string, ImageSource>(StringComparer.OrdinalIgnoreCase);
        Installation pr;
        Process game;
        bool filling;    // the profiles are being filled: a selection is not the player's
        Update update;
        bool downloading;

        public MainWindow(string data, string file)
        {
            this.data = data;
            durations = new Durations(Path.Combine(data, "durations.txt"));
            InitializeComponent();
            List.ItemsSource = rows;
            UpdatePage.NavigateUri = new Uri(Update.Page);

            LoadSettings();
            Texts.Use(Setting("language"));
            foreach (UiLanguage language in UiLanguage.All)
            {
                var item = new MenuItem { Header = language.Name, Tag = language };
                item.Click += OnLanguage;
                LanguageItem.Items.Add(item);
            }

            pr = Installation.At(Setting("folder")) ?? Installation.Find();
            Fill();
            ShowTexts();
            if (file != null) Add(file);
            FindUpdate();
        }

        // Every text that does not depend on a demo, in the current language.
        void ShowTexts()
        {
            OpenText.Text = Texts.OpenFile;
            RefreshButton.ToolTip = Texts.Refresh;
            AutomationProperties.SetName(RefreshButton, Texts.Refresh);
            SettingsItem.Header = Texts.Settings;
            LanguageItem.Header = Texts.Language;
            foreach (MenuItem item in LanguageItem.Items) item.IsChecked = item.Tag == Texts.Current;
            KeysItem.Header = Texts.KeysItem;
            FolderItem.Header = Texts.ChangeFolder;
            UpdatesItem.Header = Texts.LookForUpdates;
            UpdatesItem.IsChecked = LooksForUpdates;
            LogsItem.Header = Texts.OpenLogs;
            UninstallItem.Header = Texts.Uninstall;
            ExitItem.Header = Texts.Exit;
            ProfileLabel.Text = Texts.ProfileLabel;
            ProfileNote.Text = Texts.ProfileNote;
            ShowAuthor();
            DiscordButton.ToolTip = "Discord: " + DiscordName;
            ShowUpdate();
            ShowStatus();
            ShowDetails();
        }

        void OnLanguage(object sender, RoutedEventArgs e)
        {
            string code = ((UiLanguage)((MenuItem)sender).Tag).Code;
            Save("language", code);
            Texts.Use(code);
            ShowTexts();
        }

        void OnSite(object sender, System.Windows.Navigation.RequestNavigateEventArgs e) => Process.Start(e.Uri.AbsoluteUri);

        void ShowAuthor() => CreatedBy.Text = Texts.CreatedBy + "  v" + Update.Current.ToString(3);

        void OnMark(object sender, RoutedEventArgs e) => Process.Start((string)((Button)sender).CommandParameter);

        // Discord has no page for an account's name: a click copies it and says so for a while in the
        // author's place.
        const string DiscordName = "samwka";
        int discordClicks;

        async void OnDiscord(object sender, RoutedEventArgs e)
        {
            // Another program may hold the clipboard: the name is in the text either way.
            try { Clipboard.SetDataObject(DiscordName, true); CreatedBy.Text = Texts.DiscordCopied(DiscordName); }
            catch (System.Runtime.InteropServices.ExternalException) { CreatedBy.Text = "Discord: " + DiscordName; }
            int click = ++discordClicks;
            await Task.Delay(4000);
            if (click == discordClicks) ShowAuthor();
        }

        bool LooksForUpdates => Setting("updates") != "off";

        async void FindUpdate()
        {
            if (Directory.Exists(Update.Folder(data)))
                try { Directory.Delete(Update.Folder(data), true); }
                catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }     // it is still closing
            if (!LooksForUpdates) return;
            update = await Task.Run(Update.Find);
            ShowUpdate();
        }

        void ShowUpdate()
        {
            UpdateBar.Visibility = update == null ? Visibility.Collapsed : Visibility.Visible;
            if (update == null) return;
            UpdateText.Text = downloading ? Texts.Downloading(update.Version) : Texts.UpdateFound(update.Version);
            UpdatePageText.Text = Texts.WhatChanged;
            UpdateButton.Content = CanInstall ? Texts.Update : Texts.Download;
            NotNowButton.Content = Texts.NotNow;
            UpdateButton.IsEnabled = NotNowButton.IsEnabled = !downloading;
        }

        // The zip's player extracts the new one; the installer updates what it installed.
        bool CanInstall => update.HasInstaller && File.Exists(WindowsUninstaller);

        async void OnUpdate(object sender, RoutedEventArgs e)
        {
            if (!CanInstall) { Process.Start(Update.Page); return; }
            if (DemoOpen) { MessageBox.Show(this, Texts.CloseDemoFirst, Title); return; }
            downloading = true;
            ShowUpdate();
            try
            {
                string installer = await update.Download(data);
                if (DemoOpen) MessageBox.Show(this, Texts.CloseDemoFirst, Title);      // opened in the meantime
                else
                {
                    App.Running.Dispose();
                    Process.Start(installer, "/SILENT");        // it opens the new version when it is done
                    Close();
                    return;
                }
            }
            catch (Exception)
            {
                if (MessageBox.Show(this, Texts.UpdateFailed, Title, MessageBoxButton.YesNo) == MessageBoxResult.Yes)
                    Process.Start(Update.Page);
            }
            downloading = false;
            ShowUpdate();
        }

        void OnNotNow(object sender, RoutedEventArgs e)
        {
            update = null;
            ShowUpdate();
        }

        void OnUpdates(object sender, RoutedEventArgs e)
        {
            Save("updates", LooksForUpdates ? "off" : "on");
            UpdatesItem.IsChecked = LooksForUpdates;
            if (!downloading) FindUpdate();
        }

        void OnLogs(object sender, RoutedEventArgs e) => Process.Start("explorer.exe", "\"" + data + "\"");

        // The viewer's keys, and whether the game takes the PR profile's own controls (mouse, Q, Tab...).
        string KeysFile => Path.Combine(data, "keys.txt");
        bool ProfileControls => Setting("profilecontrols") == "on";

        void OnKeys(object sender, RoutedEventArgs e) =>
            new KeysWindow(KeysFile, (Profile)Profiles.SelectedItem, ProfileControls, on => Save("profilecontrols", on ? "on" : "off")) { Owner = this }.ShowDialog();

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

        // The PR profiles. The last one used in PR is selected until the player picks another here.
        void FillProfiles()
        {
            filling = true;
            Profiles.Items.Clear();
            foreach (Profile profile in Profile.All()) Profiles.Items.Add(profile);
            Profiles.SelectedItem = Profiles.Items.Cast<Profile>().FirstOrDefault(p => p.Key == Setting("profile"))
                                    ?? Profiles.Items.Cast<Profile>().FirstOrDefault();
            filling = false;
            ProfilePanel.Visibility = Profiles.HasItems ? Visibility.Visible : Visibility.Collapsed;
        }

        void OnProfile(object sender, SelectionChangedEventArgs e)
        {
            if (filling) return;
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
            string[] parts = text.Split(new[] { "{0}" }, StringSplitOptions.None);
            Status.Text = parts[0];
            if (parts.Length == 1) return;
            string separator = "";
            foreach (string folder in Installation.DemoFolders())
            {
                Status.Inlines.Add(separator);
                separator = ", ";
                if (!Directory.Exists(folder)) { Status.Inlines.Add(folder); continue; }
                var link = new Hyperlink(new Run(folder));
                link.Click += (sender, e) => Process.Start("explorer.exe", "\"" + folder + "\"");
                Status.Inlines.Add(link);
            }
            Status.Inlines.Add(parts[1]);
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

        async void LoadThumbnail(Row row)
        {
            ImageSource picture;
            if (!thumbnails.TryGetValue(row.Demo.Map, out picture))
            {
                string path = pr.MapPicture(row.Demo.Map);
                picture = thumbnails[row.Demo.Map] = await Task.Run(() => MapPicture.Load(path, true));
            }
            row.Picture = picture;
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

        async void ShowDetails()
        {
            var row = List.SelectedItem as Row;
            Details.Visibility = row == null ? Visibility.Collapsed : Visibility.Visible;
            WarningLabel.Text = "";
            WatchButton.Content = game == null ? Texts.Watch : Texts.Running;
            WatchButton.IsEnabled = row != null && pr != null && game == null && pr.HasMap(row.Demo.Map);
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

            string path = pr.MapPicture(demo.Map);
            ImageSource picture = await Task.Run(() => MapPicture.Load(path, false));
            if (List.SelectedItem == row) Picture.Source = picture;
        }

        void OnRefresh(object sender, RoutedEventArgs e) => Fill();

        void OnOpenFile(object sender, RoutedEventArgs e)
        {
            var dialog = new Microsoft.Win32.OpenFileDialog { Filter = Texts.DemoFiles + " (*.bf2demo)|*.bf2demo" };
            if (dialog.ShowDialog(this) == true) Add(dialog.FileName);
        }

        void OnDrop(object sender, DragEventArgs e)
        {
            var files = e.Data.GetData(DataFormats.FileDrop) as string[];
            if (files == null) return;
            foreach (string file in files) Add(file);
        }

        void OnChooseFolder(object sender, RoutedEventArgs e)
        {
            using (var dialog = new System.Windows.Forms.FolderBrowserDialog
                   { Description = Texts.ChooseFolder, ShowNewFolderButton = false })
            {
                if (pr != null) dialog.SelectedPath = pr.Folder;
                if (dialog.ShowDialog() != System.Windows.Forms.DialogResult.OK) return;
                Installation chosen = Installation.At(dialog.SelectedPath);
                if (chosen == null) { MessageBox.Show(this, Texts.WrongFolder, Title); return; }
                pr = chosen;
                Save("folder", pr.Folder);
                thumbnails.Clear();
                Fill();
            }
        }

        void OnExit(object sender, RoutedEventArgs e) => Close();

        bool DemoOpen => game != null || Process.GetProcessesByName("BF2").Any();

        // Put there by the installer; a folder extracted from the zip has none.
        static string WindowsUninstaller => Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "unins000.exe");

        void OnUninstall(object sender, RoutedEventArgs e)
        {
            if (DemoOpen) { MessageBox.Show(this, Texts.CloseDemoFirst, Title); return; }
            string program = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
            if (File.Exists(WindowsUninstaller))     // it asks, and removes the data folder too
            {
                App.Running.Dispose();
                Process.Start(WindowsUninstaller);
                Close();
                return;
            }
            if (MessageBox.Show(this, Texts.AskUninstall(program, data), Title, MessageBoxButton.YesNo, MessageBoxImage.None,
                                MessageBoxResult.No) != MessageBoxResult.Yes) return;
            Uninstaller.Start(program, data);
            Close();
        }

        void OnListDoubleClick(object sender, MouseButtonEventArgs e)
        {
            if (ItemsControl.ContainerFromElement(List, (DependencyObject)e.OriginalSource) is ListBoxItem) Watch();
        }

        void OnListKey(object sender, KeyEventArgs e)
        {
            if (e.Key == Key.Enter) Watch();
        }

        void OnWatch(object sender, RoutedEventArgs e) => Watch();

        async void Watch()
        {
            var row = List.SelectedItem as Row;
            if (row == null || !WatchButton.IsEnabled) return;
            try
            {
                game = Game.Open(row.Demo, pr, data, (Profile)Profiles.SelectedItem, KeysFile, ProfileControls);
            }
            catch (GameException error)
            {
                if (error.Download == null) MessageBox.Show(this, error.Message, Title);
                else if (MessageBox.Show(this, error.Message, Title, MessageBoxButton.YesNo) == MessageBoxResult.Yes)
                    Process.Start(error.Download);
                return;
            }
            catch (Exception error) when (error is IOException || error is UnauthorizedAccessException || error is Win32Exception)
            {
                MessageBox.Show(this, error.Message, Title);
                return;
            }
            ShowDetails();
            Process running = game;
            int code = await Task.Run(() => { running.WaitForExit(); return running.ExitCode; });
            game = null;
            ShowDetails();
            if (code != 0) Status.Text = Texts.Crashed(data);
        }
    }
}
