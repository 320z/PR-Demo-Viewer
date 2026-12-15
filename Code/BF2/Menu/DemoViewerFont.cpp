// [CHOSEN, not recovered] OpenBF2's demo viewer: the bar's font (see the header).
#include "DemoViewerFont.h"
#include "../Core/BuildConfig.h"
#if !DEDICATED

#include "DemoViewerTexts.h"
#include "../Core/SettingsRepostitory.h"
#include "../IO/File/File.h"
#include "../IO/File/FileManager.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <sstream>

namespace dice {
namespace hfe {
namespace hud {

namespace {

const char gameFontName[] = "Fonts/commRoseFontLocalBold_9.dif";
const char gameFontFile[] = "commRoseFontLocalBold_9";
const char ownFontName[] = "Fonts/DemoProgress/demoBarFont.dif";
bool ownFontMade = false;

// ---- the game's fonts ----

// A letter's place in the texture, and around the pen: in the font's units, about one HUD unit each.
struct Glyph { float left, width, right; int top; int x0, y0, x1, y1; };

struct GameFont
{
    int width, height;                                     // the texture in the font's units
    int scale;                                             // its pixels for each of them
    float lineHeight;
    std::map<int, Glyph> glyphs;
    std::string kerning;                                   // the metrics' kerning lines, as they are
    std::vector<unsigned char> alpha;                      // the pixels: width * scale to a row
};

bool readFile(const std::string& path, std::string* data)
{
    io::File file;
    if (!io::fileManager->fileExists(path)
        || !file.open(path, io::IFileSystem::FILEMODE_READ, static_cast<io::IFileSystem::FileAccess>(0), 0))
        return false;
    const int size = file.getSize();
    if (size <= 0)
        return false;
    data->assign(static_cast<std::string::size_type>(size), '\0');
    data->resize(file.read(&(*data)[0], static_cast<unsigned int>(size)));
    file.close();
    return data->size() == static_cast<std::string::size_type>(size);
}

// The alpha of a DDS texture in one of the formats the game's fonts have: DXT3, DXT5, and 16 or 32 bits a
// pixel.
bool readAlpha(const std::string& dds, int* width, int* height, std::vector<unsigned char>* alpha)
{
    const std::size_t headerSize = 128;
    const unsigned char* const bytes = reinterpret_cast<const unsigned char*>(dds.data());
    const auto u32 = [bytes](std::size_t at) {
        return static_cast<unsigned int>(bytes[at]) | bytes[at + 1] << 8 | bytes[at + 2] << 16
               | static_cast<unsigned int>(bytes[at + 3]) << 24;
    };
    if (dds.size() < headerSize || dds.compare(0, 4, "DDS ") != 0)
        return false;
    const int h = static_cast<int>(u32(12)), w = static_cast<int>(u32(16));
    const unsigned int flags = u32(80), bits = u32(88), mask = u32(104);
    const std::string format = dds.substr(84, 4);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
        return false;
    const unsigned char* const pixels = bytes + headerSize;
    const std::size_t room = dds.size() - headerSize;
    const std::size_t count = static_cast<std::size_t>(w) * h;
    alpha->assign(count, 0);
    *width = w;
    *height = h;
    if (flags & 0x4) {
        const bool interpolated = format == "DXT5";
        if ((!interpolated && format != "DXT3") || w % 4 || h % 4 || room < count)
            return false;
        for (int by = 0; by < h; by += 4)
            for (int bx = 0; bx < w; bx += 4) {
                const unsigned char* const block = pixels + (by / 4 * (w / 4) + bx / 4) * 16;
                int levels[8] = { block[0], block[1], 0, 0, 0, 0, 0, 255 };
                for (int i = 1; interpolated && i < 7; ++i) {
                    if (block[0] > block[1])
                        levels[i + 1] = ((7 - i) * block[0] + i * block[1]) / 7;
                    else if (i < 5)
                        levels[i + 1] = ((5 - i) * block[0] + i * block[1]) / 5;
                }
                for (int i = 0; i < 16; ++i) {
                    int value;
                    if (interpolated) {
                        const int bit = 3 * i;
                        const int pair = block[2 + bit / 8] | (bit / 8 < 5 ? block[3 + bit / 8] << 8 : 0);
                        value = levels[pair >> bit % 8 & 7];
                    } else {
                        value = (block[i / 2] >> 4 * (i % 2) & 15) * 17;
                    }
                    (*alpha)[(by + i / 4) * static_cast<std::size_t>(w) + bx + i % 4]
                        = static_cast<unsigned char>(value);
                }
            }
        return true;
    }
    if (!(flags & 0x1) || !mask || (bits != 16 && bits != 32) || room < count * (bits / 8))
        return false;
    int shift = 0;
    while (!(mask >> shift & 1))
        ++shift;
    const unsigned int most = mask >> shift;
    for (std::size_t i = 0; i < count; ++i) {
        const unsigned char* const p = pixels + i * (bits / 8);
        const unsigned int value = bits == 16 ? static_cast<unsigned int>(p[0] | p[1] << 8)
            : static_cast<unsigned int>(p[0] | p[1] << 8 | p[2] << 16) | static_cast<unsigned int>(p[3]) << 24;
        (*alpha)[i] = static_cast<unsigned char>(((value & mask) >> shift) * 255.0f / most + 0.5f);
    }
    return true;
}

// The metrics as DifFontMetadata reads them.
bool readGameFont(const std::string& folder, GameFont* font)
{
    std::string metrics, texture;
    if (!readFile(folder + gameFontFile + ".dif", &metrics) || !readFile(folder + gameFontFile + ".dds", &texture))
        return false;
    *font = GameFont();
    std::istringstream stream(metrics);
    std::string word;
    while (stream >> word) {
        if (word == "header") {
            int version = 0;
            std::string name;
            stream >> version >> std::ws;
            std::getline(stream, name);
            stream >> font->width;
            font->height = font->width;
            if (version > 1)
                stream >> font->height;
            stream >> font->lineHeight;
        } else if (word == "kerning") {
            int count = 0;
            stream >> count;
            std::ostringstream lines;
            lines << "kerning\r\n" << count << "\r\n";
            for (std::string first, second, amount; count > 0 && stream >> first >> second >> amount; --count)
                lines << first << '\t' << second << '\t' << amount << "\r\n";
            font->kerning = lines.str();
        } else if (word == "glyphs") {
            int count = 0;
            stream >> count;
            for (; count > 0 && stream; --count) {
                int code = 0;
                Glyph glyph = {};
                stream >> code >> glyph.left >> glyph.width >> glyph.right >> glyph.top >> glyph.x0 >> glyph.y0
                       >> glyph.x1 >> glyph.y1;
                if (stream)
                    font->glyphs.insert(std::make_pair(code, glyph));
            }
        }
    }
    int pixelsWide = 0, pixelsHigh = 0;
    if (font->width <= 0 || font->height <= 0 || font->glyphs.empty()
        || !readAlpha(texture, &pixelsWide, &pixelsHigh, &font->alpha))
        return false;
    font->scale = pixelsWide / font->width;                // the game's newer ones have 2 pixels a unit
    if (font->scale < 1 || font->scale * font->width != pixelsWide || font->scale * font->height != pixelsHigh)
        return false;
    for (std::map<int, Glyph>::const_iterator i = font->glyphs.begin(); i != font->glyphs.end(); ++i) {
        const Glyph& glyph = i->second;
        if (glyph.x0 < 0 || glyph.y0 < 0 || glyph.x1 < glyph.x0 || glyph.y1 < glyph.y0 || glyph.x1 > font->width
            || glyph.y1 > font->height)
            return false;
    }
    return true;
}

// ---- a letter's picture ----

struct Picture
{
    Picture(int w, int h) : width(w), height(h), alpha(static_cast<std::size_t>(w) * h, 0) {}
    unsigned char& at(int x, int y) { return alpha[static_cast<std::size_t>(y) * width + x]; }
    unsigned char at(int x, int y) const { return alpha[static_cast<std::size_t>(y) * width + x]; }

