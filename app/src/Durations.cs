using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Threading.Tasks;

namespace PRDemoViewer
{
    // How long each demo lasts. The file does not say: it has to be read to the end, about a second
    // for a whole round, so the answers are kept in a text file and each demo is read only once.
    sealed class Durations
    {
        readonly string file;
        readonly Dictionary<string, Task<int>> known = new Dictionary<string, Task<int>>(StringComparer.OrdinalIgnoreCase);
        Task last = Task.CompletedTask;     // one demo is read at a time, in the order they were asked

        public Durations(string file)
        {
            this.file = file;
            if (!File.Exists(file)) return;
            foreach (string line in File.ReadAllLines(file))
            {
                int at = line.LastIndexOf('|');
                int seconds;
                if (at > 0 && int.TryParse(line.Substring(at + 1), out seconds)) known[line.Substring(0, at)] = Task.FromResult(seconds);
            }
        }

        // The demo's length in whole minutes, at least one, or zero when it cannot be read.
        public async Task<int> Minutes(Demo demo)
        {
            string key = demo.Path + "|" + demo.Size + "|" + File.GetLastWriteTimeUtc(demo.Path).Ticks;
            Task<int> reading;
            if (!known.TryGetValue(key, out reading)) last = known[key] = reading = Read(demo.Path, key, last);
            int seconds = await reading;
            return seconds == 0 ? 0 : Math.Max(1, (int)Math.Round(seconds / 60.0));
        }

        async Task<int> Read(string path, string key, Task before)
        {
            await before;
            int seconds = await Task.Run(() => Seconds(path));
            if (seconds > 0) Keep(key + "|" + seconds);
            return seconds;
        }

        void Keep(string line)
        {
            try { File.AppendAllText(file, line + Environment.NewLine); }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException) { }   // it is read again next time
        }

        // After the header (Demo.Read), a demo is a list of frames: a tick (30 a second), a size and
        // that many bytes. Tick -1 is the initial state, and tick -2 a special packet whose second
        // number is its kind, with nothing after it.
        static int Seconds(string path)
        {
            int first = -1, end = -1;
            try
            {
                using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite, 1 << 20))
                {
                    stream.Position = 2;                                    // the zlib header
                    using (var data = new BinaryReader(new BufferedStream(new DeflateStream(stream, CompressionMode.Decompress), 1 << 16)))
                    {
                        data.ReadInt32();
                        for (int i = 0; i < 3; i++) data.ReadBytes(data.ReadInt32());
                        var skipped = new byte[1 << 16];
                        for (;;)
                        {
                            int tick = data.ReadInt32();
                            int size = data.ReadInt32();
                            if (tick == -2) continue;
                            if (size < 0) break;
                            for (int left = size; left > 0;)
                            {
                                int read = data.Read(skipped, 0, Math.Min(left, skipped.Length));
                                if (read == 0) throw new EndOfStreamException();
                                left -= read;
                            }
                            if (tick < 0) continue;
                            if (first < 0) first = tick;
                            end = tick;
                        }
                    }
                }
            }
            // The end of the file, or of what could be written before the game closed.
            catch (Exception e) when (e is IOException || e is InvalidDataException || e is UnauthorizedAccessException ||
                                      e is ArgumentException) { }
            return first < 0 ? 0 : (end - first) / 30;
        }
    }
}
