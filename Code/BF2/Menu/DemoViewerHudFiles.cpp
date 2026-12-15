// [CHOSEN, not recovered] OpenBF2's demo viewer: the progress bar's HUD files (see the header).
//
// The bar is a strip along the bottom of the 800x600 HUD, shown while the demo controls (Q) are
// open: -10 s, pause/play and +10 s with the time after them, the playback speeds 0.25x to 8x, each
// team's tickets, a row of camera controls (the cinematic camera's smoothing 0 to 3, the free
// camera's roll mode, the cinematic view, the camera lock, the flight between players), the field of
// view's slider, and five lanes over one track - captures, vehicles lost, the players shot down in
// the match, and the followed player's deaths and kills. A click on the lanes seeks there.
// HudInformationLayer drives it through HUD variables (Demo...); both place it by
// Game/DemoProgressBarLayout.h.
//
// The files are content, made the way a game's own HUD files are: the script is plain HUD builder
// commands and the textures are plain DDS files, drawn here pixel by pixel. To ship them as game
// content, write each one to its archive under its name without the mount point (Menu/).

#include "DemoViewerHudFiles.h"

#include "DemoViewerFont.h"
#include "../Game/DemoProgressBarLayout.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>

namespace dice {
namespace hfe {
namespace hud {

const char* const demoProgressScriptName = "Menu/HUD/HudSetup/Communication/HudElementsDemoProgress.con";
// The HUD's last layer, painted after the rest: the bar covers the corner areas (health, stamina,
// squad) like the rest of the HUD. OpenPR: the TopLayer root itself, not TopLayerHud - Project
// Reality's TopLayerHud also hides on NOT GuiIndex 1500, which would take the bar with it. Each of
// the bar's groups then tests ShowIngameHud itself (split below), as TopLayerHud would have.
const char* const demoProgressParentNode = "TopLayer";

namespace {

using demoBar::Rect;

const char textureFolder[] = "Menu/HUD/Texture/Ingame/DemoProgress/";
const char textureName[] = "Ingame/DemoProgress/";    // the HUD's texture names start under HUD/Texture/
// setTextNodeStyle's alignment.
enum Align { Centre = 0, Right = 1, Left = 2 };

struct Rgb { int r, g, b; };
const Rgb beige = { 211, 210, 179 };    // the HUD's text and bar colour
const Rgb light = { 239, 237, 212 };    // the demo labels' colour
const Rgb black = { 0, 0, 0 };
const Rgb white = { 255, 255, 255 };
const char lightColor[] = "0.937 0.929 0.831";
const char greyColor[] = "0.70 0.70 0.64";
const char deathRedColor[] = "1.0 0.47 0.41";

// ---- drawing ----

struct Pixel { int r, g, b, a; };
typedef std::vector<std::vector<double> > Coverage;    // rows of 0..1
typedef std::vector<std::vector<Pixel> > Image;        // rows of RGBA, 0..255

// To the nearest integer, a half to the even one.
int roundHalfEven(double v)
{
    const double low = std::floor(v);
    const double rest = v - low;
    const int n = static_cast<int>(low);
    if (rest > 0.5)
        return n + 1;
    if (rest < 0.5)
        return n;
    return n % 2 == 0 ? n : n + 1;
}

// How much of each pixel a w x h box with rounded corners covers, shrunk by inset on every side:
// the signed distance to its edge, antialiased over one pixel.
Coverage roundedBox(int w, int h, double radius, double inset = 0.0)
{
    const double cx = w / 2.0, cy = h / 2.0;
    const double hx = cx - inset, hy = cy - inset;
    const double r = std::max(radius - inset, 0.0);
    Coverage coverage(h, std::vector<double>(w));
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const double px = std::fabs(x + 0.5 - cx), py = std::fabs(y + 0.5 - cy);
            const double qx = px - (hx - r), qy = py - (hy - r);
            const double ox = std::max(qx, 0.0), oy = std::max(qy, 0.0);
            const double outside = std::sqrt(ox * ox + oy * oy);
            const double d = outside + std::min(std::max(qx, qy), 0.0) - r;
            coverage[y][x] = std::min(std::max(0.5 - d, 0.0), 1.0);
        }
    }
    return coverage;
}

Coverage full(int w, int h)
{
    return Coverage(h, std::vector<double>(w, 1.0));
}

Image layer(const Coverage& coverage, Rgb rgb, int alpha)
{
    Image image(coverage.size());
    for (std::size_t y = 0; y < coverage.size(); ++y)
        for (std::size_t x = 0; x < coverage[y].size(); ++x) {
            const Pixel pixel = { rgb.r, rgb.g, rgb.b, roundHalfEven(coverage[y][x] * alpha) };
            image[y].push_back(pixel);
        }
    return image;
}

// top drawn over bottom.
Image over(const Image& top, const Image& bottom)
{
    Image image(top.size());
    for (std::size_t y = 0; y < top.size(); ++y) {
        for (std::size_t x = 0; x < top[y].size(); ++x) {
            const Pixel& t = top[y][x];
            const Pixel& b = bottom[y][x];
            const double fa = t.a / 255.0, ba = b.a / 255.0;
            const double oa = fa + ba * (1 - fa);
            Pixel pixel = { 0, 0, 0, 0 };
            if (oa > 0) {
                pixel.r = roundHalfEven((t.r * fa + b.r * ba * (1 - fa)) / oa);
                pixel.g = roundHalfEven((t.g * fa + b.g * ba * (1 - fa)) / oa);
                pixel.b = roundHalfEven((t.b * fa + b.b * ba * (1 - fa)) / oa);
                pixel.a = roundHalfEven(oa * 255);
            }
            image[y].push_back(pixel);
        }
    }
    return image;
}

// A rounded box's border, width wide, and what lies inside it.
void ring(int w, int h, double radius, double width, Coverage& border, Coverage& inner)
{
    const Coverage outer = roundedBox(w, h, radius);
    inner = roundedBox(w, h, radius, width);
    border = outer;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            border[y][x] = std::max(outer[y][x] - inner[y][x], 0.0);
}

Image panelImage()
{
    const int w = demoBar::panel.w, h = demoBar::panel.h;
    Coverage line(h, std::vector<double>(w, 0.0));
    line[0].assign(w, 1.0);
    return over(layer(line, light, 90), layer(full(w, h), black, 175));
}

Image buttonImage(int w, int h, bool hover)
{
    Coverage border, inner;
    ring(w, h, 3, 1.0, border, inner);
    const Rgb dark = { 26, 28, 30 };
    const Rgb lit = { 70, 74, 70 };
    if (hover)
        return over(layer(border, light, 200), layer(inner, lit, 235));
    return over(layer(border, beige, 80), layer(inner, dark, 215));
}

Image selectedImage(int w, int h)
{
    Coverage border, inner;
    ring(w, h, 3, 1.5, border, inner);
    return over(layer(border, light, 240), layer(inner, beige, 55));
}

Image tipImage()
{
    Coverage border, inner;
    ring(demoBar::tipW, demoBar::tipH, 3, 1.0, border, inner);
    return over(layer(border, beige, 150), layer(inner, black, 215));
}

Image descriptionBoxImage(int lines)
{
    Coverage border, inner;
    ring(demoBar::descW, demoBar::descLineH * lines, 4, 1.0, border, inner);
    return over(layer(border, beige, 110), layer(inner, black, 200));
}

// '#' drawn, '.' clear.
Image icon(const char* const* rows, int count, Rgb rgb)
{
    Coverage coverage(count);
    for (int y = 0; y < count; ++y)
        for (const char* c = rows[y]; *c; ++c)
            coverage[y].push_back(*c == '#' ? 1.0 : 0.0);
    return layer(coverage, rgb, 255);
}

#define DEMO_ICON(rows, rgb) icon(rows, static_cast<int>(sizeof(rows) / sizeof(rows[0])), rgb)

// The lanes' icons, 12 x 11, white: the node colour tints them.
const char* const flagRows[] = {
    "............",
    ".#..........",
    ".########...",
    ".#########..",
    ".########...",
    ".#######....",
    ".#..........",
    ".#..........",
    ".#..........",
    ".#..........",
    "............" };
const char* const vehicleRows[] = {
    "............",
    "............",
    "....####....",
    "...#########",
    "...#####....",
    ".##########.",
    "############",
    "############",
    ".#.#.#.#.#..",
    "............",
    "............" };
const char* const deathRows[] = {
    "............",
    "...######...",
    "..########..",
    ".##..##..##.",
    ".##..##..##.",
    ".##########.",
    "..###..###..",
    "...######...",
    "...#.##.#...",
    "............",
    "............" };
const char* const killRows[] = {
    ".....##.....",
    ".....##.....",
    "...######...",
    "..#..##..#..",
    "####....####",
    "####....####",
    "..#..##..#..",
    "...######...",
    ".....##.....",
    ".....##.....",
    "............" };
// A generic rifle, muzzle to the right (towards the victim), 16 x 8.
const char* const weaponRows[] = {
    "................",
    "........#.......",
    "################",
    "###########.....",
    "##...#.##.......",
    "#....#.##.......",
    ".......##.......",
    "................" };
const char* const pauseRows[] = {
    "..........",
    "..##..##..",
    "..##..##..",
    "..##..##..",
    "..##..##..",
    "..##..##..",
    "..##..##..",
    "..##..##..",
    "..##..##..",
    ".........." };
const char* const playRows[] = {
    "..........",
    "..#.......",
    "..###.....",
    "..#####...",
    "..#######.",
    "..#######.",
    "..#####...",
    "..###.....",
    "..#.......",
    ".........." };
// The cinematic view: a clapperboard, 14 x 10.
const char* const cinemaRows[] = {
    "##..##..##..##",
    "##############",
    "..............",
    "##############",
    "#............#",
    "#............#",
    "#............#",
    "#............#",
    "##############",
    ".............." };
// The camera lock: a padlock, 14 x 10.
const char* const lockRows[] = {
    ".....####.....",
    "....##..##....",
    "....##..##....",
    "..##########..",
    "..##########..",
    "..####..####..",
    "..####..####..",
    "..##########..",
    "..##########..",
    ".............." };
// The flight between players, 14 x 10: off; a jump, an arc from one to the next, its arrow landing on
// him; straight there; and the GTA games' way.
const char* const flightOffRows[] = {
    "..............",
    ".##..####.####",
    "#..#.#....#...",
    "#..#.#....#...",
    "#..#.###..###.",
    "#..#.#....#...",
    "#..#.#....#...",
    ".##..#....#...",
    "..............",
    ".............." };
const char* const flightStraightRows[] = {
    "..............",
    "..............",
    ".......#......",
    "###....##..###",
    "###.######.###",
    "###....##..###",
    ".......#......",
    "..............",
    "..............",
    ".............." };
const char* const flightGtaRows[] = {
    "..............",
    ".###.###..##..",
    "#.....#..#..#.",
    "#.....#..#..#.",
    "#.##..#..####.",
    "#..#..#..#..#.",
    "#..#..#..#..#.",
    ".###..#..#..#.",
    "..............",
    ".............." };
const char* const flightRows[] = {
    "..............",
    "....#####.....",
    "..##.....##...",
    ".#.........#..",
    ".#.......#####",
    ".#........###.",
    "###........#..",
    "###...........",
    "###........###",
    ".............." };
// A box with a list to choose from: an arrow down, 8 x 8.
const char* const selectRows[] = {
    "........",
    "........",
    "#######.",
    ".#####..",
    "..###...",
    "...#....",
    "........",
    "........" };
// The list of players: the order the camera takes them in, after the camera above, and the grip each
// name is dragged by, 8 x 10.
const char* const orderRows[] = {
    "...#....",
    "..###...",
    ".#####..",
    "...#....",
    "...#....",
    "...#....",
    "...#....",
    ".#####..",
    "..###...",
    "...#...." };
const char* const gripRows[] = {
    "........",
    ".##.##..",
    ".##.##..",
    "........",
    ".##.##..",
    ".##.##..",
    "........",
    ".##.##..",
    ".##.##..",
    "........" };
// The followed player dead for good: an X over the mark of his fall, 9 x 11.
const char* const deadRows[] = {
    ".........",
    ".........",
    ".#.....#.",
    ".##...##.",
    "..##.##..",
    "...###...",
    "..##.##..",
    ".##...##.",
    ".#.....#.",
    ".........",
    "........." };
// The cinematic camera's smoothing: a movie camera (two reels, the body, the lens hood), 14 x 10.
const char* const cameraRows[] = {
    ".##...##......",
    "#..#.#..#.....",
    "#..#.#..#.....",
    ".##...##......",
    "##########...#",
    "##########..##",
    "#############.",
    "##########..##",
    "##########...#",
    ".............." };
// The roll mode: an attitude indicator, the horizon tilted and the ground filled, 14 x 10.
const char* const rollRows[] = {
    "....######....",
    "..##......##..",
    ".#..........#.",
    "#.........####",
    "#.......######",
    "#.....########",
    "#...##########",
    ".############.",
    "..##########..",
    "....######...." };
// The fog levels: three wavy bands of haze, 14 x 10.
const char* const fogRows[] = {
    "..............",
    ".####...####..",
    "#....###....##",
    "..............",
    ".####...####..",
    "#....###....##",
    "..............",
    ".####...####..",
    "#....###....##",
    ".............." };
// The line of sight: an eye, 14 x 10.
const char* const sightRows[] = {
    "..............",
    "....######....",
    "..##......##..",
    ".#....##....#.",
    "#....####....#",
    "#....####....#",
    ".#....##....#.",
    "..##......##..",
    "....######....",
    ".............." };
// The players through walls: a soldier behind a hatched wall, 14 x 10.
const char* const wallsRows[] = {
    "#.#......##...",
    ".#.#....####..",
    "#.#......##...",
    ".#.#....####..",
    "#.#....######.",
    ".#.#...######.",
    "#.#.....####..",
    ".#.#....#..#..",
    "#.#.....#..#..",
    ".#.#....#..#.." };
// The players' names: a label over a point, 14 x 10.
const char* const namesRows[] = {
    "##############",
    "#............#",
    "#.###.##.###.#",
    "#............#",
    "#.##.####....#",
    "#............#",
    "##############",
    ".....####.....",
    "......##......",
    ".............." };
// The health bars: a heart, 14 x 10.
const char* const healthRows[] = {
    "..###....###..",
    ".#####..#####.",
    ".############.",
    ".############.",
    "..##########..",
    "...########...",
    "....######....",
    ".....####.....",
    "......##......",
    ".............." };

// An uncompressed 32-bit DDS without mips. Every side is at least 8 (the engine skips smaller
// mips); a node smaller than its texture stretches it.
std::string dds(const Image& image)
{
    std::string out;
    const auto u32 = [&out](unsigned int v) {
        for (int i = 0; i < 4; ++i)
            out += static_cast<char>((v >> (8 * i)) & 0xFF);
    };
    const unsigned int h = static_cast<unsigned int>(image.size());
    const unsigned int w = static_cast<unsigned int>(image[0].size());
    out += "DDS ";
    u32(124);                                   // the header's size
    u32(0x1 | 0x2 | 0x4 | 0x8 | 0x1000);        // caps, height, width, pitch, pixel format
    u32(h);
    u32(w);
    u32(w * 4);
    u32(0);                                     // depth
    u32(0);                                     // mips
    out.append(44, '\0');
    u32(32);                                    // the pixel format: 32-bit RGB with alpha
    u32(0x41);
    u32(0);
    u32(32);
    u32(0x00FF0000);
    u32(0x0000FF00);
    u32(0x000000FF);
    u32(0xFF000000);
    u32(0x1000);                                // a texture
    u32(0);
    u32(0);
    u32(0);
    u32(0);
    for (std::size_t y = 0; y < image.size(); ++y)
        for (std::size_t x = 0; x < image[y].size(); ++x) {
            const Pixel& p = image[y][x];
            out += static_cast<char>(p.b);
            out += static_cast<char>(p.g);
            out += static_cast<char>(p.r);
            out += static_cast<char>(p.a);
        }
    return out;
}

// ---- the HUD script ----

std::string format(const char* text, ...)
{
    char buffer[512];
    va_list args;
    va_start(args, text);
    std::vsnprintf(buffer, sizeof(buffer), text, args);
    va_end(args);
    return buffer;
}

std::string teamColor(int team)
{
    const float* const c = demoBar::teamColors[team];
    return format("%.2f %.2f %.2f", c[0], c[1], c[2]);
}

// Each helper writes one node: its create line, then what it shows and where.
class ScriptWriter
{
public:
    void line(const std::string& text) { m_lines.push_back(text); }