    int width, height;
    std::vector<unsigned char> alpha;
};

const int inkLevel = 90;                                   // from this alpha on, a pixel is the letter's

bool rowHasInk(const Picture& picture, int y)
{
    for (int x = 0; x < picture.width; ++x)
        if (picture.at(x, y) >= inkLevel)
            return true;
    return false;
}

// The first and the one past the last row with ink, from row `from` on; equal without any.
void inkRows(const Picture& picture, int from, int* first, int* end)
{
    *first = *end = picture.height;
    for (int y = from; y < picture.height; ++y)
        if (rowHasInk(picture, y)) {
            if (*first == picture.height)
                *first = y;
            *end = y + 1;
        }
}

void inkColumns(const Picture& picture, int* first, int* end)
{
    *first = *end = 0;
    for (int x = picture.width - 1; x >= 0; --x)
        for (int y = 0; y < picture.height; ++y)
            if (picture.at(x, y) >= inkLevel) {
                if (!*end)
                    *end = x + 1;
                *first = x;
            }
}

// A line through the points, round and antialiased; everything in pixels.
void stroke(Picture* picture, const std::vector<std::pair<float, float> >& points, float radius)
{
    for (int y = 0; y < picture->height; ++y)
        for (int x = 0; x < picture->width; ++x) {
            float nearest = 1e6f;
            for (std::size_t i = 0; i + 1 < points.size(); ++i) {
                const float ax = points[i].first, ay = points[i].second;
                const float dx = points[i + 1].first - ax, dy = points[i + 1].second - ay;
                const float px = x + 0.5f - ax, py = y + 0.5f - ay;
                const float length = dx * dx + dy * dy;
                const float along = length > 0.0f ? std::min(1.0f, std::max(0.0f, (px * dx + py * dy) / length)) : 0.0f;
                nearest = std::min(nearest, std::hypot(px - along * dx, py - along * dy));
            }
            const float covered = std::min(1.0f, std::max(0.0f, radius + 0.5f - nearest));
            picture->at(x, y) = std::max(picture->at(x, y), static_cast<unsigned char>(covered * 255.0f + 0.5f));
        }
}

enum Mark { Mark_Acute, Mark_Grave, Mark_Circumflex, Mark_Tilde, Mark_Diaeresis, Mark_Cedilla };

void drawMark(Picture* picture, Mark mark, bool overDot, int scale)
{
    int top, bottom, left, right;
    inkRows(*picture, 0, &top, &bottom);
    if (overDot) {
        // An i gives up its dot for the mark.
        int underDot = top;
        while (underDot < bottom && rowHasInk(*picture, underDot))
            ++underDot;
        inkRows(*picture, underDot, &top, &bottom);
        for (int row = 0; row < top - 1; ++row)
            for (int x = 0; x < picture->width; ++x)
                picture->at(x, row) = 0;
    }
    inkColumns(*picture, &left, &right);
    const float s = static_cast<float>(scale);
    const float x = (left + right) * 0.5f;
    const float y = mark == Mark_Cedilla ? static_cast<float>(bottom) : top - 0.6f * s;
    const auto line = [&](const std::vector<std::pair<float, float> >& units, float radius) {
        std::vector<std::pair<float, float> > points;
        for (std::size_t i = 0; i < units.size(); ++i)
            points.push_back(std::make_pair(x + units[i].first * s, y + units[i].second * s));
        stroke(picture, points, radius * s);
    };
    switch (mark) {
    case Mark_Acute:
        line({ { -0.2f, -0.3f }, { 0.75f, -1.6f } }, 0.475f);
        break;
    case Mark_Grave:
        line({ { 0.2f, -0.3f }, { -0.75f, -1.6f } }, 0.475f);
        break;
    case Mark_Circumflex:
        line({ { -1.15f, -0.3f }, { 0.0f, -1.6f }, { 1.15f, -0.3f } }, 0.35f);
        break;
    case Mark_Tilde:
        line({ { -1.4f, -0.55f }, { -0.85f, -1.25f }, { -0.25f, -1.15f }, { 0.3f, -0.65f }, { 0.9f, -0.6f },
               { 1.45f, -1.3f } }, 0.325f);
        break;
    case Mark_Diaeresis:
        line({ { -0.95f, -0.8f }, { -0.9f, -0.8f } }, 0.45f);
        line({ { 0.9f, -0.8f }, { 0.95f, -0.8f } }, 0.45f);
        break;
    case Mark_Cedilla:
        line({ { 0.0f, 0.1f }, { 0.05f, 0.7f }, { 0.7f, 1.15f }, { 0.45f, 1.9f }, { -0.6f, 1.95f } }, 0.3f);
        break;
    }
}

struct Accented { int code, letter; Mark mark; };
const Accented accented[] = {
    { 0xE1, 'a', Mark_Acute }, { 0xE0, 'a', Mark_Grave }, { 0xE2, 'a', Mark_Circumflex }, { 0xE3, 'a', Mark_Tilde },
    { 0xE9, 'e', Mark_Acute }, { 0xEA, 'e', Mark_Circumflex }, { 0xED, 'i', Mark_Acute },
    { 0xF3, 'o', Mark_Acute }, { 0xF4, 'o', Mark_Circumflex }, { 0xF5, 'o', Mark_Tilde },
    { 0xFA, 'u', Mark_Acute }, { 0xFC, 'u', Mark_Diaeresis }, { 0xE7, 'c', Mark_Cedilla }, { 0xF1, 'n', Mark_Tilde },
    { 0xC1, 'A', Mark_Acute }, { 0xC0, 'A', Mark_Grave }, { 0xC2, 'A', Mark_Circumflex }, { 0xC3, 'A', Mark_Tilde },
    { 0xC9, 'E', Mark_Acute }, { 0xCA, 'E', Mark_Circumflex }, { 0xCD, 'I', Mark_Acute },
    { 0xD3, 'O', Mark_Acute }, { 0xD4, 'O', Mark_Circumflex }, { 0xD5, 'O', Mark_Tilde },
    { 0xDA, 'U', Mark_Acute }, { 0xDC, 'U', Mark_Diaeresis }, { 0xC7, 'C', Mark_Cedilla }, { 0xD1, 'N', Mark_Tilde },
    { 0x451, 0x435, Mark_Diaeresis }, { 0x401, 0x415, Mark_Diaeresis }   // Russian, from its own e
};
const int cyrillicFirst = 0x410;
const int cyrillicLast = 0x44F;

// ---- the viewer's font ----

// The game's font with room for more letters under its own.
class FontMaker
{
public:
    explicit FontMaker(const GameFont& game)
        : m_font(game), m_cell(std::max(15, static_cast<int>(std::ceil(game.lineHeight)))), m_x(0), m_y(game.height)
    {
    }

