using System.Runtime.InteropServices;

namespace PRDemoViewer
{
    // The main screen's size in real pixels (app.manifest makes this program aware of the scale).
    static class Screen
    {
        public static int Width => GetSystemMetrics(0);
        public static int Height => GetSystemMetrics(1);

        [DllImport("user32.dll")]
        static extern int GetSystemMetrics(int index);
    }
}
