// Demo playback spectator camera. Path attested by the ELF's translation-unit initializer; offsets
// are the ELF's. [PLATFORM] BF2.exe aligns the double at +0x74, so its members from there on sit
// 4 bytes later (0xA8 bytes instead of 0xA4).
// [FRONTIER] Camera-track (.bf2cam) recording and playback.

#ifndef GAME_DEMORECORDER_DEMOSPECTATORCAMERA_H
#define GAME_DEMORECORDER_DEMOSPECTATORCAMERA_H

#include "../../Core/WeakPtr.h"
#include "../../IO/Input/Input.h"
#include "../../Math/Mat4.h"

namespace dice {
namespace hfe {

namespace io { class IStream; class PlayerInput; }
namespace world { class FreeCamera; class IObjectTemplate; class IObject; class IPlayer; }

class DemoRecorder;

// One camera-track sample. [INFERRED] placement in this translation unit and field names.
struct CameraUpdate
{
    CameraUpdate();

    /* +0x00 */ int   mode;
    /* +0x04 */ int   tick;
    /* +0x08 */ int   playerId;
    /* +0x0C */ float followYaw;
    /* +0x10 */ float followPitch;
    /* +0x14 */ float followDistance;
    /* +0x18 */ float followHeight;
    /* +0x1C */ float rotation[4];
    /* +0x2C */ float position[3];
};

class DemoSpectatorCamera
{
public:
    // [INFERRED] enumerator names.
    enum Mode
    {
        Mode_FreeCamera = 0,
        Mode_FollowPlayer = 1,
        Mode_FirstPerson = 2      // [CHOSEN, not recovered] OpenBF2: the followed player's own view
    };

    explicit DemoSpectatorCamera(DemoRecorder* recorder);
    ~DemoSpectatorCamera();

    void setPlaybackMode(bool playback);
    void setPlaybackStream(io::IStream* stream);
    bool getEOF() const;
    void setRecordStream(io::IStream* stream);

    // Resets the id to -1 when it no longer resolves.
    world::IPlayer* getCurrentPlayer();
    int  getCurrentDemoPlayerId();
    bool getIsFreeFlying();

    // The first call only arms the controls.
    // [CHOSEN, not recovered] lookStep: the factor of the mouse axes, which carry the sample's whole
    // movement (Demo::handlePlayerInput); deltaTime is the sample's duration, for the keys.
    void handlePlayerInput(const io::PlayerInput& input, float deltaTime, float lookStep);
    bool nextCamera();
    bool nextPlayer();
    bool previousPlayer();
    // [CHOSEN, not recovered] OpenBF2 addition: follows this player, dead or alive, keeping the first
    // person (demo.followPlayer, the scoreboard's click). False when there is no such player.
    bool followPlayer(int playerId);

    // Either pointer may be null; the fov is always 1.
    void getPlaybackMatrixAndFOV(Mat4* out, float* fov, float interpolation);
    void updateTicks(int ticks);
    void demoVisualUpdate(float time);

    static Mode intToMode(int value);

private:
    // True once per press.
    static bool checkSingleKey(const io::PlayerInput& input, io::PlayerInputMap key, bool& latch);
    void updateSpectateTarget(int direction);
    bool ensureCamerasCreated();
    world::FreeCamera* getFreeCamera();               // [INFERRED] return type
    void setMode(Mode mode);
    void nextMode();
    void handleFollowInput(const io::PlayerInput& input, float deltaTime, float lookStep);
    void updateLookAtMatrix();
    void updateFirstPersonMatrix();                   // [CHOSEN, not recovered]
    void leaveFirstPersonCockpit();                   // [CHOSEN, not recovered]
    void calcCameraFromUpdates(float interpolation);  // [FRONTIER]

public:
    // [INFERRED] member names; [UNRESOLVED] marks the fields no recovered body explains.
    /* +0x00 */ DemoRecorder*           m_recorder;
    /* +0x04 */ bool*                   m_keyLatches;      // ::operator new / ::operator delete
    /* +0x08 */ int                     m_currentPlayerId; // -1 = none
    /* +0x0C */ WeakPtr<world::IObject> m_freeCamera;      // destroyed by the destructor
    /* +0x10 */ int                     m_mode;
    /* +0x14 */ bool                    m_playbackMode;
    /* +0x15 */ bool                    m_endOfTrack;
    /* +0x18 */ Mat4                    m_transform;
    /* +0x58 */ float                   m_yaw;
    /* +0x5C */ float                   m_pitch;
    /* +0x60 */ float                   m_float60;         // [UNRESOLVED]
    /* +0x64 */ int                     m_updateCount;
    /* +0x68 */ CameraUpdate*           m_updates;
    /* +0x6C */ io::IStream*            m_playbackStream;  // not owned
    /* +0x70 */ io::IStream*            m_recordStream;    // not owned
    /* +0x74 */ double                  m_lastUpdateTime;
    /* +0x7C */ CameraUpdate*           m_currentUpdate;
    /* +0x80 */ int                     m_lastTicks;
    /* +0x84 */ int                     m_dword84;         // [UNRESOLVED]
    /* +0x88 */ int                     m_dword88;         // [UNRESOLVED]
    /* +0x8C */ int                     m_dword8C;         // [UNRESOLVED]
    /* +0x90 */ float                   m_followDistance;
    /* +0x94 */ float                   m_followHeight;
    /* +0x98 */ bool                    m_inputArmed;
    /* +0x99 */ bool                    m_byte99;          // [UNRESOLVED]
    /* +0x9C */ int                     m_trackTimeOffset;
    /* +0xA0 */ float                   m_visualTime;

