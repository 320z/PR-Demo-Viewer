// [CHOSEN, not recovered] OpenBF2's demo viewer: its HUD content - the progress bar, the demo
// controls' (Q) changes and the cinematic view - added to the HUD the game's scripts build, unless
// the game's own content has it. The .cpp says why it is not game content and how it could be.

#ifndef MENU_DEMOVIEWERHUD_H
#define MENU_DEMOVIEWERHUD_H

#include "../Core/BuildConfig.h"
#if !DEDICATED

#include <string>

namespace dice { namespace hfe { namespace menu { class Ref2System; } } }
namespace dice {
namespace hfe {
namespace hud {

class Bf2HudBuilder;

// Run right after hudScript, the game's main HUD script, has built the HUD. The bar is built for
// the window system's HUD is drawn in, so it runs to that window's edges.
void addDemoViewerHudContent(Bf2HudBuilder& builder, menu::Ref2System& system, const std::string& hudScript);

} // namespace hud
} // namespace hfe
} // namespace dice

#endif // !DEDICATED
#endif // MENU_DEMOVIEWERHUD_H