    bool has(int code) const { return m_font.glyphs.count(code) != 0; }

    // The letter with a mark of its own, a unit wider either side than the plain one for it.
    void addAccented(const Accented& wanted)
    {
        const std::map<int, Glyph>::const_iterator plain = m_font.glyphs.find(wanted.letter);
        if (has(wanted.code) || plain == m_font.glyphs.end())
            return;
        const Glyph& from = plain->second;
        const int scale = m_font.scale;
        Picture picture((from.x1 - from.x0 + 2) * scale, m_cell * scale);
        for (int y = 0; y < (from.y1 - from.y0) * scale && y + from.top * scale < picture.height; ++y)
            for (int x = 0; x < (from.x1 - from.x0) * scale; ++x)
                picture.at(x + scale, y + from.top * scale) = pixel(m_font, from.x0 * scale + x, from.y0 * scale + y);
        drawMark(&picture, wanted.mark, wanted.letter == 'i', scale);
        const Glyph glyph = { from.left - 1.0f, from.width + 2.0f, from.right - 1.0f, 0, 0, 0, 0, 0 };
        add(wanted.code, picture, glyph);
    }

    // Another font's letter at this one's size, with its edges as sharp, and as close to the next as this
    // font's letters are.
    void addFrom(const GameFont& other, int code)
    {
        const std::map<int, Glyph>::const_iterator found = other.glyphs.find(code);
        if (has(code) || found == other.glyphs.end())
            return;
        const Glyph& from = found->second;
        const int wide = (from.x1 - from.x0) * other.scale, high = (from.y1 - from.y0) * other.scale;
        Picture letter(wide, high);
        for (int y = 0; y < high; ++y)
            for (int x = 0; x < wide; ++x)
                letter.at(x, y) = pixel(other, from.x0 * other.scale + x, from.y0 * other.scale + y);
        int left, right;
        inkColumns(letter, &left, &right);
        if (right <= left)
            return;
        left = left / other.scale;                         // whole units from here on
        right = (right + other.scale - 1) / other.scale;

        const float step = static_cast<float>(other.scale) / m_font.scale;
        const float sharper = step < 1.0f ? 2.2f : 1.0f;
        const auto value = [&](int x, int y) {
            return x < 0 || y < 0 || x >= wide || y >= high ? 0.0f : static_cast<float>(letter.at(x, y));
        };
        Picture picture((right - left + 2) * m_font.scale, m_cell * m_font.scale);
        for (int y = 0; y < picture.height; ++y)
            for (int x = 0; x < picture.width; ++x) {
                const float u = (x + 0.5f) * step - 0.5f + (left - 1) * other.scale;
                const float v = (y + 0.5f) * step - 0.5f - from.top * other.scale;
                const int i = static_cast<int>(std::floor(u)), j = static_cast<int>(std::floor(v));
                const float a = u - i, b = v - j;
                const float mixed = (value(i, j) * (1.0f - a) + value(i + 1, j) * a) * (1.0f - b)
                                  + (value(i, j + 1) * (1.0f - a) + value(i + 1, j + 1) * a) * b;
                const float level = (mixed - 127.5f) * sharper + 127.5f;
                picture.at(x, y) = static_cast<unsigned char>(std::min(255.0f, std::max(0.0f, level)));
            }
        const Glyph glyph = { -0.5f, right - left + 2.0f, -0.5f, 0, 0, 0, 0, 0 };
        add(code, picture, glyph);
    }