    // [CHOSEN, not recovered] OpenBF2 additions after the shipped record, for demo seeking: a
    // rewind resets the world, which destroys the players and the free camera. holdViewForSeek, as a
    // seek is asked for, keeps the followed player, the mode and the view's place, and the view then
    // stands still, its framing untouched by the players' passing states; saveViewForSeek does the
    // same at a rewind; restoreViewAfterSeek puts them back once the seek reaches its target. A
    // player who is not there then leaves the view where it was.
    void holdViewForSeek();
    bool viewHeldForSeek() const;
    void saveViewForSeek();
    // [CHOSEN, not recovered] The player seen in first person, or -1: Player::hasFirstPersonView
    // and the soldier treat that player like the local one, for drawing and animation only.
    int getFirstPersonPlayerId();
    void restoreViewAfterSeek();
    bool m_seekViewSaved;
    bool m_seekSavedHasTransform;
    int  m_seekSavedPlayerId;
    int  m_seekSavedMode;
    Mat4 m_seekSavedTransform;
    // [CHOSEN, not recovered] the first-person view has sent the shown player's vehicle camera
    // the enter message (2), which switches the vehicle to its cockpit geometry.
    bool m_cockpitEntered;
    // [CHOSEN, not recovered] the exact time of the last first-person view: the shown player's
    // chase views smooth over the time between views, the way the local player's camera is asked
    // once per frame with the frame time.
    double m_firstPersonClock;
    // [CHOSEN, not recovered] the player last shown in first person (-1 for none): a change is
    // applied at once to both soldiers and to the renderer's view player, since a paused demo
    // runs no tick that would.
    int m_shownFirstPersonId;
    void syncFirstPersonView();

    // [CHOSEN, not recovered] OpenBF2 addition: the cinematic camera. In a
    // demo the free camera is driven here instead of by FreeCamera::handlePlayerInput, with the
    // same moves; at a smoothing level above 0 (demoCameraSmoothing) its turn rates and speeds
    // ease toward what the mouse and keys ask, so it starts, stops and turns smoothly and any
    // number of turns stays exact. In the roll mode (demoCameraRollMode) A and D roll it about
    // its own forward axis instead of moving sideways, and it keeps that roll; the normal mode
    // keeps it level, as the shipped free camera does. The follow view eases its orbit (angles,
    // distance, height) the same way; the first-person view stays the player's own.
    void driveFreeCamera(const io::PlayerInput& input, float deltaTime, float lookStep);
    void stopFreeCamera();
    float  m_freeTurn[3];         // eased turn rates, degrees per second: yaw, pitch, roll
    float  m_freeMove[3];         // eased speeds, metres per second: right, forward, up
    bool   m_freeFast;            // the fast speed holds while flying forward, as shipped
    float  m_smoothStep;          // wall-clock seconds since the previous view, capped
    double m_smoothClock;         // -1 before the first view
    int    m_smoothMode;          // the mode the smoothed state belongs to, -1 for none
    bool   m_smoothOrbitValid;
    float  m_smoothOrbitYaw;      // degrees, as m_yaw / m_pitch
    float  m_smoothOrbitPitch;
    float  m_smoothDistance;
    float  m_smoothHeight;
    float  m_smoothShiftX;
    float  m_smoothShiftZ;
    // [CHOSEN, not recovered] OpenBF2 addition: the third-person view orbits a point that W/S (up and
    // down) and A/D (sideways) move off the followed player: this far in the world, with
    // m_followHeight. Third person from the free camera starts centred again.
    float  m_followShiftX;
    float  m_followShiftZ;

