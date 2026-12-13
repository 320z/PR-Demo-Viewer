using System;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;

namespace PRDemoViewer
{
    // One .bf2demo file, known from its header only: a zlib stream that starts with a 32-bit version
    // and three length-prefixed strings (server name, date, map).
    sealed class Demo
    {
        public string Path { get; private set; }
        public string Server { get; private set; }
        public string Map { get; private set; }
        public DateTime Recorded { get; private set; }
        public long Size { get; private set; }
        public string FileName => System.IO.Path.GetFileName(Path);

        // "1.9.0.1" out of "[PR v1.9.0.1] ...", or null.
        public string Version
        {
            get
            {
                Match m = Regex.Match(Server, @"\[PR v([0-9.]+)\]");
                return m.Success ? m.Groups[1].Value : null;
            }
        }

        // The server's name without PR's version tag.
        public string ServerShort => Regex.Replace(Server, @"^\s*\[PR v[0-9.]+\]\s*", "").Trim();

        // Null when the file cannot be read as a demo.
        public static Demo Read(string path)
        {
            try
            {
                using (var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
                {
                    if ((file.ReadByte() & 0x0f) != 8 || file.ReadByte() < 0) return null;   // zlib header
                    using (var data = new BinaryReader(new DeflateStream(file, CompressionMode.Decompress)))
                    {
                        data.ReadInt32();
                        var demo = new Demo { Path = path, Size = file.Length };
                        demo.Server = Text(data);
                        string date = Text(data);
                        demo.Map = Text(data);
                        DateTime recorded;
                        demo.Recorded = DateTime.TryParseExact(date, "yyyy-MM-dd HH:mm:ss",
                            CultureInfo.InvariantCulture, DateTimeStyles.None, out recorded)
                            ? recorded : File.GetLastWriteTime(path);
                        return Regex.IsMatch(demo.Map, "^[A-Za-z0-9_.-]+$") ? demo : null;
                    }
                }
            }
            catch (Exception e) when (e is IOException || e is InvalidDataException || e is UnauthorizedAccessException)
            {
                return null;
            }
        }

        static string Text(BinaryReader data)
        {
            int length = data.ReadInt32();
            if (length < 0 || length > 4096) throw new InvalidDataException();
            byte[] bytes = data.ReadBytes(length);
            if (bytes.Length != length) throw new EndOfStreamException();
            return Encoding.GetEncoding(1252).GetString(bytes);
        }
    }
}
