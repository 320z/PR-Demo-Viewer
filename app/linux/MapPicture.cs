using System;
using System.IO;
using Avalonia;
using Avalonia.Media.Imaging;

namespace PRDemoViewer
{
    // A map's loading picture, read from the player's installation. PR stores DXT1 textures under a
    // .png name; those are decoded by hand (as in the Windows build). Null when there is none.
    static class MapPicture
    {
        public static Bitmap Load(string path, bool small)
        {
            try
            {
                byte[] data = File.ReadAllBytes(path);
                if (data.Length > 88 && data[84] == (byte)'D' && data[87] == (byte)'1') return Dxt1(data, small);
                using (var stream = new MemoryStream(data))
                {
                    var image = new Bitmap(stream);
                    if (!small || image.PixelSize.Width <= 400) return image;
                    return Resized(image, 400);
                }
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException || e is InvalidDataException || e is FormatException)
            {
                Console.Error.WriteLine($"MapPicture: could not load '{path}': {e.GetType().Name}: {e.Message}");
                return null;
            }
        }

        // Nearest-neighbour shrink to the given width, as the WPF build's DecodePixelWidth did.
        static Bitmap Resized(Bitmap source, int width)
        {
            try
            {
                int srcW = source.PixelSize.Width, srcH = source.PixelSize.Height;
                int dstH = Math.Max(1, srcH * width / srcW);
                var target = new RenderTargetBitmap(new PixelSize(width, dstH));
                using (var ctx = target.CreateDrawingContext())
                    ctx.DrawImage(source, new Rect(0, 0, srcW, srcH), new Rect(0, 0, width, dstH));
                return target;
            }
            catch (Exception)
            {
                return source;
            }
        }

        static Bitmap Dxt1(byte[] data, bool small)
        {
            // DDS header: dwHeight at 12, dwWidth at 16 (not the other way round).
            int height = BitConverter.ToInt32(data, 12), width = BitConverter.ToInt32(data, 16);
            int blocksX = (width + 3) / 4, blocksY = (height + 3) / 4;
            if (blocksX <= 0 || blocksY <= 0 || blocksX > 4096 || blocksY > 4096)
            {
                Console.Error.WriteLine($"MapPicture: '{width}x{height}' is not a plausible DXT1 size");
                return null;
            }
            int outWidth = small ? blocksX : blocksX * 4, outHeight = small ? blocksY : blocksY * 4;
            var pixels = new byte[outWidth * outHeight * 4];

            void Put(int x, int y, byte r, byte g, byte b)
            {
                int at = (y * outWidth + x) * 4;
                pixels[at] = b;
                pixels[at + 1] = g;
                pixels[at + 2] = r;
                pixels[at + 3] = 255;
            }

            void Add(int x, int y, byte r, byte g, byte b)
            {
                int at = (y * outWidth + x) * 4;
                pixels[at] = (byte)Math.Min(255, pixels[at] + b);
                pixels[at + 1] = (byte)Math.Min(255, pixels[at + 1] + g);
                pixels[at + 2] = (byte)Math.Min(255, pixels[at + 2] + r);
            }

            int offset = 128;
            for (int by = 0; by < blocksY; by++)
                for (int bx = 0; bx < blocksX; bx++)
                {
                    if (offset + 8 > data.Length) return null;
                    ushort c0 = BitConverter.ToUInt16(data, offset), c1 = BitConverter.ToUInt16(data, offset + 2);
                    uint bits = BitConverter.ToUInt32(data, offset + 4);
                    offset += 8;
                    byte[] colors = new byte[4 * 3];
                    Expand(c0, colors, 0);
                    Expand(c1, colors, 3);
                    if (c0 > c1)
                    {
                        for (int i = 0; i < 3; i++)
                        {
                            colors[6 + i] = (byte)((2 * colors[i] + colors[3 + i]) / 3);
                            colors[9 + i] = (byte)((colors[i] + 2 * colors[3 + i]) / 3);
                        }
                    }
                    else
                    {
                        for (int i = 0; i < 3; i++)
                        {
                            colors[6 + i] = (byte)((colors[i] + colors[3 + i]) / 2);
                            colors[9 + i] = 0;
                        }
                    }
                    for (int i = 0; i < 16; i++)
                    {
                        int px = bx * 4 + (i % 4), py = by * 4 + (i / 4);
                        int c = (int)((bits >> (2 * i)) & 3) * 3;
                        if (small)
                            Add(bx, by, (byte)(pixels[(by * outWidth + bx) * 4 + 2] + colors[c] / 16),
                                         (byte)(pixels[(by * outWidth + bx) * 4 + 1] + colors[c + 1] / 16),
                                         (byte)(pixels[(by * outWidth + bx) * 4] + colors[c + 2] / 16));
                        else
                            Put(px, py, colors[c], colors[c + 1], colors[c + 2]);
                    }
                }
            return FromBgra(pixels, outWidth, outHeight);
        }

        static void Expand(ushort c, byte[] colors, int at)
        {
            int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
            colors[at] = (byte)((r << 3) | (r >> 2));
            colors[at + 1] = (byte)((g << 2) | (g >> 4));
            colors[at + 2] = (byte)((b << 3) | (b >> 2));
        }

        static Bitmap FromBgra(byte[] pixels, int width, int height)
        {
            var bitmap = new WriteableBitmap(new PixelSize(width, height), new Vector(96, 96),
                                             Avalonia.Platform.PixelFormats.Bgra8888, Avalonia.Platform.AlphaFormat.Opaque);
            using (var locked = bitmap.Lock())
            {
                for (int y = 0; y < height; y++)
                {
                    int row = Math.Min(width * 4, locked.RowBytes);
                    System.Runtime.InteropServices.Marshal.Copy(pixels, y * width * 4,
                        IntPtr.Add(locked.Address, y * locked.RowBytes), row);
                }
            }
            return bitmap;
        }
    }
}