    void picture(const std::string& parent, const std::string& name, Rect rect, const std::string& texture,
                 const std::string& color = std::string(), const std::string& show = std::string(),
                 const std::string& pos = std::string(), const std::string& rgb = std::string())
    {
        line(format("hudBuilder.createPictureNode\t\t%s %s %d %d %d %d", parent.c_str(), name.c_str(),
                    rect.x, rect.y, rect.w, rect.h));
        line(format("hudBuilder.setPictureNodeTexture \t%s%s", textureName, texture.c_str()));
        if (!show.empty())
            line("hudBuilder.setNodeShowVariable\t\t" + show);
        if (!pos.empty())
            line("hudBuilder.setNodePosVariable\t\t0 " + pos);
        if (!rgb.empty())
            line(format("hudBuilder.setNodeRGBVariables\t\t%sR %sG %sB", rgb.c_str(), rgb.c_str(), rgb.c_str()));
        else
            line("hudBuilder.setNodeColor \t\t" + (color.empty() ? std::string("1 1 1 1") : color));
    }

    // A text node shows the HUD variable variable, or the string fixed when there is none.
    void text(const std::string& parent, const std::string& name, Rect rect, Align align,
              const std::string& fixed, const std::string& variable = std::string(),
              const std::string& color = lightColor, const std::string& pos = std::string())
    {
        line(format("hudBuilder.createTextNode\t\t%s %s %d %d %d %d", parent.c_str(), name.c_str(),
                    rect.x, rect.y, rect.w, rect.h));
        line(format("hudBuilder.setTextNodeStyle\t\t%s %d", demoViewerFontName(), static_cast<int>(align)));
        if (!variable.empty())
            line("hudBuilder.setTextNodeStringVariable\t" + variable);
        else
            line("hudBuilder.setTextNodeString\t\t" + fixed);
        if (!pos.empty())
            line("hudBuilder.setNodePosVariable\t\t0 " + pos);
        line(format("hudBuilder.setNodeColor \t\t%s 1", color.c_str()));
    }

