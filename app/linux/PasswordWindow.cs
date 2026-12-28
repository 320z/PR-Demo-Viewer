using Avalonia;
using Avalonia.Controls;
using Avalonia.Layout;
using Avalonia.Media;

namespace PRDemoViewer
{
    // Asks for the password a live round's server set. What is typed stays in memory only (MainWindow.Live.cs).
    sealed class PasswordWindow : Window
    {
        readonly TextBox box;
        public string Password => box.Text ?? "";
        public PasswordWindow(string server, bool wrong)
        {
            Title = "PR Demo Viewer";
            Width = 440;
            SizeToContent = SizeToContent.Height;
            CanResize = false;
            WindowStartupLocation = WindowStartupLocation.CenterOwner;
            Background = Brush("Back");
            Foreground = Brush("Text");
            FontFamily = new FontFamily("Adwaita Sans, Inter, Cantarell, Noto Sans, sans-serif");
            FontSize = 14;
            var all = new StackPanel { Margin = new Thickness(24, 22, 24, 20) };
            all.Children.Add(new TextBlock { Text = Texts.LivePasswordAsk, FontSize = 18, FontWeight = FontWeight.SemiBold,
                                             TextWrapping = TextWrapping.Wrap });
            all.Children.Add(new TextBlock { Text = server, Foreground = Brush("Soft"), Margin = new Thickness(0, 6, 0, 0),
                                             TextTrimming = TextTrimming.CharacterEllipsis });
            if (wrong)
                all.Children.Add(new TextBlock { Text = Texts.LivePasswordWrong, Foreground = Brush("Warn"), Margin = new Thickness(0, 12, 0, 0) });
            box = new TextBox
            {
                Margin = new Thickness(0, 14, 0, 0), Padding = new Thickness(8, 6),
                Background = Brush("Back"), Foreground = Brush("Text"), CaretBrush = Brush("Text"),
                BorderBrush = Brush("Line"), SelectionBrush = Brush("Accent"),
                PasswordChar = '●', MaxLength = 256,
            };
            all.Children.Add(box);
            var ok = new Button { Content = Texts.Watch, Classes = { "quiet" }, BorderBrush = Brush("Accent"), BorderThickness = new Thickness(1), IsDefault = true };
            ok.Click += (s, e) => { if (Password.Length > 0) Close(true); };
            var cancel = new Button { Content = Texts.Cancel, Classes = { "quiet" }, Margin = new Thickness(8, 0, 0, 0), IsCancel = true };
            cancel.Click += (s, e) => Close(false);
            var buttons = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right,
                                           Margin = new Thickness(0, 20, 0, 0) };
            buttons.Children.Add(ok);
            buttons.Children.Add(cancel);
            all.Children.Add(buttons);
            Content = all;
            Opened += (s, e) => box.Focus();
        }

        static IBrush Brush(string name)
        {
            object value;
            return Application.Current != null && Application.Current.Resources.TryGetResource(name, null, out value)
                ? (IBrush)value : Brushes.Gray;
        }
    }
}
