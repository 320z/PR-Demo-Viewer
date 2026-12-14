// [CHOSEN] Separate translation unit for engine, demo, variable and game console bindings.
// ModuleBF2 registers and unregisters this list. Binding availability and access levels
// differ between dedicated and client images.

#include "../../Core/ConsoleObjectMacro.h"
#include "../../Core/Ids.h"     // IID_IGame - game.radioMessage's interface query
#include "BF2Engine.h"
#include "Game.h"               // operator>>(istream&, TargetChannel&) - game.radioMessage's converter
#include "../IGameServer.h"     // IGameServer::sayAll/sayTeam - game.sayAll/sayTeam's receiver interface
#include "../IGameClient.h"
#include "../HudInformationLayer.h"   // [CHOSEN, not recovered] demoProgressFractionAtPointer
#include "../DemoRecorder/DemoSpectatorCamera.h"   // [CHOSEN, not recovered] setDemoCameraSmoothing
#include "../DemoRecorder/DemoViewerOverlay.h"     // [CHOSEN, not recovered] the view tools
#include "../Utility/Vars.h"    // vars.set's receiver - Vars::set(std::string, std::string)
#include "../../Scene/Object/PlayerManager.h"   // game.radioMessage's sender - the local human
#if !DEDICATED
#include "BF2ClientSeams.h"     // BF2Render::toggleFullscreen - game.toggleFullscreen's target
#endif
#include <string>