    // A button without textures is invisible, and silent.
    void button(const std::string& parent, const std::string& name, Rect rect, const std::string& normal,
                const std::string& hover, const std::string& command)
    {
        line(format("hudBuilder.createButtonNode \t\t%s %s %d %d %d %d", parent.c_str(), name.c_str(),
                    rect.x, rect.y, rect.w, rect.h));
        line(format("hudBuilder.setButtonNodeMouseArea\t0 0 %d %d", rect.w, rect.h));
        line(hover.empty() ? std::string("hudBuilder.setButtonNodeTexture \t2 Ingame/GeneralIcons/empty.tga")
                           : format("hudBuilder.setButtonNodeTexture \t2 %s%s", textureName, hover.c_str()));
        line(normal.empty() ? std::string("hudBuilder.setButtonNodeTexture \t1 Ingame/GeneralIcons/empty.tga")
                            : format("hudBuilder.setButtonNodeTexture \t1 %s%s", textureName, normal.c_str()));
        line(format("hudBuilder.setButtonNodeConCmd\t\t\"%s\" 0", command.c_str()));
        if (!normal.empty())
            line("hudBuilder.setButtonNodeConCmd\t\t\"sound.playSound rosePress\" 0");
    }

    // A group of the bar's nodes under the parent node, shown in a demo while logic is set.
    void split(const std::string& name, const std::string& logic)
    {
        line(format("hudBuilder.createSplitNode\t\t%s %s", demoProgressParentNode, name.c_str()));
        line("hudBuilder.setNodeShowVariable\t\tDemoShow");
        line("hudBuilder.setNodeLogicShowVariable\tAND " + logic + " 1");
        line("hudBuilder.setNodeLogicShowVariable\tAND ShowIngameHud 1");   // OpenPR, see above
    }