    // [CHOSEN, not recovered] OpenBF2 addition: in the free camera, the next-player key (Space)
    // follows the player in the middle of the view, or near it, in third person: the nearer he is, the
    // further off the middle he may be (the focus... constants). With nobody there it takes the next
    // player as before. The follow view starts on the camera's side of that player, and the camera flies
    // there from where it was: m_focusFrom eased into the follow view over m_focusSeconds of wall-clock
    // time. The player-in-view key does the same from any view; following a player, it takes another.
    bool focusPlayerInView();
    void goToMode(Mode mode);                    // [CHOSEN, not recovered] the keys of the views
    void recenterFollowView();                   // [CHOSEN, not recovered] the recentre key
    void applyFocusTransition(double now);
    bool   m_focusActive;
    double m_focusStart;
    float  m_focusSeconds;
    Mat4   m_focusFrom;

    // [CHOSEN, not recovered] OpenBF2 addition: the same flight from one followed player to the next
    // (Space, the scoreboard, the list of players), as demoPlayerFlight says; off, the view cuts. A jump
    // rises on the way (m_focusLift metres at its middle); it and the straight one stay above the ground. Into a first-person view it
    // shows the world from outside, the players in third person, until it arrives
    // (inFirstPerson). A followed player who has no place in the world yet (dead since he joined)
    // leaves the view where it is until he has one (m_awaitingPlace).
    void easeHeldKeys(double now);
    bool switchPlayer(int direction);
    void flyToCurrentPlayer(const Mat4& from, int leftPlayerId = -1);
    bool inFirstPerson() const;
    bool hasPlace(world::IPlayer* player);
    bool awaitPlace(world::IPlayer* player);
    float  m_focusLift;
    bool   m_awaitingPlace;

    // [CHOSEN, not recovered] OpenBF2 addition: the overhead flight between players, in the manner of the character switch in the GTA games. The view rises over the player it
    // leaves until it looks straight down on him, climbs in jumps with a rest at each height, crosses
    // the map, comes down the same way over the next one and drops into his view. The farther the two
    // are apart the higher it goes, within what the map's view distance and fog leave to see. One that
    // starts up there - another player is asked for on the way - goes on from that height.
    void startOverheadFlight(const Mat4& from, int leftPlayerId, float distance);
    void overheadView(float across, float height, Mat4& out);
    int    m_flight;              // demoBar::Flight of the one under way; off for the rest of them
    float  m_overheadStart[3];    // the place it leaves
    float  m_overheadHeading;     // radians, the screen's up over that place
    float  m_overheadFrom;        // the height it starts at when it starts up there, else 0
    float  m_overheadScale;       // of the heights
    int    m_overheadTop;         // the highest of them it goes to
    float  m_overheadPan;         // seconds across