namespace dice {
namespace hfe {

extern BF2Engine* bf2Engine;    // ds:0x8AACBD8 - defined in Core/Globals.cpp

namespace {

// Stands in for the original's file-scope list (ELF 0x8AD45A8). ModuleBF2::init registers it.
const char* const kGameConsoleTag = "hfe.game";

} // namespace

// bf2Engine console defaults and the engine lifecycle commands, registered in both images.
BF2_CONSOLE_OBJECT("bf2Engine", 2, 0)

// hostServer selects server mode and a level (dedicated PE executor 0x412330). The optional second
// argument is the game mode; the one-argument form defaults it to "conquest", as shipped.
namespace {
void engineHostServer(const std::string& level, const std::string& gameMode = "conquest")
{
    ::dice::hfe::bf2Engine->hostServer(level, gameMode);
}
// startGame and shutdownGame take no console arguments (PE executors 0x412140 / 0x4121F0); the
// shipped arms call startGame(false, false) and shutdownGame(true).
void engineStartGame()
{
    ::dice::hfe::bf2Engine->startGame(false, false);
}
void engineShutdownGame()
{
    ::dice::hfe::bf2Engine->shutdownGame(true);
}
} // namespace
BF2_CONSOLE_METHOD_1_2_ACTIVE(hostServer, engineHostServer, ::dice::hfe::bf2Engine != 0,
                              std::string, std::string, kGameConsoleTag)
BF2_CONSOLE_METHOD_0_ACTIVE(startGame, engineStartGame, ::dice::hfe::bf2Engine != 0,
                            kGameConsoleTag)
BF2_CONSOLE_METHOD_0_ACTIVE(shutdownGame, engineShutdownGame, ::dice::hfe::bf2Engine != 0,
                            kGameConsoleTag)

#if !DEDICATED
// playMovie takes a filename and flag. Flag 1 prevents skipping; other flags
// allow it. The binding requires a live engine.
namespace {
void enginePlayMovie(const std::string& name, int flag)
{
    ::dice::hfe::bf2Engine->playMovie(name, flag);      //  tests nothing but the count; the
}                                                       //   null case is isObjectActive's, upstream
} // namespace
BF2_CONSOLE_METHOD_2_ACTIVE(playMovie, enginePlayMovie, ::dice::hfe::bf2Engine != 0, std::string, int, kGameConsoleTag)
#endif

// lockFps belongs to the Vars console namespace.
BF2_CONSOLE_OBJECT("Vars", 2, 0)

// Sets a registered variable from script text. Discards Vars::set's return value,
// as required by the console method's void result metadata.
BF2_CONSOLE_METHOD_2(set, ::dice::hfe::Vars::set, std::string, std::string, kGameConsoleTag)

// Dedicated binding for the frame-rate limiter. Nonpositive writes are ignored.
// [UNRESOLVED] Original registration evidence places this under Game; the current
// Vars placement remains until its dedicated executors are reconciled.
#if DEDICATED
BF2_CONSOLE_PROPERTY(lockFps, int, ::dice::hfe::bf2Engine, setLockFPS, getLockFPS, kGameConsoleTag)
#endif

// Game console methods at access level 2. radioMessage and simulationRate are bound;
// unload remains unregistered.
BF2_CONSOLE_OBJECT("Game", 2, 0)

// game.radioMessage resolves IGame and forwards the local player with the selected channel/message.
// The local player may be null. Empty channel extraction retains the previous value
// in this binding, whereas the retail converter resets it to TCGlobal.
namespace {
IGame* queryGame()                                      //  [CHOSEN] name
{
    return ::dice::hfe::game
        ? static_cast<IGame*>(::dice::hfe::game->queryInterface(IID_IGame)) : 0;
}

void gameRadioMessage(TargetChannel channel, std::string message)  //  [CHOSEN] name
{
    if (queryGame())
        queryGame()->radioMessage(channel, message,
                                  world::playerManager->getLocalHumanPlayer(), 0, true, false);
}
} // namespace
BF2_CONSOLE_METHOD_2_STATIC_ACTIVE(radioMessage, gameRadioMessage, true, TargetChannel, std::string, kGameConsoleTag)

// Reads or writes the active game's simulation rate. Server writes have no effect;
// client writes apply during demo playback. Availability requires a valid game interface.
namespace {
void gameSetSimulationRate(int rate)                    //  / PE 434AE6 SET arm [CHOSEN] name
{
    queryGame()->setSimulationRate(rate);
}
} // namespace
BF2_CONSOLE_PROPERTY_FN(simulationRate, int, queryGame() != 0, queryGame()->getSimulationRate(),
                        gameSetSimulationRate, kGameConsoleTag)

// game.sayAll / game.sayTeam are file-static methods on the access-level-1 Game object (dedicated
// PE defaults 0x759920, ctors 0x410E60 / 0x411040, vtable off_785128 / off_7851B8). The shared
// gate 0x411170 requires IGameServer from the game interface; the executors (0x410F50 / 0x4111A0)
// re-resolve it and call the interface's sayAll / sayTeam, discarding the bool result.
BF2_CONSOLE_OBJECT("Game", 1, 0)
namespace {
IGameServer* queryGameServer()                          //  [CHOSEN] name
{
    return ::dice::hfe::game
        ? static_cast<IGameServer*>(::dice::hfe::game->queryInterface(IID_IGameServer)) : 0;
}

void gameSayAll(const std::string& text) { queryGameServer()->sayAll(text); }
void gameSayTeam(int team, const std::string& text) { queryGameServer()->sayTeam(team, text); }
} // namespace
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(sayAll, gameSayAll, queryGameServer() != 0,
                                   std::string, kGameConsoleTag)
BF2_CONSOLE_METHOD_2_STATIC_ACTIVE(sayTeam, gameSayTeam, queryGameServer() != 0,
                                   int, std::string, kGameConsoleTag)

#if !DEDICATED
// Client Game properties at access level 1. [UNRESOLVED] Dedicated registration
// of these properties remains split pending executor verification; sayAll/sayTeam
// remain unbound.
BF2_CONSOLE_OBJECT("Game", 1, 0)

// game.lockFps - PE ctor 0x434E10: the ELF's vars.lockFps property (above), under the client's name.
BF2_CONSOLE_PROPERTY(lockFps, int, ::dice::hfe::bf2Engine, setLockFPS, getLockFPS, kGameConsoleTag)

// Controls the Alt+Enter gate, initially disabled. Requires a live engine.
BF2_CONSOLE_PROPERTY(allowToggleFullscreen, bool, ::dice::hfe::bf2Engine, setAllowToggleFullscreen,
                     getAllowToggleFullscreen, kGameConsoleTag)

// game.toggleFullscreen - PE ctor 0x435015: type 0, argc 0, "void", static. isObjectActive 0x435067
// `bf2Engine->bf2Render != 0` - bf2Engine itself NOT tested; executor 0x435076: argc must be 0,
// hasReturnValue cleared, then bf2Engine->bf2Render (+0x18, NOT the g_bf2Render global) vslot +0x20
// toggleFullscreen, its result discarded (0x435090).
namespace {
void gameToggleFullscreen()
{
    ::dice::hfe::bf2Engine->getBF2Render()->toggleFullscreen();
}
} // namespace
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleFullscreen, gameToggleFullscreen,
                                   ::dice::hfe::bf2Engine->getBF2Render() != 0, kGameConsoleTag)
#endif

#if 0 // [RETIRE-WHEN: demo recording feature is implemented]
// demo.recordDemo / demo.stopRecording - dedicated PE defaults 0x759A2E ("demo", access 1,
// category 0); ctors 0x411970 / 0x411B40 (vtable off_785498 / off_785528), both file-static and
// returning "void". The shared gate 0x4113C0 is `dword_837F9C != 0` (bf2Engine); executors
// 0x411A60 / 0x411BD0 call BF2Engine::recordDemo / stopRecording (PE 0x402A50 / 0x4026F0).
BF2_CONSOLE_OBJECT("Demo", 1, 0)
namespace {
void demoRecord(const std::string& name) { ::dice::hfe::bf2Engine->recordDemo(name); }
void demoStopRecording() { ::dice::hfe::bf2Engine->stopRecording(); }
} // namespace
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(recordDemo, demoRecord, ::dice::hfe::bf2Engine != 0,
                                   std::string, kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(stopRecording, demoStopRecording, ::dice::hfe::bf2Engine != 0,
                                   kGameConsoleTag)
#endif

// Demo playback commands, run by the HUD's demo radio menus.
BF2_CONSOLE_OBJECT("Demo", 1, 0)
namespace {
void demoShutdown() { ::dice::hfe::bf2Engine->shutdownDemo(); }
} // namespace
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(shutdownDemo, demoShutdown, ::dice::hfe::bf2Engine != 0,
                                   kGameConsoleTag)

// The executors do not null-test the client, as shipped.
BF2_CONSOLE_OBJECT("Demo", 2, 0)
namespace {
IGameClient* queryGameClient()                          // [CHOSEN] name
{
    return ::dice::hfe::game
        ? static_cast<IGameClient*>(::dice::hfe::game->queryInterface(IID_IGameClient)) : 0;
}

void demoRestart() { queryGameClient()->restartDemo(); }
void demoTogglePlayer(bool next) { queryGameClient()->selectDemoPlayer(next); }
void demoToggleCamera() { queryGameClient()->nextDemoCamera(); }
void demoTogglePauseOrPlay() { queryGameClient()->togglePause(); }
// [CHOSEN, not recovered] OpenBF2 addition: demo.seekDemo <seconds from the demo start>.
void demoSeek(float seconds) { queryGameClient()->seekDemo(seconds); }
// [CHOSEN, not recovered] OpenBF2 addition: demo.seekDemoRelative <seconds>, e.g. 10 or -10 - a
// seek from the playing position, or from the pending target while a seek runs, so repeated
// presses add up.
void demoSeekRelative(float seconds)
{
    IGameClient* const client = queryGameClient();
    int elapsed = 0;
    int total = 0;
    int target = 0;
    if (!client->getDemoPlaybackPosition(&elapsed, &total))
        return;
    if (client->getDemoSeekTarget(&target))
        elapsed = target;
    client->seekDemo(static_cast<float>(elapsed) / 30.0f + seconds);
}
#if !DEDICATED
// [CHOSEN, not recovered] OpenBF2 addition: demo.setDemoSpeed <percent>, the progress bar's speed
// buttons. A paused demo keeps its pause and plays at that speed once resumed.
void demoSetSpeed(int percent)
{
    if (percent <= 0)
        return;
    if (::dice::hfe::game->getSimulationRate() == 0)
        setDemoPlaybackSpeed(percent);
    else
        ::dice::hfe::game->setSimulationRate(percent);
}
// [CHOSEN, not recovered] OpenBF2 addition: demo.seekDemoToPointer, the progress bar's click
// action - seeks to the bar position under the HUD pointer.
void demoSeekToPointer()
{
    IGameClient* const client = queryGameClient();
    int elapsed = 0;
    int total = 0;
    float fraction = 0.0f;
    if (!client->getDemoPlaybackPosition(&elapsed, &total) || total <= 0)
        return;
    // Over a marker: a little before it (HudInformationLayer::demoMarkerSeekTick).
    const int markerTick = g_hudInformationLayer
        ? static_cast<HudInformationLayer*>(g_hudInformationLayer)->demoMarkerSeekTick() : -1;
    if (markerTick >= 0)
        client->seekDemo(static_cast<float>(markerTick) / 30.0f);
    else if (demoProgressFractionAtPointer(&fraction))
        client->seekDemo(fraction * static_cast<float>(total) / 30.0f);
}
// [CHOSEN, not recovered] OpenBF2 additions, the progress bar's buttons:
// demo.setCameraSmoothing <0..3>, the cinematic camera (0 = off); demo.toggleCinematicView, the
// view with no message texts on screen (chat, kill and server messages).
void demoSetCameraSmoothing(int level) { setDemoCameraSmoothing(level); }
void demoToggleCinematicView() { setDemoCinematicView(!demoCinematicView()); }
// demo.toggleCameraRoll: the free camera's roll mode (A and D roll instead of moving sideways).
void demoToggleCameraRoll() { setDemoCameraRollMode(!demoCameraRollMode()); }
// demo.toggleCameraLock: the third-person view turns with the followed player's aim or vehicle.
void demoToggleCameraLock() { setDemoCameraLock(!demoCameraLock()); }
// demo.setLockPart <0..3>: what of the followed player the lock holds to, Auto (0) or, in a vehicle, the
// vehicle, its turret or its gun's muzzle, and on foot his head, his torso or his weapon;
// demo.toggleLockPartMenu: the bar's list of them.
void demoSetLockPart(int part)
{
    setDemoLockPart(part);
    if (g_hudInformationLayer)
        static_cast<HudInformationLayer*>(g_hudInformationLayer)->closeDemoLockPartMenu();
}
void demoToggleLockPartMenu()
{
    if (g_hudInformationLayer)
        static_cast<HudInformationLayer*>(g_hudInformationLayer)->toggleDemoLockPartMenu();
}
// demo.setPlayerFlight <0..3>: the view cuts to the player it changes to (0), jumps over to him (1), goes
// straight there (2), or up over the map and down again (3); demo.togglePlayerFlightMenu: the bar's list
// of them; demo.followPlayer <id>: what a click on the scoreboard does.
void demoSetPlayerFlight(int flight)
{
    setDemoPlayerFlight(flight);
    if (g_hudInformationLayer)
        static_cast<HudInformationLayer*>(g_hudInformationLayer)->closeDemoFlightMenu();
}
void demoTogglePlayerFlightMenu()
{
    if (g_hudInformationLayer)
        static_cast<HudInformationLayer*>(g_hudInformationLayer)->toggleDemoFlightMenu();
}
void demoFollowPlayer(int playerId) { queryGameClient()->followDemoPlayer(playerId); }
// demo.setFov <5..160>: the field of view, 90 = each view's own. demo.setFovToPointer is the slider's
// click; the slider follows the pointer by itself (HudInformationLayer::updateDemoFov), and its button
// only keeps the click from reaching anything else.
void demoSetFov(float degrees) { setDemoFieldOfView(degrees); }
void demoSetFovToPointer() {}
// demo.setFogLevel <0..3>: the map's own fog (0), thinner and farther (1, 2), none (3);
// demo.toggleSightLine: the followed player's line of sight; demo.togglePlayersThroughWalls: the
// soldiers drawn through walls in their team's colour (DemoRecorder/DemoViewerOverlay.h).
void demoSetFogLevel(int level) { setDemoFogLevel(level); }
void demoToggleSightLine() { setDemoSightLine(!demoSightLine()); }
void demoTogglePlayersThroughWalls() { setDemoPlayersThroughWalls(!demoPlayersThroughWalls()); }
// demo.togglePlayerNames and demo.toggleHealthBars: the players' names, and the health of the players and the
// vehicles, over them; demo.setTagRange <metres>:
// how far from the camera both show, 0 = no limit. demo.setTagRangeToPointer is that slider's click, as
// demo.setFovToPointer.
void demoTogglePlayerNames() { setDemoPlayerNames(!demoPlayerNames()); }
void demoToggleHealthBars() { setDemoHealthBars(!demoHealthBars()); }
void demoSetTagRange(int metres) { setDemoTagRange(metres); }
void demoSetTagRangeToPointer() {}
#endif
} // namespace
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(restartDemo, demoRestart, queryGameClient() != 0, kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(togglePlayerDemo, demoTogglePlayer, queryGameClient() != 0, bool,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleCameraDemo, demoToggleCamera, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleDemoPauseOrPlay, demoTogglePauseOrPlay, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(seekDemo, demoSeek, queryGameClient() != 0, float, kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(seekDemoRelative, demoSeekRelative, queryGameClient() != 0, float,
                                   kGameConsoleTag)
#if !DEDICATED
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(seekDemoToPointer, demoSeekToPointer, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(setDemoSpeed, demoSetSpeed, queryGameClient() != 0, int,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(setCameraSmoothing, demoSetCameraSmoothing, queryGameClient() != 0,
                                   int, kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleCinematicView, demoToggleCinematicView, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleCameraRoll, demoToggleCameraRoll, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleCameraLock, demoToggleCameraLock, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(setLockPart, demoSetLockPart, queryGameClient() != 0, int,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleLockPartMenu, demoToggleLockPartMenu, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(setPlayerFlight, demoSetPlayerFlight, queryGameClient() != 0, int,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(togglePlayerFlightMenu, demoTogglePlayerFlightMenu, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(followPlayer, demoFollowPlayer, queryGameClient() != 0, int,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(setFov, demoSetFov, queryGameClient() != 0, float, kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(setFovToPointer, demoSetFovToPointer, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(setFogLevel, demoSetFogLevel, queryGameClient() != 0, int,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleSightLine, demoToggleSightLine, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(togglePlayersThroughWalls, demoTogglePlayersThroughWalls,
                                   queryGameClient() != 0, kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(togglePlayerNames, demoTogglePlayerNames, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(toggleHealthBars, demoToggleHealthBars, queryGameClient() != 0,
                                   kGameConsoleTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(setTagRange, demoSetTagRange, queryGameClient() != 0, int, kGameConsoleTag)
BF2_CONSOLE_METHOD_0_STATIC_ACTIVE(setTagRangeToPointer, demoSetTagRangeToPointer, queryGameClient() != 0,
                                   kGameConsoleTag)
#endif

// Handed to the console registry by ModuleBF2::init, the way the original registers 0x8AD45A8.
ConsoleObjectList& gameConsoleObjects()
{
    return consoleBindingList(kGameConsoleTag);
}

} // namespace hfe
} // namespace dice
