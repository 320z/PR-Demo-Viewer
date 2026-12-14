// [CHOSEN, not recovered] OpenBF2's demo viewer: its overlay (the followed player's line of sight,
// the players through walls) and the map's fog levels. DemoViewerOverlay.h says how the renderer
// reads the overlay.

#include "DemoViewerOverlay.h"

#include "DemoSpectatorCamera.h"     // demoViewFrameHook
#include "../DemoProgressBarLayout.h"
#include "../IGame.h"
#include "../IGameLogic.h"
#include "../Objects/IObject.h"
#include "../Objects/IPlayer.h"
#include "../Objects/ICameraObject.h"
#include "../Objects/IObjectTemplate.h"
#include "../Objects/Game/Soldier.h"
#include "../../Core/Ids.h"
#include "../../Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#if !DEDICATED
#include "../../OpenPR/OpenPR.h"
#endif
#include "../../Core/ClassManager.h"
#include "../../Core/SettingsRepostitory.h"
#include "../../Core/SmartItf.h"
#include "../../Math/Mat4.h"
#include "../../Math/Vec3.h"
#include "../../Scene/Object/ObjectManager.h"
#include "../../Scene/Object/ObjectPredicator.h"
#include "../../Scene/Object/PlayerManager.h"

#include <cmath>
#include <string>