    void finish(DemoViewerFont* out)
    {
        int height = m_font.height;
        while (height < m_y + m_cell)
            height *= 2;
        growTo(height);
        std::ostringstream metrics;
        metrics << "header\r\n2\r\ndemoBarFont\r\n" << m_font.width << "\r\n" << height << "\r\n" << m_font.lineHeight
                << "\r\nglyphs\r\n" << m_font.glyphs.size() << "\r\n";
        for (std::map<int, Glyph>::const_iterator i = m_font.glyphs.begin(); i != m_font.glyphs.end(); ++i) {
            const Glyph& g = i->second;
            metrics << i->first << '\t' << g.left << '\t' << g.width << '\t' << g.right << '\t' << g.top << '\t' << g.x0
                    << '\t' << g.y0 << '\t' << g.x1 << '\t' << g.y1 << "\r\n";
        }
        metrics << m_font.kerning;
        out->metrics = metrics.str();
        out->width = m_font.width * m_font.scale;
        out->height = height * m_font.scale;
        out->alpha.swap(m_font.alpha);
    }

private:
    static unsigned char pixel(const GameFont& font, int x, int y)
    {
        return font.alpha[static_cast<std::size_t>(y) * (font.width * font.scale) + x];
    }

    void growTo(int units)
    {
        const std::size_t size = static_cast<std::size_t>(m_font.width * m_font.scale) * (units * m_font.scale);
        if (m_font.alpha.size() < size)
            m_font.alpha.resize(size, 0);
    }