    std::string contents() const
    {
        std::string out;
        for (std::size_t i = 0; i < m_lines.size(); ++i) {
            if (i)
                out += "\r\n";
            out += m_lines[i];
        }
        return out;
    }

private:
    std::vector<std::string> m_lines;
};

std::string demoProgressScript()
{
    using namespace demoBar;
    // The bar runs to the window's edges (DemoProgressBarLayout.h, layoutFor).
    const Layout bar = layoutFor(builtExtra());
    const char* const laneTextures[Lane_Count] = { "bar_icon_flag.dds", "bar_icon_vehicle.dds",
                                                    "bar_icon_death.dds", "bar_icon_death.dds",
                                                    "bar_icon_kill.dds" };
    const char* const laneColors[Lane_Count] = { lightColor, lightColor, greyColor, deathRedColor,
                                                  lightColor };
    const char* const flightTextures[flightCount] = { "bar_flight_off.dds", "bar_flight.dds",
                                                      "bar_flight_straight.dds", "bar_flight_gta.dds" };
    const std::string none;
    const std::string light1 = std::string(lightColor) + " 1";
    const char* const goneShade = "0.10 0.11 0.12 0.70";         // over what the followed one does not have
    ScriptWriter s;

    s.line("rem OpenBF2's demo progress bar. OpenBF2 makes this script itself (Code/BF2/Menu/");
    s.line("rem DemoViewerHudFiles.cpp) and runs it after the game's HUD when the game has none; as game");
    s.line("rem content it would run at the end of HudSetupMain.con. The variables come from OpenBF2's");
    s.line("rem HudInformationLayer.");
    s.line("");
    s.split("DemoProgress", "DemoProgressShow");
    s.line("hudBuilder.setNodeInTime \t\t0.1");
    s.line("hudBuilder.setNodeOutTime \t\t0.1");
    s.line("hudBuilder.addNodeAlphaShowEffect");
    s.picture("DemoProgress", "DemoBarPanel", demoBar::panelNode, "bar_panel.dds");
    s.line("");
    s.line("rem The lanes and their icons.");
    for (int i = 0; i < Lane_Count; ++i) {
        const Rect lane = { bar.trackX, laneY[i], bar.trackWidth, laneH };
        const Rect laneIcon = { bar.laneIconX, laneY[i], laneIconW, laneH };
        s.picture("DemoProgress", format("DemoBarLane%d", i), lane, "bar_solid.dds", "0.17 0.18 0.19 0.95");
        s.picture("DemoProgress", format("DemoBarLaneIcon%d", i), laneIcon, laneTextures[i],
                  std::string(laneColors[i]) + " 1");
    }
    s.line("");
    s.line("rem The match's players shot down: one line per track pixel, in the colour of the team that");
    s.line("rem lost most there.");
    for (int i = 0; i < bar.trackWidth; ++i) {
        const Rect mark = { bar.trackX + i, laneY[Lane_Deaths], 1, laneH };
        s.picture("DemoProgress", format("DemoBarDeathLine%d", i), mark, "bar_solid.dds", none,
                  format("DemoDeathLine%dShow", i), none, format("DemoDeathLine%d", i));
    }
    s.line("");
    s.line("rem Vehicles lost, one pixel like the deaths, in the vehicle's team colour.");
    for (int i = 0; i < vehicleSlots; ++i) {
        const Rect mark = { bar.trackX, laneY[Lane_Vehicles], 1, laneH };
        s.picture("DemoProgress", format("DemoBarVehicle%d", i), mark, "bar_solid.dds", none,
                  format("DemoVehicle%dShow", i), format("DemoVehicle%dX", i), format("DemoVehicle%d", i));
    }
    s.line("");
    s.line("rem Captures, in the capturing team's colour.");
    for (int i = 0; i < flagSlots; ++i) {
        const Rect mark = { bar.trackX, laneY[Lane_Flags], markW, laneH };
        s.picture("DemoProgress", format("DemoBarFlag%d", i), mark, "bar_solid.dds", none,
                  format("DemoFlag%dShow", i), format("DemoFlag%dX", i), format("DemoFlag%d", i));
    }
    s.line("");
    s.line("rem The followed player's deaths and kills: a red mark where he was shot down, an X over the");
    s.line("rem lane where he was dead for good.");
    for (int i = 0; i < playerSlots; ++i) {
        const Rect death = { bar.trackX, laneY[Lane_FollowedDeaths], markW, laneH };
        const Rect kill = { bar.trackX, laneY[Lane_FollowedKills], markW, laneH };
        s.picture("DemoProgress", format("DemoBarFollowedDeath%d", i), death, "bar_solid.dds",
                  std::string(deathRedColor) + " 1", format("DemoDeath%dShow", i), format("DemoDeath%dX", i));
        s.picture("DemoProgress", format("DemoBarFollowedKill%d", i), kill, "bar_solid.dds", light1,
                  format("DemoKill%dShow", i), format("DemoKill%dX", i));
    }
    for (int i = 0; i < playerSlots; ++i) {
        const Rect dead = { bar.trackX, laneY[Lane_FollowedDeaths], deadMarkW, laneH };
        s.picture("DemoProgress", format("DemoBarFollowedDead%d", i), dead, "bar_icon_dead.dds",
                  std::string(deathRedColor) + " 1", format("DemoDead%dShow", i), format("DemoDead%dX", i));
    }
    s.line("");
    s.line("rem Where a click on the lanes goes (thin, dimmer), then the playhead.");
    const Rect hoverLine = { bar.trackX, lineTop, 1, lineH };
    const Rect playhead = { bar.trackX, lineTop, playheadW, lineH };
    s.picture("DemoProgress", "DemoBarHoverLine", hoverLine, "bar_solid.dds", std::string(lightColor) + " 0.55",
              "DemoHoverLineShow", "DemoHoverLineX");
    s.picture("DemoProgress", "DemoBarPlayhead", playhead, "bar_solid.dds", "1 1 1 1", none, "DemoProgressMarkerX");
    s.line("");
    s.line("rem The time; each team's tickets, or Loading... while a seek runs.");
    s.text("DemoProgress", "DemoBarTime", timeText, Left, none, "DemoTimeString");
    s.text("DemoProgress", "DemoBarSeekText", bar.seekText, Centre, none, "DemoSeekString");
    s.split("DemoProgressTickets", "DemoTicketsShow");
    s.text("DemoProgressTickets", "DemoBarTickets1", bar.tickets1, Right, none, "DemoTeam1TicketsString", teamColor(1));
    s.text("DemoProgressTickets", "DemoBarTickets2", bar.tickets2, Left, none, "DemoTeam2TicketsString", teamColor(2));
    for (int team = 1; team <= 2; ++team) {
        // The game's own flag picture, from a path the HUD variable holds.
        s.picture("DemoProgressTickets", format("DemoBarTeam%dFlag", team), team == 1 ? bar.flag1 : bar.flag2,
                  "bar_solid.dds", "1 1 1 1", format("DemoTeam%dFlagShow", team));
        s.line(format("hudBuilder.setPictureNodeVariableTexture\tDemoTeam%dFlagPath", team));
    }
    s.line("");

    s.line("rem The controls, only while the demo controls (Q) free the pointer.");
    s.split("DemoProgressControls", "DemoRecInterfaceShow");
    s.button("DemoProgressControls", "DemoBarBack", backButton, "bar_button34.dds", "bar_button34_hover.dds",
             "demo.seekDemoRelative -10");
    s.button("DemoProgressControls", "DemoBarPause", pauseButton, "bar_button30.dds", "bar_button30_hover.dds",
             "demo.toggleDemoPauseOrPlay");
    s.button("DemoProgressControls", "DemoBarForward", forwardButton, "bar_button34.dds",
             "bar_button34_hover.dds", "demo.seekDemoRelative 10");
    const Rect backLabel = { backButton.x, textY, backButton.w, 14 };
    const Rect pauseIconRect = { pauseButton.x + 10, rowY + 4, 10, 10 };
    const Rect forwardLabel = { forwardButton.x, textY, forwardButton.w, 14 };
    s.text("DemoProgressControls", "DemoBarBackLabel", backLabel, Centre, "-10s");
    s.picture("DemoProgressControls", "DemoBarPauseIcon", pauseIconRect, "bar_pause.dds", none, "DemoPlayingShow");
    s.picture("DemoProgressControls", "DemoBarPlayIcon", pauseIconRect, "bar_play.dds", none, "DemoPausedShow");
    s.text("DemoProgressControls", "DemoBarForwardLabel", forwardLabel, Centre, "+10s");
    for (int i = 0; i < speedCount; ++i) {
        const Rect speed = { bar.speedX0 + i * (speedW + speedGap), rowY, speedW, buttonH };
        const Rect label = { speed.x, textY, speedW, 14 };
        s.button("DemoProgressControls", format("DemoBarSpeed%d", i), speed, "bar_button36.dds",
                 "bar_button36_hover.dds", format("demo.setDemoSpeed %d", speedRates[i]));
        s.picture("DemoProgressControls", format("DemoBarSpeedSel%d", i), speed, "bar_selected36.dds", none,
                  format("DemoSpeed%dSel", i));
        s.text("DemoProgressControls", format("DemoBarSpeedLabel%d", i), label, Centre, speedLabels[i]);
    }
    s.line("rem The cinematic camera's smoothing (0 = off), the roll mode, the cinematic view, the lock,");
    s.line("rem then the boxes of the part it holds to and of the flight between players.");
    s.picture("DemoProgressControls", "DemoBarCameraIcon", bar.cameraIcon, "bar_camera.dds");
    for (int i = 0; i < smoothLevels; ++i) {
        const Rect smooth = { bar.smoothX0 + i * (smoothW + smoothGap), row2Y, smoothW, buttonH };
        const Rect label = { smooth.x, text2Y, smoothW, 14 };
        s.button("DemoProgressControls", format("DemoBarCamSmooth%d", i), smooth, "bar_button18.dds",
                 "bar_button18_hover.dds", format("demo.setCameraSmoothing %d", i));
        s.picture("DemoProgressControls", format("DemoBarCamSmoothSel%d", i), smooth, "bar_selected18.dds", none,
                  format("DemoCamSmooth%dSel", i));
        s.text("DemoProgressControls", format("DemoBarCamSmoothLabel%d", i), label, Centre, format("%d", i));
    }
    const Rect rollIconRect = { bar.rollButton.x + 5, row2Y + 4, 14, 10 };
    const Rect cinemaIconRect = { bar.cinemaButton.x + 5, row2Y + 4, 14, 10 };
    s.button("DemoProgressControls", "DemoBarRoll", bar.rollButton, "bar_button24.dds", "bar_button24_hover.dds",
             "demo.toggleCameraRoll");
    s.picture("DemoProgressControls", "DemoBarRollSel", bar.rollButton, "bar_selected24.dds", none, "DemoCamRollMode");
    s.picture("DemoProgressControls", "DemoBarRollIcon", rollIconRect, "bar_roll.dds");
    s.button("DemoProgressControls", "DemoBarCinema", bar.cinemaButton, "bar_button24.dds", "bar_button24_hover.dds",
             "demo.toggleCinematicView");
    s.picture("DemoProgressControls", "DemoBarCinemaSel", bar.cinemaButton, "bar_selected24.dds", none,
              "DemoCinematicView");
    s.picture("DemoProgressControls", "DemoBarCinemaIcon", cinemaIconRect, "bar_cinema.dds");
    const Rect lockIconRect = { bar.lockButton.x + 5, row2Y + 4, 14, 10 };
    s.button("DemoProgressControls", "DemoBarLock", bar.lockButton, "bar_button24.dds", "bar_button24_hover.dds",
             "demo.toggleCameraLock");
    s.picture("DemoProgressControls", "DemoBarLockSel", bar.lockButton, "bar_selected24.dds", none, "DemoCamLock");
    s.picture("DemoProgressControls", "DemoBarLockIcon", lockIconRect, "bar_lock.dds");
    const Rect lockPartText = { bar.lockPartSelect.x + 6, text2Y, bar.lockPartSelect.w - 18, 14 };
    const Rect lockPartArrow = { bar.lockPartSelect.x + bar.lockPartSelect.w - 12, row2Y + 5, 8, 8 };
    const Rect lockPartShade = { bar.lockPartSelect.x + 3, row2Y + 3, bar.lockPartSelect.w - 16, buttonH - 6 };
    s.button("DemoProgressControls", "DemoBarLockPart", bar.lockPartSelect, "bar_button64.dds",
             "bar_button64_hover.dds", "demo.toggleLockPartMenu");
    s.text("DemoProgressControls", "DemoBarLockPartText", lockPartText, Left, none, "DemoLockPartString");
    s.picture("DemoProgressControls", "DemoBarLockPartShade", lockPartShade, "bar_solid.dds", goneShade,
              "DemoLockPartGone");
    s.picture("DemoProgressControls", "DemoBarLockPartArrow", lockPartArrow, "bar_select.dds");
    const Rect flightIconRect = { bar.flightSelect.x + 5, row2Y + 4, 14, 10 };
    const Rect flightArrowRect = { bar.flightSelect.x + 24, row2Y + 5, 8, 8 };
    s.button("DemoProgressControls", "DemoBarFlight", bar.flightSelect, "bar_button36.dds",
             "bar_button36_hover.dds", "demo.togglePlayerFlightMenu");
    for (int i = 0; i < flightCount; ++i)
        s.picture("DemoProgressControls", format("DemoBarFlightIcon%d", i), flightIconRect, flightTextures[i],
                  none, format("DemoFlight%dSel", i));
    s.picture("DemoProgressControls", "DemoBarFlightArrow", flightArrowRect, "bar_select.dds");
    s.line("rem The field of view: its slider, with a line at the original one, and its degrees.");
    const Rect fovMark = { bar.fovTrack.x + fovPixel(static_cast<float>(fovOriginal)), row2Y + 2, 1, buttonH - 4 };
    const Rect fovHandle = { bar.fovTrack.x, row2Y + (buttonH - fovHandleH) / 2, fovHandleW, fovHandleH };
    s.text("DemoProgressControls", "DemoBarFovLabel", bar.fovLabel, Right, "FOV");
    s.picture("DemoProgressControls", "DemoBarFovTrack", bar.fovTrack, "bar_solid.dds", "0.42 0.44 0.42 0.95");
    s.picture("DemoProgressControls", "DemoBarFovMark", fovMark, "bar_solid.dds", "0.98 0.75 0.28 1");
    s.picture("DemoProgressControls", "DemoBarFovHandle", fovHandle, "bar_solid.dds", light1, none, "DemoFovX");
    s.text("DemoProgressControls", "DemoBarFovValue", bar.fovValue, Left, none, "DemoFovString");
    s.button("DemoProgressControls", "DemoBarFov", bar.fovArea, none, none, "demo.setFovToPointer");
    s.line("rem The view tools at the right: the map's fog (0 = the map's own, 3 = none), the followed");
    s.line("rem player's line of sight, the players through walls, their names and the health bars.");
    s.picture("DemoProgressControls", "DemoBarFogIcon", bar.fogIcon, "bar_fog.dds");
    for (int i = 0; i < fogLevels; ++i) {
        const Rect fog = { bar.fogX0 + i * (smoothW + smoothGap), row2Y, smoothW, buttonH };
        const Rect label = { fog.x, text2Y, smoothW, 14 };
        s.button("DemoProgressControls", format("DemoBarFog%d", i), fog, "bar_button18.dds",
                 "bar_button18_hover.dds", format("demo.setFogLevel %d", i));
        s.picture("DemoProgressControls", format("DemoBarFogSel%d", i), fog, "bar_selected18.dds", none,
                  format("DemoFog%dSel", i));
        s.text("DemoProgressControls", format("DemoBarFogLabel%d", i), label, Centre, format("%d", i));
    }
    const Rect sightIconRect = { bar.sightButton.x + 5, row2Y + 4, 14, 10 };
    const Rect wallsIconRect = { bar.wallsButton.x + 5, row2Y + 4, 14, 10 };
    s.button("DemoProgressControls", "DemoBarSight", bar.sightButton, "bar_button24.dds", "bar_button24_hover.dds",
             "demo.toggleSightLine");
    s.picture("DemoProgressControls", "DemoBarSightSel", bar.sightButton, "bar_selected24.dds", none, "DemoSightLine");
    s.picture("DemoProgressControls", "DemoBarSightIcon", sightIconRect, "bar_sight.dds");
    s.button("DemoProgressControls", "DemoBarWalls", bar.wallsButton, "bar_button24.dds", "bar_button24_hover.dds",
             "demo.togglePlayersThroughWalls");
    s.picture("DemoProgressControls", "DemoBarWallsSel", bar.wallsButton, "bar_selected24.dds", none,
              "DemoPlayersThroughWalls");
    s.picture("DemoProgressControls", "DemoBarWallsIcon", wallsIconRect, "bar_walls.dds");
    const Rect namesIconRect = { bar.namesButton.x + 5, row2Y + 4, 14, 10 };
    const Rect healthIconRect = { bar.healthButton.x + 5, row2Y + 4, 14, 10 };
    s.button("DemoProgressControls", "DemoBarNames", bar.namesButton, "bar_button24.dds", "bar_button24_hover.dds",
             "demo.togglePlayerNames");
    s.picture("DemoProgressControls", "DemoBarNamesSel", bar.namesButton, "bar_selected24.dds", none,
              "DemoPlayerNames");
    s.picture("DemoProgressControls", "DemoBarNamesIcon", namesIconRect, "bar_names.dds");
    s.button("DemoProgressControls", "DemoBarHealth", bar.healthButton, "bar_button24.dds",
             "bar_button24_hover.dds", "demo.toggleHealthBars");
    s.picture("DemoProgressControls", "DemoBarHealthSel", bar.healthButton, "bar_selected24.dds", none,
              "DemoHealthBars");
    s.picture("DemoProgressControls", "DemoBarHealthIcon", healthIconRect, "bar_health.dds");
    s.line("rem A click on the lanes seeks where the hover line stands.");
    s.button("DemoProgressControls", "DemoBarSeek", bar.clickArea, none, none, "demo.seekDemoToPointer");
    s.line("");

    s.line("rem The lists those boxes open, over the bar; a part the followed one does not have is dimmed.");
    s.split("DemoLockPartMenu", "DemoLockPartMenuShow");
    for (int i = 0; i < lockPartCount; ++i) {
        const Rect part = { bar.lockPartMenu.x, bar.lockPartMenu.y + i * buttonH, bar.lockPartMenu.w, buttonH };
        const Rect label = { part.x + 6, part.y + 2 - textRaise, part.w - 12, 14 };
        const Rect shade = { part.x + 3, part.y + 3, part.w - 6, buttonH - 6 };
        s.picture("DemoLockPartMenu", format("DemoBarLockPartBack%d", i), part, "bar_solid.dds", "0.10 0.11 0.12 1");
        s.button("DemoLockPartMenu", format("DemoBarLockPart%d", i), part, "bar_button64.dds",
                 "bar_button64_hover.dds", format("demo.setLockPart %d", i));
        s.picture("DemoLockPartMenu", format("DemoBarLockPartSel%d", i), part, "bar_selected64.dds", none,
                  format("DemoLockPart%dSel", i));
        s.text("DemoLockPartMenu", format("DemoBarLockPartName%d", i), label, Left, none,
               format("DemoLockPart%dName", i));
        s.picture("DemoLockPartMenu", format("DemoBarLockPartShade%d", i), shade, "bar_solid.dds", goneShade,
                  format("DemoLockPart%dGone", i));
    }
    s.split("DemoFlightMenu", "DemoFlightMenuShow");
    for (int i = 0; i < flightCount; ++i) {
        const Rect flight = { bar.flightMenu.x, bar.flightMenu.y + i * buttonH, bar.flightMenu.w, buttonH };
        const Rect icon = { flight.x + (flight.w - 14) / 2, flight.y + 4, 14, 10 };
        // Opaque: the speeds are behind it.
        s.picture("DemoFlightMenu", format("DemoBarFlightBack%d", i), flight, "bar_solid.dds", "0.10 0.11 0.12 1");
        s.button("DemoFlightMenu", format("DemoBarFlight%d", i), flight, "bar_button36.dds",
                 "bar_button36_hover.dds", format("demo.setPlayerFlight %d", i));
        s.picture("DemoFlightMenu", format("DemoBarFlightSel%d", i), flight, "bar_selected36.dds", none,
                  format("DemoFlight%dSel", i));
        s.picture("DemoFlightMenu", format("DemoBarFlightMenuIcon%d", i), icon, flightTextures[i]);
    }
    s.line("");

    s.line("rem How far from the camera the names and the health bars show, while either is on.");
    s.split("DemoTagRange", "DemoTagRangeShow");
    const Rect rangeHandle = { bar.tagRangeTrack.x, bar.tagRangeBox.y + (buttonH - fovHandleH) / 2, fovHandleW,
                               fovHandleH };
    s.picture("DemoTagRange", "DemoBarTagRangeBack", bar.tagRangeBox, "bar_solid.dds", "0.10 0.11 0.12 0.85");
    s.text("DemoTagRange", "DemoBarTagRangeLabel", bar.tagRangeLabel, Left, none, "DemoTagRangeLabelString");
    s.picture("DemoTagRange", "DemoBarTagRangeTrack", bar.tagRangeTrack, "bar_solid.dds", "0.42 0.44 0.42 0.95");
    s.picture("DemoTagRange", "DemoBarTagRangeHandle", rangeHandle, "bar_solid.dds", light1, none,
              "DemoTagRangeX");
    s.text("DemoTagRange", "DemoBarTagRangeValue", bar.tagRangeValue, Left, none, "DemoTagRangeString");
    s.button("DemoTagRange", "DemoBarTagRange", bar.tagRangeArea, none, none, "demo.setTagRangeToPointer");
    s.line("");

    s.line("rem The time under the hover line (or the seek's target).");
    s.split("DemoProgressHover", "DemoHoverShow");
    const Rect tipRect = { bar.trackX, tipY, tipW, tipH };
    const Rect tipText = { bar.trackX, tipY - textRaise, tipW, tipH };
    s.picture("DemoProgressHover", "DemoBarHoverTip", tipRect, "bar_tip.dds", none, none, "DemoHoverX");
    s.text("DemoProgressHover", "DemoBarHoverText", tipText, Centre, none, "DemoHoverString", lightColor,
           "DemoHoverX");
    s.line("");
    s.line("rem What lies under the hover line: one event per line, line 0 at the bottom.");
    s.split("DemoMarkerInfo", "DemoMarkerShow");
    for (int n = 1; n <= descriptionLines; ++n) {
        const Rect box = { descX, descBottomY - descLineH * (n - 1), descW, descLineH * n };
        s.picture("DemoMarkerInfo", format("DemoBarInfoBox%d", n), box, format("bar_description%d.dds", n), none,
                  format("DemoMarkerBox%dShow", n - 1));
    }
    const int leftW = descMid - killIconW / 2 - killIconGap - descX;
    const int rightX = descMid + killIconW / 2 + killIconGap;
    for (int i = 0; i < descriptionLines; ++i) {
        const int y = descBottomY - descLineH * i;
        const int ty = y + 1 - textRaise;
        const Rect whole = { descX, ty, descW, 14 };
        const Rect left = { descX, ty, leftW, 14 };
        const Rect weaponRect = { descMid - killIconW / 2, y + 4, killIconW, 8 };
        const Rect skullRect = { descMid - laneIconW / 2, y + 2, laneIconW, laneH };
        const Rect right = { rightX, ty, descX + descW - rightX, 14 };
        s.text("DemoMarkerInfo", format("DemoBarInfoText%d", i), whole, Centre, none,
               format("DemoMarkerLine%dText", i));
        s.text("DemoMarkerInfo", format("DemoBarInfoLeft%d", i), left, Right, none,
               format("DemoMarkerLine%dLeft", i));
        s.picture("DemoMarkerInfo", format("DemoBarInfoWeapon%d", i), weaponRect, "bar_icon_weapon.dds", light1,
                  format("DemoMarkerLine%dWeaponShow", i));
        s.picture("DemoMarkerInfo", format("DemoBarInfoSkull%d", i), skullRect, "bar_icon_death.dds", light1,
                  format("DemoMarkerLine%dSkullShow", i));
        const Rect deadRect = { descMid - deadMarkW / 2, y + 2, deadMarkW, laneH };
        s.picture("DemoMarkerInfo", format("DemoBarInfoDead%d", i), deadRect, "bar_icon_dead.dds",
                  std::string(deathRedColor) + " 1", format("DemoMarkerLine%dDeadShow", i));
        s.text("DemoMarkerInfo", format("DemoBarInfoRight%d", i), right, Left, none,
               format("DemoMarkerLine%dRight", i));
    }
    s.line("");
    s.line("rem The controls' names and descriptions, over the rest (Code/BF2/Menu/DemoTipNode.h).");
    s.split("DemoProgressTips", "DemoRecInterfaceShow");
    s.line("");
    return s.contents();
}

} // anonymous namespace

std::vector<DemoViewerHudFile> demoViewerHudFiles()
{
    using namespace demoBar;
    struct Texture { const char* name; Image image; };
    const Texture textures[] = {
        { "bar_panel.dds", panelImage() },
        { "bar_solid.dds", layer(full(8, 8), white, 255) },
        { "bar_button18.dds", buttonImage(smoothW, buttonH, false) },
        { "bar_button18_hover.dds", buttonImage(smoothW, buttonH, true) },
        { "bar_button24.dds", buttonImage(cinemaButton.w, buttonH, false) },
        { "bar_button24_hover.dds", buttonImage(cinemaButton.w, buttonH, true) },
        { "bar_button30.dds", buttonImage(pauseButton.w, buttonH, false) },
        { "bar_button30_hover.dds", buttonImage(pauseButton.w, buttonH, true) },
        { "bar_button34.dds", buttonImage(backButton.w, buttonH, false) },
        { "bar_button34_hover.dds", buttonImage(backButton.w, buttonH, true) },
        { "bar_button36.dds", buttonImage(speedW, buttonH, false) },
        { "bar_button36_hover.dds", buttonImage(speedW, buttonH, true) },
        { "bar_button64.dds", buttonImage(lockPartSelect.w, buttonH, false) },
        { "bar_button64_hover.dds", buttonImage(lockPartSelect.w, buttonH, true) },
        { "bar_selected64.dds", selectedImage(lockPartSelect.w, buttonH) },
        { "bar_selected18.dds", selectedImage(smoothW, buttonH) },
        { "bar_selected24.dds", selectedImage(cinemaButton.w, buttonH) },
        { "bar_selected36.dds", selectedImage(speedW, buttonH) },
        { "bar_select.dds", DEMO_ICON(selectRows, light) },
        { "bar_order.dds", DEMO_ICON(orderRows, light) },
        { "bar_grip.dds", DEMO_ICON(gripRows, white) },
        { "bar_pause.dds", DEMO_ICON(pauseRows, light) },
        { "bar_play.dds", DEMO_ICON(playRows, light) },
        { "bar_camera.dds", DEMO_ICON(cameraRows, light) },
        { "bar_roll.dds", DEMO_ICON(rollRows, light) },
        { "bar_cinema.dds", DEMO_ICON(cinemaRows, light) },
        { "bar_lock.dds", DEMO_ICON(lockRows, light) },
        { "bar_flight.dds", DEMO_ICON(flightRows, light) },
        { "bar_flight_off.dds", DEMO_ICON(flightOffRows, light) },
        { "bar_flight_straight.dds", DEMO_ICON(flightStraightRows, light) },
        { "bar_flight_gta.dds", DEMO_ICON(flightGtaRows, light) },
        { "bar_fog.dds", DEMO_ICON(fogRows, light) },
        { "bar_sight.dds", DEMO_ICON(sightRows, light) },
        { "bar_walls.dds", DEMO_ICON(wallsRows, light) },
        { "bar_names.dds", DEMO_ICON(namesRows, light) },
        { "bar_health.dds", DEMO_ICON(healthRows, light) },
        { "bar_icon_flag.dds", DEMO_ICON(flagRows, white) },
        { "bar_icon_vehicle.dds", DEMO_ICON(vehicleRows, white) },
        { "bar_icon_death.dds", DEMO_ICON(deathRows, white) },
        { "bar_icon_kill.dds", DEMO_ICON(killRows, white) },
        { "bar_icon_dead.dds", DEMO_ICON(deadRows, white) },
        { "bar_icon_weapon.dds", DEMO_ICON(weaponRows, white) },
        { "bar_tip.dds", tipImage() },
    };
    std::vector<DemoViewerHudFile> files;
    // The font first: the script names the one there is.
    DemoViewerFont font;
    if (makeDemoViewerFont(&font)) {
        Image letters(font.height, std::vector<Pixel>(font.width));
        for (int y = 0; y < font.height; ++y)
            for (int x = 0; x < font.width; ++x) {
                const Pixel pixel = { 255, 255, 255, font.alpha[static_cast<std::size_t>(y) * font.width + x] };
                letters[y][x] = pixel;
            }
        const std::string name = demoViewerFontName();
        DemoViewerHudFile metrics = { name, font.metrics };
        DemoViewerHudFile texture = { name.substr(0, name.find_last_of('.')) + ".dds", dds(letters) };
        files.push_back(metrics);
        files.push_back(texture);
    }
    DemoViewerHudFile script = { demoProgressScriptName, demoProgressScript() };
    files.push_back(script);
    for (std::size_t i = 0; i < sizeof(textures) / sizeof(textures[0]); ++i) {
        DemoViewerHudFile file = { std::string(textureFolder) + textures[i].name, dds(textures[i].image) };
        files.push_back(file);
    }
    for (int n = 1; n <= descriptionLines; ++n) {
        DemoViewerHudFile file = { std::string(textureFolder) + format("bar_description%d.dds", n),
                                   dds(descriptionBoxImage(n)) };
        files.push_back(file);
    }
    return files;
}

#undef DEMO_ICON

} // namespace hud
} // namespace hfe
} // namespace dice
