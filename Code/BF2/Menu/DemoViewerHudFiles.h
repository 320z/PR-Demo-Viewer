// [CHOSEN, not recovered] OpenBF2's demo viewer: the progress bar's HUD files - its HUD script and
// its textures - as a game that shipped the bar would have them in its menu archives. OpenBF2 makes
// them itself and serves them as built-in files (DemoViewerHud.cpp says why and how).

#ifndef MENU_DEMOVIEWERHUDFILES_H
#define MENU_DEMOVIEWERHUDFILES_H

#include <string>
#include <vector>

namespace dice {
namespace hfe {
namespace hud {

struct DemoViewerHudFile
{
    std::string name;    // the path the game reads it from, e.g. Menu/HUD/Texture/...
    std::string data;
};

// The bar's HUD script, where it would sit in Menu_server.zip (mounted at Menu/).
extern const char* const demoProgressScriptName;
// The HUD node the bar hangs under.
extern const char* const demoProgressParentNode;

// The bar's script, its textures (uncompressed 32-bit DDS, where they would sit in Menu_client.zip) and its
// font where the game's lacks letters (DemoViewerFont.h), each under the name the game reads it by.
std::vector<DemoViewerHudFile> demoViewerHudFiles();

} // namespace hud
} // namespace hfe
} // namespace dice

#endif // MENU_DEMOVIEWERHUDFILES_H
