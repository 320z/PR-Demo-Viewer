using System;
using System.IO;
using System.Threading;
using System.Windows;

namespace PRDemoViewer
{
    public partial class App : Application
    {
        // Held while the program is open: the installer and Windows' uninstaller ask for it to be closed.
        public static Mutex Running { get; private set; }

        // Arguments: a .bf2demo to select, and --data <folder> to keep the data somewhere else.
        protected override void OnStartup(StartupEventArgs e)
        {
            base.OnStartup(e);
            if (Uninstaller.Run(e.Args)) { Shutdown(); return; }
            Running = new Mutex(false, "PRDemoViewer");
            string data = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "PRDemoViewer");
            string file = null;
            for (int i = 0; i < e.Args.Length; i++)
                if (e.Args[i] == "--data" && i + 1 < e.Args.Length) data = Path.GetFullPath(e.Args[++i]);
                else file = e.Args[i];
            Directory.CreateDirectory(data);
            MainWindow = new MainWindow(data, file);
            MainWindow.Show();
        }
    }
}
