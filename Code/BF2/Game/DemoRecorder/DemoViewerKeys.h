// [CHOSEN, not recovered] OpenBF2's demo viewer: its own keys. Each of the viewer's actions has up to two
// binds, each a key, a mouse button or a turn of the mouse wheel, with or without Shift, Ctrl and Alt held.
// The program that opens the demo names a file of them with OPENBF2_KEYS (its lines: DemoViewerKeys.cpp);
// without one, and for an action it leaves out, the defaults, which are PR's own keys for these actions.
//
// They are read from the keyboard and the mouse themselves, not through the player's control maps: those
// have other uses for the same keys, and one key per action. Of two binds on the same key or button, the
// one with more of its modifiers held wins: holding Shift, Shift+Space takes the place of Space. Nothing is
// read while the console or the chat is open, nor the mouse while the bar is (setDemoKeysBarOpen).
#ifndef GAME_DEMORECORDER_DEMOVIEWERKEYS_H
#define GAME_DEMORECORDER_DEMOVIEWERKEYS_H

#include <string>
#include <vector>

namespace dice {
namespace hfe {

// The file names them as demoKeyIds in DemoViewerKeys.cpp does, in this order.
enum DemoKey
{
    // the camera
    DemoKey_NextCamera, DemoKey_FreeCamera, DemoKey_ThirdPerson, DemoKey_FirstPerson,
    DemoKey_NextPlayer, DemoKey_PreviousPlayer, DemoKey_PlayerInView,
    DemoKey_CameraLock, DemoKey_LockPart, DemoKey_Recenter,
    DemoKey_Forward, DemoKey_Back, DemoKey_Left, DemoKey_Right, DemoKey_Up, DemoKey_Down,
    DemoKey_Slow, DemoKey_Fast, DemoKey_Closer, DemoKey_Farther,
    DemoKey_FovNarrower, DemoKey_FovWider, DemoKey_FovOriginal, DemoKey_Smoothing, DemoKey_Flight,
    // the playback
    DemoKey_Pause, DemoKey_Back10, DemoKey_Forward10, DemoKey_Restart, DemoKey_Faster, DemoKey_Slower,
    // the view
    DemoKey_Walls, DemoKey_Names, DemoKey_Health, DemoKey_SightLine, DemoKey_Roll, DemoKey_Cinema,
    DemoKey_LessFog, DemoKey_MoreFog, DemoKey_TagsNearer, DemoKey_TagsFarther,
    demoKeyCount
};

// A key or a mouse button of it is down. Its wheel binds are not held: see demoKeyTurned.
bool demoKeyHeld(DemoKey key);
// The wheel turned this frame the way one of its binds says.
bool demoKeyTurned(DemoKey key);
// Held or turned now, and not at the call for it before: once a press.
bool demoKeyPressed(DemoKey key);
// Pressed again within a fifth of a second of the press before, and held since. now: seconds.
bool demoKeyTappedTwice(DemoKey key, double now);
// What its binds are called, in the viewer's language; empty when it has none.
std::vector<std::wstring> demoKeyNames(DemoKey key);
// The progress bar is open (HudInformationLayer): the mouse is the pointer's, and its binds rest.
void setDemoKeysBarOpen(bool open);
// How much the faster and slower keys change the speed, in percent (the file's speedStep, in x).
int demoKeySpeedStep();
// The game's own keys the file changes (its bar, scoreboard, bigMap and mapZoom: PR's commo rose, scoreboard,
// big map and minimap zoom) put in PR's defaultGameControlMap, and its mouseSensitivity in the infantry's
// control maps, the ones a demo reads the mouse through. Run once PR's Settings/Controls.con has made the
// maps, and not with the PR profile's own controls; false when the file changes none of them.
bool applyDemoGameControls();

} // namespace hfe
} // namespace dice

#endif // GAME_DEMORECORDER_DEMOVIEWERKEYS_H
