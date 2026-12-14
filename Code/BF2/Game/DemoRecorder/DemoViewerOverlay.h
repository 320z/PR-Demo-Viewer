// [CHOSEN, not recovered] OpenBF2's demo viewer: what it draws over the world - the followed
// player's line of sight and the soldiers seen through walls - and the map's fog it can thin out.
//
// The viewer (DemoViewerOverlay.cpp) publishes one frame of the overlay; the renderer
// (RendDX9/DemoViewerOverlayDraw.cpp) finds it through the class manager's simple singleton named
// below and draws it. Nothing is published outside demo playback, so a live game shows none of it.

#ifndef GAME_DEMORECORDER_DEMOVIEWEROVERLAY_H
#define GAME_DEMORECORDER_DEMOVIEWEROVERLAY_H

#include "../../Core/IBase.h"

namespace dice {
namespace hfe {

// One drawn frame of the overlay. Plain data: the viewer and the renderer are separate images.
struct DemoOverlayFrame
{
    enum { maxSoldiers = 256 };

    // The followed player's line of sight: from his camera to what it meets, or to the limit.
    bool  sightLine;
    float sightFrom[3];
    float sightTo[3];
    float sightColor[4];

    // The soldiers drawn through walls, each in its team's colour. The soldier objects are only
    // compared with the geometry's owner object, never used.
    int         soldierCount;
    const void* soldiers[maxSoldiers];
    float       soldierColor[maxSoldiers][4];

    // The depth the world writes: 0 for the projection's own; otherwise a logarithmic depth,
    // log2(w + 1) / log2(logDepthFar + 1), as a mod's shaders may write it (OpenPR: Project
    // Reality's shared/realitydepth.fxh, FarPlane 10000).
    float logDepthFar;
};

class IDemoViewerOverlay : public IBase
{
public:
    // This frame's overlay, or null outside demo playback.
    virtual const DemoOverlayFrame* getDemoOverlayFrame() = 0;
};

// The name of the class manager's simple singleton the viewer registers the overlay under.
#define BF2_DEMO_VIEWER_OVERLAY_SINGLETON "DemoViewerOverlay"

#ifndef BF2_IMAGE_RENDDX9
// The viewer's side, in DemoViewerOverlay.cpp. The progress bar's buttons and the demo.* commands
// set these; they act during demo playback only.

// 0 = the map's own fog; 1 and 2 thinner and farther, the view distance with them; 3 = no fog.
int  demoFogLevel();
void setDemoFogLevel(int level);
// The followed player's line of sight.
bool demoSightLine();
void setDemoSightLine(bool on);
// The soldiers drawn through walls, in their team's colour.
bool demoPlayersThroughWalls();
void setDemoPlayersThroughWalls(bool on);
// The players' names and the health bars, over the players and the vehicles. Menu/DemoPlayerTagsNode.h
// draws both.
bool demoPlayerNames();
void setDemoPlayerNames(bool on);
bool demoHealthBars();
void setDemoHealthBars(bool on);
// How far from the camera both show, in metres; 0 is no limit.
int  demoTagRange();
void setDemoTagRange(int metres);
// The player whose first-person view is shown, or -1.
int  demoFirstPersonPlayer();
// Each drawn frame of demo playback: publishes the overlay for the followed player (-1 for none)
// and keeps the chosen fog. firstPerson: the view is that player's own, so his own line and body
// are left out.
void updateDemoViewerOverlay(int followedPlayerId, bool firstPerson);
#endif

} // namespace hfe
} // namespace dice

#endif // GAME_DEMORECORDER_DEMOVIEWEROVERLAY_H
