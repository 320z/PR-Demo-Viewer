using System;
using System.IO;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Layout;
using Avalonia.Markup.Xaml;
using Avalonia.Media;
using Avalonia.Threading;

namespace PRDemoViewer
{
    public partial class App : Application
    {
        static Mutex mutex;

        public static void Main(string[] args)
        {
            // Demo.cs reads cp1252 strings; .NET 8 needs the code-pages provider for that encoding.
            Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
            BuildAvaloniaApp().StartWithClassicDesktopLifetime(args);
        }

        public static AppBuilder BuildAvaloniaApp() =>
            AppBuilder.Configure<App>()
                      .UsePlatformDetect()
                      .LogToTrace();

        public override void Initialize()
        {
            AvaloniaXamlLoader.Load(this);
        }

        public override void OnFrameworkInitializationCompleted()
        {
            if (ApplicationLifetime is IClassicDesktopStyleApplicationLifetime desktop)
            {
                try
                {
                    mutex = new Mutex(true, "PRDemoViewer", out bool createdNew);
                    if (!createdNew)
                    {
                        desktop.Shutdown();
                        return;
                    }
                }
                catch (Exception)
                {
                    mutex = null; // single-instance is a nicety, never a startup blocker
                }

                string data = ResolveDataDir(desktop.Args, out string file);
                Directory.CreateDirectory(data);
                var reports = new Reports(data);
                Dispatcher.UIThread.UnhandledException += (sender, error) => { error.Handled = true; Fail(reports, error.Exception); };
                AppDomain.CurrentDomain.UnhandledException += (sender, error) => { if (error.ExceptionObject is Exception x) reports.Note(x); };
                TaskScheduler.UnobservedTaskException += (sender, error) => reports.Note(error.Exception);
                desktop.MainWindow = new MainWindow(data, file, reports);
            }
            base.OnFrameworkInitializationCompleted();
        }

        bool failing;

        // An error nothing here handles: it is written down with a report, and the program closes.
        async void Fail(Reports reports, Exception error)
        {
            if (failing) return;                    // another one while the first is on the screen
            failing = true;
            reports.Note(error);
            string report = reports.Create(Reports.Kind.Crash);
            var owner = (ApplicationLifetime as IClassicDesktopStyleApplicationLifetime)?.MainWindow;
            if (report == null)
            {
                if (owner != null) await ShowMessage(owner, error.Message);
            }
            else if (owner != null && await new CrashWindow(Texts.ProgramFailed, report, MainWindow.DiscordName).ShowDialog<bool>(owner))
                reports.Show(report);
            (ApplicationLifetime as IClassicDesktopStyleApplicationLifetime)?.Shutdown(1);
        }

        static async Task ShowMessage(Window owner, string text)
        {
            var dialog = new Window
            {
                Title = "PR Demo Viewer", Width = 440, SizeToContent = SizeToContent.Height,
                WindowStartupLocation = WindowStartupLocation.CenterOwner, CanResize = false,
                Content = new StackPanel
                {
                    Margin = new Thickness(18), Spacing = 14,
                    Children =
                    {
                        new TextBlock { Text = text, TextWrapping = TextWrapping.Wrap },
                        new Button { Content = "OK", Classes = { "primary" }, HorizontalAlignment = HorizontalAlignment.Right, IsDefault = true },
                    },
                },
            };
            ((Button)((StackPanel)dialog.Content).Children[1]).Click += (s, e) => dialog.Close();
            await dialog.ShowDialog(owner);
        }

        // --data <folder>, else $PRDV_DATA_DIR, else the XDG data dir (see ResolveDataDir).
        static string ResolveDataDir(string[] args, out string file)
        {
            file = null;
            string data = null;
            if (args != null)
                for (int i = 0; i < args.Length; i++)
                {
                    if (args[i] == "--data" && i + 1 < args.Length) data = Path.GetFullPath(args[++i]);
                    else if (file == null) file = args[i];
                }
            if (data != null) return data;
            string fromEnv = Environment.GetEnvironmentVariable("PRDV_DATA_DIR");
            if (!string.IsNullOrWhiteSpace(fromEnv)) return Path.GetFullPath(fromEnv);
            return DefaultDataDir();
        }

        // The XDG data dir's PRDemoViewer folder: $XDG_DATA_HOME or ~/.local/share.
        public static string DefaultDataDir()
        {
            string xdg = Environment.GetEnvironmentVariable("XDG_DATA_HOME");
            string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
            string root = !string.IsNullOrWhiteSpace(xdg) ? xdg : Path.Combine(home, ".local", "share");
            return Path.Combine(root, "PRDemoViewer");
        }
    }
}