namespace dice {
namespace hfe {

namespace {

// How far the line of sight reaches when it meets nothing, in metres.
const float sightLimit = 500.0f;
// How much farther fog levels 1 and 2 put the fog and the view distance; level 3 keeps level 2's
// view distance with no fog at all.
const float fogScales[3] = { 1.0f, 1.6f, 2.5f };
// The game's bounds for the view distance (GameLogic::setMaximumLevelViewDistance).
const int viewDistanceMin = 20;
const int viewDistanceMax = 3000;
// The overlay's colours are the bar's team colours (DemoProgressBarLayout.h), this opaque.
const float sightAlpha = 0.95f;
const float wallsAlpha = 0.7f;
// OpenPR: Project Reality's shaders write a logarithmic depth up to this far plane
// (shared/realitydepth.fxh: FarPlane 10000).
const float prLogDepthFar = 10000.0f;

bool s_sightLine = false;
bool s_playersThroughWalls = false;
bool s_playerNames = true;
bool s_healthBars = false;
int  s_tagRange = demoBar::tagRangeDefault;
int  s_firstPersonPlayer = -1;
int  s_fogLevel = 0;

// The map's fog and view distance, and what this file last left in the settings: a value that
// differs from the latter was set by the map (a level load), and becomes the map's.
bool s_fogSeen = false;
Vec4 s_mapFog = { 0.0f, 0.0f, 0.0f, 0.0f };
int  s_mapView = 0;
Vec4 s_seenFog = { 0.0f, 0.0f, 0.0f, 0.0f };
int  s_seenView = 0;

DemoOverlayFrame s_frame;
bool s_framePublished = false;

class DemoViewerOverlay : public IDemoViewerOverlay
{
public:
    void  addRef() {}
    int   getRef() { return 1; }
    int   release() { return 1; }
    void* queryInterface(unsigned int) const { return 0; }
    const DemoOverlayFrame* getDemoOverlayFrame()
    {
        return s_framePublished && game && game->isPlayingDemo() ? &s_frame : 0;
    }
};

DemoViewerOverlay s_overlay;
bool s_overlayRegistered = false;

Vec4 currentFog()
{
    static const Vec4 none = { 0.0f, 0.0f, 0.0f, 0.0f };
    return settings->Vec4Get(std::string("GSFogStartEndAndBase"), none);
}

int currentViewDistance()
{
    static const int fallback = 850;
    return settings->intGet(std::string("GSViewDistance"), fallback);
}

bool sameFog(const Vec4& a, const Vec4& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

// Keeps the chosen fog level over the map's values, whatever the map sets them to.
void keepDemoFog()
{
    if (!settings || !gameLogic)
        return;
    const Vec4 fog = currentFog();
    const int view = currentViewDistance();
    if (!s_fogSeen || !sameFog(fog, s_seenFog) || view != s_seenView)
    {
        s_mapFog = fog;
        s_mapView = view;
    }

    Vec4 wantFog = s_mapFog;
    int wantView = s_mapView;
    if (s_fogLevel > 0)
    {
        const float scale = fogScales[s_fogLevel < 3 ? s_fogLevel : 2];
        wantView = static_cast<int>(static_cast<float>(s_mapView) * scale);
        if (wantView < viewDistanceMin)
            wantView = viewDistanceMin;
        if (wantView > viewDistanceMax)
            wantView = viewDistanceMax;
        if (s_fogLevel < 3)
        {
            wantFog.x = s_mapFog.x * scale;
            wantFog.y = s_mapFog.y * scale;
        }
        else
        {
            // Start and end past the far plane: nothing reaches the fog.
            wantFog.x = static_cast<float>(wantView) * 4.0f;
            wantFog.y = static_cast<float>(wantView) * 5.0f;
        }
    }
    if (!sameFog(wantFog, fog))
        gameLogic->setFogStartEndAndBase(wantFog);
    if (wantView != view)
        gameLogic->setMaximumLevelViewDistance(static_cast<float>(wantView));
    s_seenFog = currentFog();
    s_seenView = currentViewDistance();
    s_fogSeen = true;
}

void teamColor(int team, float alpha, float out[4])
{
    const int index = team == 1 || team == 2 ? team : 0;
    out[0] = demoBar::teamColors[index][0];
    out[1] = demoBar::teamColors[index][1];
    out[2] = demoBar::teamColors[index][2];
    out[3] = alpha;
}

// Where the followed player looks from, and which way. On foot, or in a seat with no weapon of its
// own (a passenger's): the soldier's eyes (demoSoldierView). In a seat with a weapon: that weapon. The player's
// camera (IPlayer::getCamera) is no use here: away from the view it is not kept up to date.
bool sightOrigin(world::IPlayer* player, Vec3& from, Vec3& direction)
{
    world::IObject* const seat = player->getVehicle();
    world::IObject* const own = player->getDefaultVehicle();
    if (!seat)
        return false;
    world::IPlayerControlObject* const seatControl = seat == own ? 0
        : static_cast<world::IPlayerControlObject*>(seat->queryInterface(world::IID_IPlayerControlObject));
    world::IObject* const seatWeapon = seatControl ? seatControl->getActiveWeapon(0) : 0;
    Mat4 view = Mat4::getIdentity();
    if (seatWeapon)
        view = seatWeapon->getAbsoluteTransformation();
    else if (!demoSoldierView(own, view))
        return false;
    from.x = view.m[12];
    from.y = view.m[13];
    from.z = view.m[14];
    direction.x = view.m[8];
    direction.y = view.m[9];
    direction.z = view.m[10];
    return true;
}

// The followed player's line of sight: from his eyes (or his seat's weapon) to the first thing it
// meets other than his own vehicle, or to the limit.
void buildSightLine(world::IPlayer* player)
{
    s_frame.sightLine = false;
    if (!player || !player->getIsAlive())
        return;
    Vec3 from = { 0.0f, 0.0f, 0.0f };
    Vec3 direction = { 0.0f, 0.0f, 0.0f };
    if (!sightOrigin(player, from, direction))
        return;
    const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y
                                   + direction.z * direction.z);
    if (length < 0.0001f)
        return;
    direction.x *= sightLimit / length;
    direction.y *= sightLimit / length;
    direction.z *= sightLimit / length;

    Vec3 to = { from.x + direction.x, from.y + direction.y, from.z + direction.z };
    world::IObject* const vehicle = player->getVehicle();
    world::IObject* const ownRoot = vehicle ? world::getRootParent(vehicle) : 0;
    world::IObject* hitObject = 0;
    Vec3 hitPoint = { 0.0f, 0.0f, 0.0f };
    Vec3 hitNormal = { 0.0f, 0.0f, 0.0f };
    int hitPart = 0;
    world::ProjectileVsTargetPredicator predicator(0x100u, 8u, ownRoot, 0);
    if (world::objectManager
        && world::objectManager->intersectLine(hitObject, hitPoint, hitNormal, hitPart, from, direction,
                                               &predicator, true, false, false, true, 0u))
        to = hitPoint;

    s_frame.sightFrom[0] = from.x;
    s_frame.sightFrom[1] = from.y;
    s_frame.sightFrom[2] = from.z;
    s_frame.sightTo[0] = to.x;
    s_frame.sightTo[1] = to.y;
    s_frame.sightTo[2] = to.z;
    teamColor(player->getTeam(), sightAlpha, s_frame.sightColor);
    s_frame.sightLine = true;
}

// Every living player's soldier, but the one whose eyes the view is.
void listSoldiers(int followedPlayerId, bool firstPerson)
{
    s_frame.soldierCount = 0;
    for (int id = 0; id < 256 && s_frame.soldierCount < DemoOverlayFrame::maxSoldiers; ++id)
    {
        world::IPlayer* const player = world::playerManager->getPlayerFromId(id);
        if (!player || !player->getIsAlive() || (firstPerson && id == followedPlayerId))
            continue;
        world::IObject* const soldier = player->getDefaultVehicle();
        if (!soldier)
            continue;
        s_frame.soldiers[s_frame.soldierCount] = soldier;
        teamColor(player->getTeam(), wallsAlpha, s_frame.soldierColor[s_frame.soldierCount]);
        ++s_frame.soldierCount;
    }
}

// The demo camera calls the overlay through its hook, so that the camera needs nothing of this file.
const bool s_hookInstalled = (demoViewFrameHook = &updateDemoViewerOverlay, true);

} // anonymous namespace

int demoFogLevel() { return s_fogLevel; }
void setDemoFogLevel(int level)
{
    if (level >= 0 && level < demoBar::fogLevels)
        s_fogLevel = level;
}
bool demoSightLine() { return s_sightLine; }
void setDemoSightLine(bool on) { s_sightLine = on; }
bool demoPlayersThroughWalls() { return s_playersThroughWalls; }
void setDemoPlayersThroughWalls(bool on) { s_playersThroughWalls = on; }
bool demoPlayerNames() { return s_playerNames; }
void setDemoPlayerNames(bool on) { s_playerNames = on; }
bool demoHealthBars() { return s_healthBars; }
void setDemoHealthBars(bool on) { s_healthBars = on; }
int demoTagRange() { return s_tagRange; }
void setDemoTagRange(int metres) { s_tagRange = metres > 0 ? metres : 0; }
int demoFirstPersonPlayer() { return s_firstPersonPlayer; }

void updateDemoViewerOverlay(int followedPlayerId, bool firstPerson)
{
    if (!s_overlayRegistered && classManager)
    {
        classManager->registerSimpleSingleton(std::string(BF2_DEMO_VIEWER_OVERLAY_SINGLETON),
                                              static_cast<IDemoViewerOverlay*>(&s_overlay));
        s_overlayRegistered = true;
    }
    keepDemoFog();
    s_firstPersonPlayer = firstPerson ? followedPlayerId : -1;

    world::IPlayer* const followed = followedPlayerId >= 0 && world::playerManager
        ? world::playerManager->getPlayerFromId(followedPlayerId) : 0;
    if (s_sightLine && !firstPerson)
        buildSightLine(followed);
    else
        s_frame.sightLine = false;
    if (s_playersThroughWalls && world::playerManager)
        listSoldiers(followedPlayerId, firstPerson);
    else
        s_frame.soldierCount = 0;
#if !DEDICATED
    s_frame.logDepthFar = openpr::isActive() ? prLogDepthFar : 0.0f;
#else
    s_frame.logDepthFar = 0.0f;
#endif
    s_framePublished = true;
}

} // namespace hfe
} // namespace dice