    // The next free place, a unit away from its neighbours.
    void add(int code, const Picture& picture, Glyph glyph)
    {
        const int wide = picture.width / m_font.scale;
        if (m_x + wide > m_font.width) {
            m_x = 0;
            m_y += m_cell + 1;
        }
        glyph.x0 = m_x;
        glyph.y0 = m_y;
        glyph.x1 = m_x + wide;
        glyph.y1 = m_y + m_cell;
        growTo(m_y + m_cell);
        for (int y = 0; y < picture.height; ++y)
            for (int x = 0; x < picture.width; ++x)
                m_font.alpha[static_cast<std::size_t>(m_y * m_font.scale + y) * (m_font.width * m_font.scale)
                             + m_x * m_font.scale + x] = picture.at(x, y);
        m_font.glyphs[code] = glyph;
        m_x += wide + 1;
    }

    GameFont m_font;
    int m_cell;                                            // a new letter's height, in units
    int m_x, m_y;
};

} // anonymous namespace

const char* demoViewerFontName() { return ownFontMade ? ownFontName : gameFontName; }

bool makeDemoViewerFont(DemoViewerFont* font)
{
    ownFontMade = false;
    if (demoLanguage() == DemoLanguage_English)
        return false;                                      // the game's has every letter
    GameFont game, russian;
    if (!readGameFont("Fonts/", &game)
        && !readGameFont("Fonts/" + settings->stringGet("GSLanguage", "") + "/", &game)) {
        useEnglishDemoTexts();
        return false;
    }
    FontMaker maker(game);
    if (demoLanguage() == DemoLanguage_Russian && !maker.has(cyrillicFirst)) {
        if (!readGameFont("Fonts/russian/", &russian)) {
            useEnglishDemoTexts();
            return false;
        }
        for (int code = cyrillicFirst; code <= cyrillicLast; ++code)
            maker.addFrom(russian, code);
    }
    for (std::size_t i = 0; i < sizeof(accented) / sizeof(accented[0]); ++i)
        maker.addAccented(accented[i]);
    maker.finish(font);
    ownFontMade = true;
    return true;
}

} // namespace hud
} // namespace hfe
} // namespace dice

#endif // !DEDICATED