    // [CHOSEN, not recovered] OpenBF2 addition: the third-person view locked to what it follows
    // (demoCameraLock). The orbit's angles then count from the axes of the followed thing - a
    // soldier's look, or in a vehicle the seat's turret weapon, or the vehicle when the seat has
    // none - so the view turns with it, and the orbit is about a point fixed to it that W/S (up and
    // down) and A/D (sideways) move. The point follows exactly; the axes are eased at a smoothing level
    // above 0. Where the axes change under the view (another weapon of the same seat), m_lockAdjust
    // takes up the difference, so the view does not move.
    // The view tilts with those axes, or, with the roll button off, keeps a level horizon: it then
    // follows the heading, and the elevation of a soldier's or a turret's aim (m_lockAim), and never
    // rolls. turnLockTilt goes between the two with the view in place.
    // Which part of the player it is comes from lockedOn, with the part's axes and origin: a soldier's
    // head, torso and weapon keep his aim's axes, and their own sway while he walks is taken out.
    struct LockedOn
    {
        world::IObject* source;                       // the object the axes come from
        Mat4 frame;
        bool onFoot;
        bool aims;                                    // the axes are an aim's, not a vehicle's
        int  part;                                    // demoBar::LockPart, after what the vehicle has
    };
    void lockedOn(world::IPlayer* player, world::IObject* root, LockedOn& on);
    void refreshLockParts(double now);
    bool updateLockedMatrix(world::IPlayer* player, world::IObject* root);
    void leaveCameraLock(world::IPlayer* player, world::IObject* root);
    void turnLockTilt();
    void startShortFlight();
    bool easeFollowOrbit();
    bool  m_lockApplied;                              // m_yaw and m_pitch count from the lock's axes
    bool  m_lockOnFoot;
    int   m_lockPart;                                 // demoBar::LockPart
    int   m_bodyPart;                                 // the soldier's part m_bodyPoint is of, 0 for none
    int   m_bodyPlayerId;
    Vec3  m_bodyPoint;                                // from his origin in his axes, eased
    int   m_lockPlayerId;
    const world::IObjectTemplate* m_lockTemplate;     // the root's; only compared
    WeakPtr<world::IObject> m_lockSource;             // the object the axes come from
    const world::IObjectTemplate* m_lockSourceTemplate;
    Mat4  m_lockAdjust;                               // the lock's axes in the source's
    Mat4  m_lockFrame;                                // the lock's axes and origin, last seen alive
    Mat4  m_lockAxes;                                 // the axes, eased
    float m_lockPoint[3];                             // in the lock's axes, from its origin
    float m_lockPointEased[3];
    Mat4  m_lockSourceFrame;                          // the followed thing's own axes, last seen alive
    bool  m_lockTilt;
    bool  m_lockAims;                                 // the axes are an aim's, not a vehicle's
    float m_lockAim;                                  // degrees up; 0 while the view tilts
    float m_lockAimEased;

private:
    DemoSpectatorCamera(const DemoSpectatorCamera&);       // not in the binary; not generated
    DemoSpectatorCamera& operator=(const DemoSpectatorCamera&);
};

// [CHOSEN, not recovered] The cinematic camera's smoothing level, 0 (off) to 3: demo.setCameraSmoothing
// and the progress bar's buttons set it.
int  demoCameraSmoothing();
void setDemoCameraSmoothing(int level);
// [CHOSEN, not recovered] Called each drawn frame of demo playback with the followed player (-1 for
// none) and whether the view is that player's own. The client's demo viewer overlay installs it
// (DemoViewerOverlay.cpp); where that file is not linked in, it stays null.
typedef void (*DemoViewFrameHook)(int followedPlayerId, bool firstPerson);
extern DemoViewFrameHook demoViewFrameHook;
// [CHOSEN, not recovered] The free camera's roll mode (A and D roll instead of moving sideways):
// demo.toggleCameraRoll and the progress bar's button switch it. While the camera lock is on, outside
// the free camera, both switch the locked view's tilt instead: on, it tilts with what it follows (each
// time the lock goes on); off, its horizon stays level. Each keeps its own state.
bool demoCameraRollMode();
void setDemoCameraRollMode(bool on);
// [CHOSEN, not recovered] The third-person view locked to what it follows: demo.toggleCameraLock, the
// lock key (E by default, DemoViewerKeys.h) in that view and the progress bar's button switch it.
bool demoCameraLock();
// [CHOSEN, not recovered] How the view gets to the player it changes to (demoBar::Flight): 0, off, a cut,
// as at the start; 1, a jump over what stands between; 2, straight there; 3, up over the map and down
// again, as the GTA games change characters. demo.setPlayerFlight and the progress bar's box set it.
int  demoPlayerFlight();
void setDemoPlayerFlight(int flight);
// [CHOSEN, not recovered] The field-of-view and distance keys held now (the arrows by default): wider, 1 widens the field of view and -1 narrows it;
// nearer, 1 takes the third-person view nearer and -1 farther. The keys are read with the simulation's
// ticks; the two move with each drawn view, picking up speed and losing it again (easeHeldKeys).
void holdDemoViewKeys(int wider, int nearer);
// [CHOSEN, not recovered] The demo's field of view, in the degrees of DemoConfig::renderFieldOfView,
// from demoBar::fovMin to fovMax; at fovOriginal every view keeps its own. The scale applies to each
// view's own field of view, so a followed player's zoom still zooms. demo.setFov and the progress
// bar's slider set it.
float demoFieldOfView();
void setDemoFieldOfView(float degrees);
float demoFieldOfViewScale();
void setDemoCameraLock(bool on);
// [CHOSEN, not recovered] The part of the followed player the lock holds the view to (demoBar::LockPart):
// one choice for a player on foot (Auto, his aim from his eyes; head; torso; weapon) and one for a player
// in a vehicle (Auto, his seat's turning weapon or else the vehicle; vehicle; turret; muzzle). Choosing a
// part turns the lock on and takes the view to it. Where the vehicle has no such part the lock does as Auto
// does. demo.setLockPart and the progress bar's box set the choice for how the player is now.
bool demoLockOnFoot();
int  demoLockPart();
bool demoLockPartHere(int part);               // the followed player has it
void setDemoLockPart(int part);
// [CHOSEN, not recovered] A soldier's eyes: his own camera, carried by him. Every tick turns it by his look
// angles (SoldierNetworkable::setSoldierStateHACK) and BF2FrameInterpolator eases it between ticks; turning it
// again here would put the tick's angles back, in his arms and weapon too. False when the object is no soldier
// or has no camera.
bool demoSoldierView(world::IObject* soldier, Mat4& view);

} // namespace hfe
} // namespace dice

#endif // GAME_DEMORECORDER_DEMOSPECTATORCAMERA_H
