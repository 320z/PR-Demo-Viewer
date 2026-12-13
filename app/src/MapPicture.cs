using System;
using System.IO;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace PRDemoViewer
{
    // A map's loading picture, read from the player's installation. PR stores DXT1 textures under a
    // .png name, with a few real PNGs among them.
    static class MapPicture
    {
        // small: one pixel per 4x4 block, enough for the list. Null when there is no readable picture.
        public static BitmapSource Load(string path, bool small)
        {
            try
            {
                byte[] data = File.ReadAllBytes(path);
                if (data.Length > 128 && data[0] == 'D' && data[1] == 'D' && data[2] == 'S')
                    return data[84] == 'D' && data[87] == '1' ? Dxt1(data, small) : null;
                var image = new BitmapImage();
                image.BeginInit();
                image.CacheOption = BitmapCacheOption.OnLoad;
                image.StreamSource = new MemoryStream(data);
                if (small) image.DecodePixelWidth = 400;
                image.EndInit();
                image.Freeze();
                return image;
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException || e is NotSupportedException ||
                                      e is ArgumentException || e is IndexOutOfRangeException || e is FormatException)
            {
                return null;
            }
        }

        static BitmapSource Dxt1(byte[] data, bool small)
        {
            int height = BitConverter.ToInt32(data, 12), width = BitConverter.ToInt32(data, 16);
            int blocksX = (width + 3) / 4, blocksY = (height + 3) / 4;
            int outWidth = small ? blocksX : blocksX * 4, outHeight = small ? blocksY : blocksY * 4;
            var pixels = new byte[outWidth * outHeight * 4];
            var r = new int[4];
            var g = new int[4];
            var b = new int[4];
            for (int by = 0, at = 128; by < blocksY; by++)
                for (int bx = 0; bx < blocksX; bx++, at += 8)
                {
                    int c0 = data[at] | data[at + 1] << 8, c1 = data[at + 2] | data[at + 3] << 8;
                    r[0] = (c0 >> 11) * 255 / 31; g[0] = (c0 >> 5 & 63) * 255 / 63; b[0] = (c0 & 31) * 255 / 31;
                    r[1] = (c1 >> 11) * 255 / 31; g[1] = (c1 >> 5 & 63) * 255 / 63; b[1] = (c1 & 31) * 255 / 31;
                    bool four = c0 > c1;
                    r[2] = four ? (2 * r[0] + r[1]) / 3 : (r[0] + r[1]) / 2; r[3] = four ? (r[0] + 2 * r[1]) / 3 : 0;
                    g[2] = four ? (2 * g[0] + g[1]) / 3 : (g[0] + g[1]) / 2; g[3] = four ? (g[0] + 2 * g[1]) / 3 : 0;
                    b[2] = four ? (2 * b[0] + b[1]) / 3 : (b[0] + b[1]) / 2; b[3] = four ? (b[0] + 2 * b[1]) / 3 : 0;
                    uint codes = BitConverter.ToUInt32(data, at + 4);
                    int sumR = 0, sumG = 0, sumB = 0;
                    for (int i = 0; i < 16; i++, codes >>= 2)
                    {
                        int c = (int)(codes & 3);
                        if (small) { sumR += r[c]; sumG += g[c]; sumB += b[c]; }
                        else Put(pixels, ((by * 4 + i / 4) * outWidth + bx * 4 + i % 4) * 4, r[c], g[c], b[c]);
                    }
                    if (small) Put(pixels, (by * outWidth + bx) * 4, sumR / 16, sumG / 16, sumB / 16);
                }
            BitmapSource result = BitmapSource.Create(outWidth, outHeight, 96, 96, PixelFormats.Bgr32, null, pixels, outWidth * 4);
            result.Freeze();
            return result;
        }

        static void Put(byte[] pixels, int at, int r, int g, int b)
        {
            pixels[at] = (byte)b;
            pixels[at + 1] = (byte)g;
            pixels[at + 2] = (byte)r;
        }
    }
}
