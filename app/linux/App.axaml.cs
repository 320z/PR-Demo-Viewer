using System;
using System.IO;
using System.Text;
using System.Threading;
using Avalonia;
using Avalonia.Controls.ApplicationLifetimes;
using Avalonia.Markup.Xaml;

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
                desktop.MainWindow = new MainWindow(data, file);
            }
            base.OnFrameworkInitializationCompleted();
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
