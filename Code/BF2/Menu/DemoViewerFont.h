// [CHOSEN, not recovered] OpenBF2's demo viewer: the bar's font. It is the game's own bar font, read from
// the player's installation, with the letters that one lacks for the viewer's texts: the accented ones are
// its own letters with the mark drawn over or under them, and the Cyrillic ones come from the game's
// Russian font. Made when the HUD is, in memory: no file of the game changes or goes with the viewer.
#ifndef MENU_DEMOVIEWERFONT_H
#define MENU_DEMOVIEWERFONT_H

#include <string>
#include <vector>

namespace dice {
namespace hfe {
namespace hud {

struct DemoViewerFont
{
    std::string metrics;                                   // the .dif
    int width, height;                                     // the texture, white with this alpha
    std::vector<unsigned char> alpha;
};

// Where the engine finds the font: the viewer's once makeDemoViewerFont made it, else the game's.
const char* demoViewerFontName();
// Without one (a font in a format it does not read), the bar keeps the game's font and, where that one
// lacks the letters, English texts.
bool makeDemoViewerFont(DemoViewerFont* font);

} // namespace hud
} // namespace hfe
} // namespace dice

#endif // MENU_DEMOVIEWERFONT_H
