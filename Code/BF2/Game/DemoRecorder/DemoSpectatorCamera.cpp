// Demo playback spectator camera, recovered from the symbolized dedicated ELF.

#include "DemoSpectatorCamera.h"

#include "DemoRecorder.h"
#include "../DemoProgressBarLayout.h"     // [CHOSEN, not recovered] the fov slider's range
#include "../IGame.h"
#include "../SingletonServer.h"
#include "../Objects/IObject.h"
#include "../Objects/IObjectTemplate.h"
#include "../Objects/IPlayer.h"
#include "../Objects/ICameraObject.h"     // [CHOSEN, not recovered] the first-person view
#include "../Objects/Base/FreeCamera.h"
#include "../Objects/Game/Soldier.h"        // [CHOSEN, not recovered] refreshDemoView
#include "../Objects/Weapons/GenericFireArm.h"   // [CHOSEN, not recovered] refreshZoomForDemoView
#include "../../Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "../Utility/Vars.h"
#include "../../Physics/HeightmapCluster.h"   // [CHOSEN, not recovered] the driven free camera's ground
#include "../../Core/Ids.h"
#include "../../Core/System.h"              // [CHOSEN, not recovered] the first-person view's clock
#include "../../IO/Console/Console.h"
#include "../../IO/Input/PlayerInput.h"
#include "../../Scene/Object/PlayerManager.h"
#include "../../Scene/Object/ObjectTypes/Base/ObjectTemplateManager.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

namespace dice {
namespace hfe {

// [CHOSEN, not recovered] Game/Objects/Game/PlayerControlObject.cpp: puts the sound listener back
// outside the vehicle the first-person view leaves, or inside the seat it takes.
namespace world { void resetDemoListenerEnvironment(); void applyDemoListenerEnvironment(IObject* seat); }
// Core/Globals.cpp, as FreeCamera.cpp declares it.
namespace world { extern IBase* heightmapCluster; }

namespace {

float* g_freeCamSpeed      = Vars::getFloat("demo-fspeed", 100.0f);
int*   g_useOffset         = Vars::getInt("demo-cam-offset", 1);
float* g_offsetSpeed       = Vars::getFloat("demo-cam-offset-speed", 1.0f);
float* g_offsetMinDistance = Vars::getFloat("demo-cam-offset-min", 0.2f);
float* g_offsetSlowFactor  = Vars::getFloat("demo-cam-offset-slow", 0.8f);
float* g_mouseWheelFactor  = Vars::getFloat("demo-cam-mouse-wheel-scale", 0.85f);
int*   g_360capture        = Vars::getInt("demo-cam-360-capture", 0);
float* g_360captureAngle   = Vars::getFloat("demo-cam-360-capture-move", 0.0f);

// Simulation rates, in percent, for weapon keys 1..9. [INFERRED] constness.
const int g_slomoRatios[9] = { 0, 100, 5, 25, 50, 75, 150, 300, 1000 };

// [CHOSEN, not recovered] A living player in a vehicle other than his own soldier and his free
// camera: the vehicles whose camera has a cockpit view.
inline bool inCockpitVehicle(world::IPlayer* player)
{
    world::IObject* const vehicle = player->getVehicle();
    return player->getIsAlive() && vehicle && vehicle != player->getDefaultVehicle()
        && vehicle != player->getFreeCamera();
}

// [CHOSEN, not recovered] helper for the mapping test the shipped bodies inline.
inline float mappedInput(const io::PlayerInput& input, io::PlayerInputMap index)
{
    return ((input.mappingFlags >> index) & 1ull) ? input.inputs[index] : 0.0f;
}

// As shipped, a NaN takes the lower bound.
inline float clampFloat(float value, float low, float high)
{
    return value >= low ? (value > high ? high : value) : low;
}

// [CHOSEN, not recovered] The cinematic camera (see the header): its level, and per level the
// time constants (seconds) of the direction and of the position / orbit size. Each step moves
// the view 1 - e^(-dt/tau) of the way to its target, so the pieces of a frame add up to the frame.
// The viewer starts at level 1, a little smoothing.
int s_cameraSmoothing = 1;
const int   demoSmoothLevels = 4;
const float demoSmoothTurn[demoSmoothLevels] = { 0.0f, 0.10f, 0.25f, 0.55f };
const float demoSmoothMove[demoSmoothLevels] = { 0.0f, 0.18f, 0.45f, 1.00f };
bool s_cameraRollMode = false;
bool s_cameraLock = false;
bool s_lockTilt = true;                        // the locked view tilts with what it follows
bool s_freeFlying = true;                      // the view is the free camera
float s_fieldOfView = static_cast<float>(demoBar::fovOriginal);
const float demoRollRate = 60.0f;               // degrees per second, A / D in the roll mode
// The shipped free camera's speeds (FreeCamera.cpp registers the same variables).
float* const g_camSlowSpeed   = Vars::getFloat("cam-slow", 0.1f);
float* const g_camNormalSpeed = Vars::getFloat("cam-normal", 1.0f);
float* const g_camFastSpeed   = Vars::getFloat("cam-fast", 10.0f);

inline void normaliseVector(float v[3])
{
    const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (length > 1.0e-6f)
    {
        v[0] /= length;
        v[1] /= length;
        v[2] /= length;
    }
}

inline float smoothFraction(float tau, float step)
{
    return tau > 0.0f ? 1.0f - std::exp(-step / tau) : 1.0f;
}

// [CHOSEN, not recovered] Space in the free camera (focusPlayerInView): the players it considers lie
// within this angle of the middle of the view; the flight to the follow view takes from
// focusMinSeconds, plus focusSecondsPerMetre for each metre to go, up to focusMaxSeconds.
const float focusConeDegrees     = 12.0f;
const float focusMinSeconds      = 0.6f;
const float focusSecondsPerMetre = 0.004f;
const float focusMaxSeconds      = 1.8f;
// A soldier stands on his position; the view aims at his chest.
const float focusSoldierHeight   = 1.0f;

// A rotation (the matrix's three rows) as a unit quaternion and back, for the flight's turn.
struct Quat
{
    float x, y, z, w;
};

Quat quatFromRows(const Mat4& m)
{
    const float r00 = m.m[0], r01 = m.m[1], r02 = m.m[2];
    const float r10 = m.m[4], r11 = m.m[5], r12 = m.m[6];
    const float r20 = m.m[8], r21 = m.m[9], r22 = m.m[10];
    const float trace = r00 + r11 + r22;
    Quat q;
    if (trace > 0.0f)
    {
        const float s = std::sqrt(trace + 1.0f) * 2.0f;
        q.w = 0.25f * s;
        q.x = (r21 - r12) / s;
        q.y = (r02 - r20) / s;
        q.z = (r10 - r01) / s;
    }
    else if (r00 > r11 && r00 > r22)
    {
        const float s = std::sqrt(1.0f + r00 - r11 - r22) * 2.0f;
        q.w = (r21 - r12) / s;
        q.x = 0.25f * s;
        q.y = (r01 + r10) / s;
        q.z = (r02 + r20) / s;
    }
    else if (r11 > r22)
    {
        const float s = std::sqrt(1.0f + r11 - r00 - r22) * 2.0f;
        q.w = (r02 - r20) / s;
        q.x = (r01 + r10) / s;
        q.y = 0.25f * s;
        q.z = (r12 + r21) / s;
    }
    else
    {
        const float s = std::sqrt(1.0f + r22 - r00 - r11) * 2.0f;
        q.w = (r10 - r01) / s;
        q.x = (r02 + r20) / s;
        q.y = (r12 + r21) / s;
        q.z = 0.25f * s;
    }
    return q;
}

void rowsFromQuat(const Quat& q, Mat4& m)
{
    const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    m.m[0]  = 1.0f - 2.0f * (yy + zz);
    m.m[1]  = 2.0f * (xy - wz);
    m.m[2]  = 2.0f * (xz + wy);
    m.m[4]  = 2.0f * (xy + wz);
    m.m[5]  = 1.0f - 2.0f * (xx + zz);
    m.m[6]  = 2.0f * (yz - wx);
    m.m[8]  = 2.0f * (xz - wy);
    m.m[9]  = 2.0f * (yz + wx);
    m.m[10] = 1.0f - 2.0f * (xx + yy);
}

Quat slerp(const Quat& a, Quat b, float t)
{
    float cosine = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (cosine < 0.0f)                      // the shorter way round
    {
        b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w;
        cosine = -cosine;
    }
    float wa = 1.0f - t;
    float wb = t;
    if (cosine < 0.9995f)
    {
        const float angle = std::acos(cosine);
        const float sine = std::sin(angle);
        wa = std::sin((1.0f - t) * angle) / sine;
        wb = std::sin(t * angle) / sine;
    }
    Quat q = { wa * a.x + wb * b.x, wa * a.y + wb * b.y, wa * a.z + wb * b.z, wa * a.w + wb * b.w };
    const float length = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (length > 1.0e-6f)
    {
        q.x /= length; q.y /= length; q.z /= length; q.w /= length;
    }
    return q;
}

// The camera lock works on rotations held in a matrix's three rows (right, up, forward).
inline float dotRow(const Mat4& m, int row, const float v[3])
{
    return m.m[row * 4] * v[0] + m.m[row * 4 + 1] * v[1] + m.m[row * 4 + 2] * v[2];
}

void toAxes(const Mat4& axes, const float world[3], float out[3])
{
    for (int i = 0; i < 3; ++i)
        out[i] = dotRow(axes, i, world);
}

void fromAxes(const Mat4& axes, const float local[3], float out[3])
{
    for (int i = 0; i < 3; ++i)
        out[i] = local[0] * axes.m[i] + local[1] * axes.m[4 + i] + local[2] * axes.m[8 + i];
}

// Unit rows at right angles, the forward row kept: an object's rows may carry a scale.
void squareAxes(Mat4& m)
{
    float f[3] = { m.m[8], m.m[9], m.m[10] };
    normaliseVector(f);
    float r[3] = { m.m[0], m.m[1], m.m[2] };
    const float along = r[0] * f[0] + r[1] * f[1] + r[2] * f[2];
    for (int i = 0; i < 3; ++i)
        r[i] -= f[i] * along;
    normaliseVector(r);
    const float u[3] = { f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0] };
    for (int i = 0; i < 3; ++i)
    {
        m.m[i]     = r[i];
        m.m[4 + i] = u[i];
        m.m[8 + i] = f[i];
    }
}

// The orbit's eye, from its target, for a yaw and a pitch in degrees (updateLookAtMatrix), and back.
void orbitDirection(float yaw, float pitch, float out[3])
{
    const float radians = 3.14159265f / 180.0f;
    out[0] = std::cos(pitch * radians) * std::cos(yaw * radians);
    out[1] = std::sin(pitch * radians);
    out[2] = -std::cos(pitch * radians) * std::sin(yaw * radians);
}

void orbitAngles(const float direction[3], float& yaw, float& pitch)
{
    const float degrees = 180.0f / 3.14159265f;
    pitch = clampFloat(std::asin(clampFloat(direction[1], -1.0f, 1.0f)) * degrees, -89.0f, 89.0f);
    yaw   = std::atan2(-direction[2], direction[0]) * degrees;
}

// [CHOSEN, not recovered] The locked view with a level horizon: the axes keep the heading alone, and the
// elevation, in degrees, comes back by itself for what aims (a soldier's look, a turret's weapon); a
// vehicle's own pitch and roll are left out. Near the vertical the heading is the up row's.
float levelAxes(Mat4& m, bool aims)
{
    const float lift = clampFloat(m.m[9], -1.0f, 1.0f);
    float heading[3] = { m.m[8], 0.0f, m.m[10] };
    if (heading[0] * heading[0] + heading[2] * heading[2] < 0.03f)
    {
        const float sign = lift > 0.0f ? -1.0f : 1.0f;
        heading[0] = m.m[4] * sign;
        heading[2] = m.m[6] * sign;
    }
    normaliseVector(heading);
    m.m[0] = heading[2]; m.m[1] = 0.0f; m.m[2]  = -heading[0];
    m.m[4] = 0.0f;       m.m[5] = 1.0f; m.m[6]  = 0.0f;
    m.m[8] = heading[0]; m.m[9] = 0.0f; m.m[10] = heading[2];
    return aims ? std::asin(lift) * 180.0f / 3.14159265f : 0.0f;
}

// The elevation the aim adds to a locked orbit: from behind the eye sinks as the aim rises, from in
// front it rises, from the side it stays.
float aimLift(float yaw, float aim)
{
    return -aim * std::sin(yaw * 3.14159265f / 180.0f);
}

// A locked orbit's direction in the world, from its angles, and back.
void lockDirection(const Mat4& axes, float yaw, float pitch, float aim, float out[3])
{
    float local[3];
    orbitDirection(yaw, clampFloat(pitch + aimLift(yaw, aim), -89.0f, 89.0f), local);
    fromAxes(axes, local, out);
}

void lockAngles(const Mat4& axes, const float direction[3], float aim, float& yaw, float& pitch)
{
    float local[3];
    toAxes(axes, direction, local);
    orbitAngles(local, yaw, pitch);
    pitch = clampFloat(pitch - aimLift(yaw, aim), -89.0f, 89.0f);
}

// What a locked view turns with (see the header), with its axes and its origin: a soldier's look
// from his eyes; in a vehicle the seat's weapon when a turning mount carries it, so a gunner's view
// turns with his turret; else the vehicle.
world::IObject* lockSourceOf(world::IPlayer* player, world::IObject* root, Mat4& frame, bool& onFoot)
{
    world::IObject* const seat = player->getVehicle();
    onFoot = seat == player->getDefaultVehicle() && demoSoldierView(seat, frame);
    if (onFoot)
    {
        squareAxes(frame);
        return seat;
    }
    frame = root->getAbsoluteTransformation();
    squareAxes(frame);
    world::IPlayerControlObject* const control =
        static_cast<world::IPlayerControlObject*>(seat->queryInterface(world::IID_IPlayerControlObject));
    world::IObject* const weapon = control ? control->getActiveWeapon(0) : 0;
    for (world::IObject* mount = weapon ? weapon->getParent() : 0; mount && mount != root; mount = mount->getParent())
    {
        if (!mount->getTemplate() || mount->getTemplate()->getClassID() != world::CID_RotationalBundleTemplate)
            continue;
        frame = weapon->getAbsoluteTransformation();
        squareAxes(frame);
        return weapon;
    }
    return root;
}

const float orbitPointReach = 50.0f;              // metres W/A/S/D may take the orbit's point from its origin

} // namespace

DemoViewFrameHook demoViewFrameHook = 0;

bool demoSoldierView(world::IObject* soldier, Mat4& view)
{
    if (!soldier || !soldier->getTemplate()
        || soldier->getTemplate()->getClassID() != world::CID_SoldierTemplate)
        return false;
    world::Soldier* const own = static_cast<world::Soldier*>(soldier);
    world::ICameraObject* const camera = own->getSoldierCamera();
    world::IObject* const cameraObject =
        camera ? static_cast<world::IObject*>(camera->queryInterface(world::IID_IObject)) : 0;
    if (!cameraObject)
        return false;
    own->updateCameraTransformation();
    view = Mat4::getIdentity();
    view.mult(cameraObject->getRelativeTransformation(), own->getAbsoluteTransformation());
    return true;
}

int demoCameraSmoothing()
{
    return s_cameraSmoothing;
}

bool demoCameraRollMode()
{
    return s_cameraLock && !s_freeFlying ? s_lockTilt : s_cameraRollMode;
}

void setDemoCameraRollMode(bool on)
{
    if (s_cameraLock && !s_freeFlying)
        s_lockTilt = on;
    else
        s_cameraRollMode = on;
}

bool demoCameraLock()
{
    return s_cameraLock;
}

void setDemoCameraLock(bool on)
{
    if (on && !s_cameraLock)
        s_lockTilt = true;
    s_cameraLock = on;
}

float demoFieldOfView()
{
    return s_fieldOfView;
}

void setDemoFieldOfView(float degrees)
{
    s_fieldOfView = clampFloat(degrees, static_cast<float>(demoBar::fovMin), static_cast<float>(demoBar::fovMax));
}

float demoFieldOfViewScale()
{
    return s_fieldOfView / static_cast<float>(demoBar::fovOriginal);
}

void setDemoCameraSmoothing(int level)
{
    s_cameraSmoothing = level < 0 ? 0 : (level >= demoSmoothLevels ? demoSmoothLevels - 1 : level);
}

// The four follow fields are left as allocated, as shipped.
CameraUpdate::CameraUpdate()
{
    rotation[3] = 1.0f;
    mode        = 0;
    tick        = 0;
    playerId    = -1;
    rotation[0] = 0.0f;
    rotation[1] = 0.0f;
    rotation[2] = 0.0f;
    position[0] = 0.0f;
    position[1] = 0.0f;
    position[2] = 0.0f;
}

// Stores in the shipped order; m_dword8C is left as allocated.
DemoSpectatorCamera::DemoSpectatorCamera(DemoRecorder* recorder)
{
    m_recorder        = recorder;
    m_keyLatches      = static_cast<bool*>(::operator new(0xC));
    m_currentPlayerId = -1;
    m_mode            = Mode_FreeCamera;
    s_freeFlying      = true;
    m_playbackMode    = false;
    m_endOfTrack      = false;
    for (int i = 0; i < 16; ++i)
        m_transform.m[i] = 0.0f;
    m_transform.m[15] = 1.0f;
    m_transform.m[10] = 1.0f;
    m_transform.m[5]  = 1.0f;
    m_transform.m[0]  = 1.0f;
    m_yaw             = 0.0f;
    m_pitch           = 0.0f;
    m_float60         = 0.0f;
    m_updateCount     = 4;
    m_updates         = new CameraUpdate[m_updateCount];
    m_playbackStream  = 0;
    m_recordStream    = 0;
    m_lastUpdateTime  = -1.0;
    m_currentUpdate   = new CameraUpdate;
    m_followDistance  = 2.0f;
    m_lastTicks       = 0;
    m_trackTimeOffset = 0;
    m_dword84         = 0;
    m_dword88         = 0;
    m_followHeight    = 0.0f;
    m_followShiftX    = 0.0f;
    m_followShiftZ    = 0.0f;
    m_inputArmed      = false;
    m_byte99          = false;
    m_visualTime      = 0.0f;
    for (int i = 0; i < 12; ++i)
        m_keyLatches[i] = false;
    // [CHOSEN, not recovered] demo seeking's saved view
    m_seekViewSaved         = false;
    m_seekSavedHasTransform = false;
    m_seekSavedPlayerId     = -1;
    m_seekSavedMode         = Mode_FreeCamera;
    m_seekSavedTransform    = m_transform;
    m_cockpitEntered        = false;                 // [CHOSEN, not recovered]
    m_firstPersonClock      = -1.0;                  // [CHOSEN, not recovered]
    m_shownFirstPersonId    = -1;                    // [CHOSEN, not recovered]
    // [CHOSEN, not recovered] the cinematic camera
    m_smoothStep       = 0.0f;
    m_smoothClock      = -1.0;
    m_smoothMode       = -1;
    for (int i = 0; i < 3; ++i)
    {
        m_freeTurn[i] = 0.0f;
        m_freeMove[i] = 0.0f;
    }
    m_freeFast         = false;
    m_smoothOrbitValid = false;
    m_smoothOrbitYaw   = 0.0f;
    m_smoothOrbitPitch = 0.0f;
    m_smoothDistance   = 2.0f;
    m_focusActive      = false;                 // [CHOSEN, not recovered] Space in the free camera
    m_focusStart       = 0.0;
    m_focusSeconds     = focusMinSeconds;
    m_focusFrom        = m_transform;
    m_smoothHeight     = 0.0f;
    m_smoothShiftX     = 0.0f;
    m_smoothShiftZ     = 0.0f;
    m_lockApplied      = false;                 // [CHOSEN, not recovered] the camera lock
    m_lockOnFoot       = false;
    m_lockPlayerId     = -1;
    m_lockTemplate     = 0;
    m_lockSourceTemplate = 0;
    m_lockAdjust       = m_transform;
    m_lockFrame        = m_transform;
    m_lockAxes         = m_transform;
    m_lockSourceFrame  = m_transform;
    m_lockTilt         = true;
    m_lockAims         = false;
    m_lockAim          = 0.0f;
    m_lockAimEased     = 0.0f;
    for (int i = 0; i < 3; ++i)
        m_lockPoint[i] = m_lockPointEased[i] = 0.0f;
    m_lockKeyLatch     = false;
}

// [CHOSEN, not recovered] OpenBF2 additions for demo seeking: see the header. The free camera is
// read through the weak pointer, so holding the view never creates one.
void DemoSpectatorCamera::holdViewForSeek()
{
    // Another seek during a seek keeps the view from before the first one.
    if (m_seekViewSaved)
        return;
    m_seekViewSaved         = true;
    m_seekSavedPlayerId     = m_currentPlayerId;
    m_seekSavedMode         = m_mode;
    m_seekSavedTransform    = m_transform;
    m_seekSavedHasTransform = m_mode != Mode_FreeCamera;
    if (m_mode == Mode_FreeCamera && m_freeCamera.get())
    {
        m_seekSavedTransform    = m_freeCamera.get()->getAbsoluteTransformation();
        m_seekSavedHasTransform = true;
    }
}

bool DemoSpectatorCamera::viewHeldForSeek() const
{
    return m_seekViewSaved && m_recorder->isSeeking();
}

void DemoSpectatorCamera::saveViewForSeek()
{
    // The rewind destroys the vehicles: the one the shown player comes back in has had no enter
    // message, and the first-person view sends it once the seek ends.
    m_cockpitEntered   = false;
    m_firstPersonClock = -1.0;
    world::resetDemoListenerEnvironment();
    holdViewForSeek();
}

// The players come back with their ids as the rewound stream replays their creation, so by the
// end of the seek the followed one can be found again; a player who left by then is not.
void DemoSpectatorCamera::restoreViewAfterSeek()
{
    if (!m_seekViewSaved)
        return;
    m_seekViewSaved = false;
    // [CHOSEN, not recovered] a seek is a cut for the cinematic camera
    stopFreeCamera();
    m_smoothOrbitValid = false;

    // setMode(Mode_FreeCamera) hands m_transform to the free camera, so the saved view goes there. A
    // seek done within one frame ends before anything made the free camera anew after the rewind.
    ensureCamerasCreated();
    if (m_seekSavedHasTransform)
        m_transform = m_seekSavedTransform;
    else if (getFreeCamera())
        m_transform = getFreeCamera()->getAbsoluteTransformation();
    if (m_seekSavedMode != Mode_FreeCamera && m_seekSavedPlayerId >= 0
        && world::playerManager->getPlayerFromId(m_seekSavedPlayerId))
    {
        m_currentPlayerId = m_seekSavedPlayerId;
        setMode(static_cast<Mode>(m_seekSavedMode));
    }
    else
    {
        setMode(Mode_FreeCamera);
    }
}

DemoSpectatorCamera::~DemoSpectatorCamera()
{
    delete m_currentUpdate;
    if (m_updates)
        delete[] m_updates;
    ::operator delete(m_keyLatches);
    if (world::IObject* freeCamera = m_freeCamera.get())
        freeCamera->destroy(true);
}

void DemoSpectatorCamera::setPlaybackMode(bool playback)
{
    m_playbackMode = playback;
}

void DemoSpectatorCamera::setPlaybackStream(io::IStream* stream)
{
    m_endOfTrack     = false;
    m_playbackStream = stream;
}

bool DemoSpectatorCamera::getEOF() const
{
    return m_playbackMode && m_endOfTrack;
}

void DemoSpectatorCamera::setRecordStream(io::IStream* stream)
{
    m_recordStream = stream;
}

world::IPlayer* DemoSpectatorCamera::getCurrentPlayer()
{
    world::IPlayer* player = 0;
    if (m_currentPlayerId >= 0)
    {
        player = world::playerManager->getPlayerFromId(m_currentPlayerId);
        if (!player)
            m_currentPlayerId = -1;
    }
    return player;
}

bool DemoSpectatorCamera::checkSingleKey(const io::PlayerInput& input, io::PlayerInputMap key,
                                         bool& latch)
{
    const bool pressed = static_cast<int>(key) < 64
                      && ((input.mappingFlags >> key) & 1ull) != 0
                      && input.inputs[key] > 0.5f;
    if (pressed)
    {
        if (!latch)
        {
            latch = true;
            return true;
        }
    }
    else
    {
        latch = false;
    }
    return false;
}

void DemoSpectatorCamera::handlePlayerInput(const io::PlayerInput& input, float deltaTime,
                                            float lookStep)
{
    if (!ensureCamerasCreated())
        return;
    if (viewHeldForSeek())                        // [CHOSEN, not recovered]
        return;

    if (!m_inputArmed)
    {
        if (!m_playbackMode && m_recordStream)
            game->setSimulationRate(0);
        m_inputArmed = true;
        return;
    }

    if (checkSingleKey(input, io::PIAltFire, m_keyLatches[0]))
        nextCamera();
    if (checkSingleKey(input, io::PIAction, m_keyLatches[1]))
    {
        if (mappedInput(input, io::PISprint) != 0.0f)
            previousPlayer();
        else if (m_mode != Mode_FreeCamera || !focusPlayerInView())   // [CHOSEN, not recovered]
            nextPlayer();
    }
    if (checkSingleKey(input, io::PIReload, m_keyLatches[2]))
    {
        if (m_recordStream)
            m_recorder->stopCameraRecording();
        io::mainConsole->executeLine(std::string("renderer.stopRenderMovie\n"),
                                     io::Console::ignoredString_,
                                     false, false, false, false, false);
    }
    // [CHOSEN, not recovered] the use key locks the third-person view to what it follows
    if (checkSingleKey(input, io::PIUse, m_lockKeyLatch) && m_mode == Mode_FollowPlayer)
        setDemoCameraLock(!demoCameraLock());
    for (int i = 0; i < 9; ++i)
    {
        if (checkSingleKey(input, static_cast<io::PlayerInputMap>(io::PIWeaponSelect1 + i),
                           m_keyLatches[3 + i]))
            game->setSimulationRate(g_slomoRatios[i]);
    }

    // [CHOSEN, not recovered] the free camera is driven here (driveFreeCamera), not by
    // FreeCamera::handlePlayerInput as shipped.
    if (m_mode == Mode_FreeCamera && getFreeCamera())
        driveFreeCamera(input, deltaTime, lookStep);
    else if (m_mode != Mode_FirstPerson)          // [CHOSEN] the third-person framing waits as it was
        handleFollowInput(input, deltaTime, lookStep);
}

bool DemoSpectatorCamera::nextCamera()
{
    nextMode();
    return true;
}

bool DemoSpectatorCamera::nextPlayer()
{
    leaveFirstPersonCockpit();                                // [CHOSEN] before the shown player changes
    if (m_mode != Mode_FirstPerson)                           // [CHOSEN, not recovered] keep 1P
        setMode(Mode_FollowPlayer);
    updateSpectateTarget(1);
    return true;
}

bool DemoSpectatorCamera::previousPlayer()
{
    leaveFirstPersonCockpit();                                // [CHOSEN] before the shown player changes
    if (m_mode != Mode_FirstPerson)                           // [CHOSEN, not recovered] keep 1P
        setMode(Mode_FollowPlayer);
    updateSpectateTarget(-1);
    return true;
}

int DemoSpectatorCamera::getCurrentDemoPlayerId()
{
    return m_currentPlayerId;
}

// Follows the next alive player in a vehicle, wrapping over the 256 ids.
void DemoSpectatorCamera::updateSpectateTarget(int direction)
{
    // The shipped local type: direction 0 keeps the current id as the first candidate.
    struct candidate_t
    {
        candidate_t(int dir, int playerId)
        {
            this->dir = dir;
            id        = playerId;
            if (this->dir < -1)
                this->dir = -1;
            if (this->dir > 1)
                this->dir = 1;
            if (this->dir == 0)
                this->dir = 1;
            else
                id = (this->dir + id + 256) % 256;
        }

        int dir;
        int id;
    };

    m_focusActive = false;                                        // [CHOSEN, not recovered]
    const int start = getCurrentPlayer() ? m_currentPlayerId : 0;
    candidate_t candidate(direction, start);
    for (int tries = 0; tries < 256; ++tries)
    {
        world::IPlayer* player = world::playerManager->getPlayerFromId(candidate.id);
        if (player && player->getIsAlive() && player->getVehicle())
        {
            m_currentPlayerId = candidate.id;
            break;
        }
        candidate.id = (candidate.dir + candidate.id + 256) % 256;
    }
    if (!getCurrentPlayer())
        setMode(Mode_FreeCamera);
}

void DemoSpectatorCamera::getPlaybackMatrixAndFOV(Mat4* out, float* fov, float interpolation)
{
    if (fov)
        *fov = 1.0f;
    if (!out)
        return;

    if (!m_playbackMode && viewHeldForSeek())                 // [CHOSEN, not recovered]
    {
        if (demoViewFrameHook)
            demoViewFrameHook(getCurrentPlayer() ? m_currentPlayerId : -1, m_mode == Mode_FirstPerson);
    }
    else if (!m_playbackMode)
    {
        syncFirstPersonView();                                // [CHOSEN, not recovered]
        // [CHOSEN, not recovered] the cinematic camera's wall-clock step (the exact time stands
        // still while the demo is paused); a mode change is a cut.
        // No system, no wall clock (a harness): every view is then a cut.
        const double now = g_system ? g_system->getWallClockTime() : 0.0;
        m_smoothStep = m_smoothClock >= 0.0 && now > m_smoothClock
                     ? static_cast<float>(now - m_smoothClock) : 0.0f;
        if (m_smoothStep > 0.1f)
            m_smoothStep = 0.1f;
        m_smoothClock = now;
        if (m_mode != m_smoothMode)
        {
            m_smoothMode       = m_mode;
            stopFreeCamera();
            m_smoothOrbitValid = false;
        }
        if (m_mode == Mode_FirstPerson)                       // [CHOSEN, not recovered]
            updateFirstPersonMatrix();
        else if (!getFreeCamera() || m_mode != Mode_FreeCamera)
            updateLookAtMatrix();
        else
            m_transform = getFreeCamera()->getTransformation(m_visualTime);
        if (m_focusActive)                                    // [CHOSEN, not recovered]
            applyFocusTransition(now);
        // [CHOSEN, not recovered] the viewer's overlay and fog (DemoViewerOverlay.h).
        if (demoViewFrameHook)
            demoViewFrameHook(getCurrentPlayer() ? m_currentPlayerId : -1, m_mode == Mode_FirstPerson);
    }
    else
    {
        calcCameraFromUpdates(interpolation);
    }
    *out = m_transform;
}

void DemoSpectatorCamera::updateTicks(int ticks)
{
    if (m_recorder->isOpenForPlayback() && !m_recorder->playbackTickSynced)
        return;
    m_lastTicks = ticks;
    if (!ticks)
        return;
    if (!m_recordStream)
        return;

    // [FRONTIER] [TEMP] [CHOSEN, not recovered] [RETIRE-WHEN: demo-camera-track] Camera-track
    // recording, reached only after initRecord's camera arm, which still stops. Retire together
    // with that arm and CameraUpdate::writeToStream.
    std::fprintf(stderr, "[FRONTIER] dice::hfe::DemoSpectatorCamera::updateTicks camera-track "
                         "recording reached\n");
    std::fflush(stderr);
    std::abort();
}

// The createObject result is not null-checked, as shipped.
// [PLATFORM] BF2.exe reaches the (name, class id) getTemplate at +0x30, not +0x24.
bool DemoSpectatorCamera::ensureCamerasCreated()
{
    if (!getFreeCamera())
    {
        world::IObjectTemplate* const objectTemplate =
            world::objectTemplateManager->getTemplate(std::string("MultiPlayerFreeCamera"),
                                                      world::CID_FreeCameraTemplate);
        if (objectTemplate)
        {
            m_freeCamera = objectTemplate->createObject()->getWeakPtr();
            if (getFreeCamera())
            {
                getFreeCamera()->updateFlags(0, 0x3800);
                Mat4 start;
                for (int i = 0; i < 16; ++i)
                    start.m[i] = 0.0f;
                start.m[15] = 1.0f;
                start.m[10] = 1.0f;
                start.m[5]  = 1.0f;
                start.m[0]  = 1.0f;
                start.m[13] = 75.0f;
                getFreeCamera()->setAbsoluteTransformation(start);
            }
        }
    }
    return getFreeCamera() != 0;
}

void DemoSpectatorCamera::demoVisualUpdate(float time)
{
    m_visualTime = time;
    if (m_playbackMode)
        return;
    if (!ensureCamerasCreated())
        return;

    if (m_mode == Mode_FreeCamera && getFreeCamera())
    {
        getFreeCamera()->handleFrameUpdate(time);
        getFreeCamera()->handleUpdate(time, 0);
    }
    if (SingletonServer::m_iNametagManager)
        SingletonServer::m_iNametagManager->setSpectatedPlayer(getCurrentPlayer());
}

world::FreeCamera* DemoSpectatorCamera::getFreeCamera()
{
    return static_cast<world::FreeCamera*>(m_freeCamera.get());
}

void DemoSpectatorCamera::setMode(Mode mode)
{
    if (m_mode == Mode_FirstPerson && mode != Mode_FirstPerson)   // [CHOSEN, not recovered]
        leaveFirstPersonCockpit();
    m_focusActive = false;                                        // [CHOSEN, not recovered]
    m_mode = mode;
    s_freeFlying = mode == Mode_FreeCamera;                       // [CHOSEN, not recovered]
    if (mode == Mode_FreeCamera)
    {
        if (world::FreeCamera* freeCamera = getFreeCamera())
            freeCamera->setAbsoluteTransformation(m_transform);
    }
}

bool DemoSpectatorCamera::getIsFreeFlying()
{
    return m_mode == Mode_FreeCamera;
}

void DemoSpectatorCamera::nextMode()
{
    if (m_mode == Mode_FreeCamera)
    {
        setMode(Mode_FollowPlayer);
        m_followShiftX = m_followHeight = m_followShiftZ = 0.0f;   // [CHOSEN, not recovered] centred again
        updateSpectateTarget(0);
        if (getCurrentPlayer())
            return;
    }
    // [CHOSEN, not recovered] OpenBF2 adds first person after the third-person follow.
    else if (m_mode == Mode_FollowPlayer && getCurrentPlayer())
    {
        setMode(Mode_FirstPerson);
        return;
    }
    setMode(Mode_FreeCamera);
}

// [CHOSEN, not recovered] OpenBF2 addition: the view from the followed player's own camera, the
// one that player saw; without one, the third-person follow view.
void DemoSpectatorCamera::updateFirstPersonMatrix()
{
    world::IPlayer* const player = getCurrentPlayer();
    world::ICameraObject* const camera = player ? player->getCamera() : 0;
    if (!camera)
    {
        updateLookAtMatrix();
        return;
    }

    // The cockpit: the game sends the vehicle camera its enter/exit messages when the shown player
    // changes vehicles, and Camera now treats that player as local; a view that starts on a player
    // already inside a vehicle sends the enter message itself. A dead player sits in his free
    // camera, the death view, which is no vehicle.
    if (!inCockpitVehicle(player))
    {
        m_cockpitEntered = false;
    }
    else if (!m_cockpitEntered)
    {
        if (world::IObject* const cameraObject =
                static_cast<world::IObject*>(camera->queryInterface(world::IID_IObject)))
            cameraObject->handleMessage(static_cast<world::TemplateMessage>(2), player, false);
        m_cockpitEntered = true;
        // Then the camera's current view is applied again, as PlayerControlObject::setActiveCamera
        // does after an enter (updateCameraView): the enter message takes the vehicle's cockpit
        // geometry, the view the camera's own when it has one, and the game shows the latter; a
        // player in an outside view (nose, chase, fly-by) gets the exterior back, and the HUD of
        // the view.
        camera->updateCameraView(true);
    }

    // The chase views (the player's third person) smooth toward the vehicle over the time they are
    // given, so the view is asked with the real time since the last one; the view is asked several
    // times a frame, and the pieces add up to the frame time. Capped for pauses and seeks.
    const double now = g_system->getExactTime();
    float elapsed = 0.0f;
    if (m_firstPersonClock >= 0.0 && now > m_firstPersonClock)
        elapsed = static_cast<float>(now - m_firstPersonClock);
    if (elapsed > 0.1f)
        elapsed = 0.1f;
    // A paused demo (simulation rate 0) holds these views where they are, as it holds the world.
    if (g_system->getSimulationRate() == 0)
        elapsed = 0.0f;
    m_firstPersonClock = now;
    m_transform = camera->getTransformation(elapsed);
}

// [CHOSEN, not recovered] Sends the shown player's vehicle camera its exit message (3), which puts
// the vehicle back to its exterior geometry; called while that player is still the one shown in
// first person, which Camera's checks require.
void DemoSpectatorCamera::leaveFirstPersonCockpit()
{
    world::resetDemoListenerEnvironment();
    if (!m_cockpitEntered)
        return;
    m_cockpitEntered = false;
    world::IPlayer* const player = getCurrentPlayer();
    world::ICameraObject* const camera = player ? player->getCamera() : 0;
    if (!camera || !inCockpitVehicle(player))
        return;
    if (world::IObject* const cameraObject =
            static_cast<world::IObject*>(camera->queryInterface(world::IID_IObject)))
        cameraObject->handleMessage(static_cast<world::TemplateMessage>(3), player, false);
}

int DemoSpectatorCamera::getFirstPersonPlayerId()
{
    return m_mode == Mode_FirstPerson && getCurrentPlayer() ? m_currentPlayerId : -1;
}

// [CHOSEN, not recovered] When the player shown in first person changes - entering or leaving the
// first-person view, or another player - the soldier who leaves it and the one who takes it get
// their model at once (Soldier::refreshDemoView), and the renderer its view player: the ticks that
// do this as the demo plays do not run while it is paused. Called every drawn frame.
void DemoSpectatorCamera::syncFirstPersonView()
{
    const int shown = getFirstPersonPlayerId();
    if (shown == m_shownFirstPersonId)
        return;
    const int previous = m_shownFirstPersonId;
    m_shownFirstPersonId = shown;
    world::playerManager->setDemoViewPlayerId(shown);

    const int ids[2] = { previous, shown };
    for (int i = 0; i < 2; ++i)
    {
        world::IPlayer* const player = ids[i] >= 0 ? world::playerManager->getPlayerFromId(ids[i]) : 0;
        world::IObject* const soldier = player ? player->getDefaultVehicle() : 0;
        if (soldier && soldier->getTemplate()
            && soldier->getTemplate()->getClassID() == world::CID_SoldierTemplate)
            static_cast<world::Soldier*>(soldier)->refreshDemoView();
    }

    // The player now shown: the weapon in his hands (on foot or in a seat) takes its first-person
    // zoom, and a seat its listener environment, as the next tick would.
    world::IPlayer* const player = shown >= 0 ? world::playerManager->getPlayerFromId(shown) : 0;
    world::IObject* const seat = player ? player->getVehicle() : 0;
    if (!seat || !player->getIsAlive())
        return;
    if (world::IPlayerControlObject* const pco = static_cast<world::IPlayerControlObject*>(
            seat->queryInterface(world::IID_IPlayerControlObject)))
    {
        world::IObject* const weapon = pco->getActiveWeapon(0);
        if (weapon && weapon->getTemplate()
            && weapon->getTemplate()->getClassID() == world::CID_GenericFireArmTemplate)
            static_cast<world::GenericFireArm*>(weapon)->refreshZoomForDemoView();
    }
    if (inCockpitVehicle(player))
        world::applyDemoListenerEnvironment(seat);
}

// [PLATFORM] BF2.exe multiplies the same factors in another order; the ELF's order is kept.
void DemoSpectatorCamera::handleFollowInput(const io::PlayerInput& input, float deltaTime,
                                            float lookStep)
{
    if (*g_360capture != 0)
    {
        if (*g_360captureAngle == 0.0f)
            return;
        m_yaw = *g_360captureAngle + m_yaw;
        Vars::set(std::string("demo-cam-360-capture-move"), std::string("0"));
        return;
    }

    const float lookY    = mappedInput(input, io::PIMouseLookY);
    const float lookX    = mappedInput(input, io::PIMouseLookX);
    const float throttle = mappedInput(input, io::PIThrottle);
    const float up       = mappedInput(input, io::PILie);
    const float down     = mappedInput(input, io::PICrouch);
    const float sprint   = mappedInput(input, io::PISprint);

    m_pitch = lookY * lookStep * *g_freeCamSpeed + m_pitch;
    m_yaw   = lookX * lookStep * *g_freeCamSpeed + m_yaw;

    // [CHOSEN, not recovered] W/S move the view up and down and A/D sideways, faster from afar; the
    // mouse wheel alone sets its distance. As shipped W/S set the distance too.
    const float step = (0.2f + 0.6f * m_followDistance) * *g_offsetSpeed
                     * (1.0f - sprint * *g_offsetSlowFactor) * deltaTime;
    const float side = mappedInput(input, io::PIYaw);
    const float lift = clampFloat(throttle + up - down, -1.0f, 1.0f);
    float across[3];
    for (int i = 0; i < 3; ++i)
        across[i] = (m_transform.m[i] * side + m_transform.m[4 + i] * lift) * step;
    if (s_cameraLock && m_lockApplied)
    {
        float moved[3];
        toAxes(m_lockFrame, across, moved);
        for (int i = 0; i < 3; ++i)
            m_lockPoint[i] = clampFloat(m_lockPoint[i] + moved[i], -orbitPointReach, orbitPointReach);
    }
    else
    {
        m_followShiftX = clampFloat(m_followShiftX + across[0], -orbitPointReach, orbitPointReach);
        m_followHeight = clampFloat(m_followHeight + across[1], -orbitPointReach, orbitPointReach);
        m_followShiftZ = clampFloat(m_followShiftZ + across[2], -orbitPointReach, orbitPointReach);
    }

    m_pitch = clampFloat(m_pitch, -89.0f, 89.0f);

    if (mappedInput(input, io::PINextItem) != 0.0f)
        m_followDistance = *g_mouseWheelFactor * m_followDistance;
    else if (mappedInput(input, io::PIPrevItem) != 0.0f)
        m_followDistance = m_followDistance / *g_mouseWheelFactor;

    m_followDistance = clampFloat(m_followDistance, *g_offsetMinDistance, 1000.0f);
}

// [CHOSEN, not recovered] The cinematic camera eases the orbit the controls set (angles, distance,
// height). False for a cut: the orbit is the controls' own.
bool DemoSpectatorCamera::easeFollowOrbit()
{
    const int level = s_cameraSmoothing;
    if (level == 0 || !m_smoothOrbitValid)
    {
        m_smoothOrbitYaw   = m_yaw;
        m_smoothOrbitPitch = m_pitch;
        m_smoothDistance   = m_followDistance;
        m_smoothHeight     = m_followHeight;
        m_smoothShiftX     = m_followShiftX;
        m_smoothShiftZ     = m_followShiftZ;
        m_smoothOrbitValid = true;
        return false;
    }
    const float turn = smoothFraction(demoSmoothTurn[level], m_smoothStep);
    const float move = smoothFraction(demoSmoothMove[level], m_smoothStep);
    m_smoothOrbitYaw   += (m_yaw - m_smoothOrbitYaw) * turn;
    m_smoothOrbitPitch += (m_pitch - m_smoothOrbitPitch) * turn;
    m_smoothHeight     += (m_followHeight - m_smoothHeight) * move;
    m_smoothShiftX     += (m_followShiftX - m_smoothShiftX) * move;
    m_smoothShiftZ     += (m_followShiftZ - m_smoothShiftZ) * move;
    // The distance eases by ratio, as the mouse wheel changes it.
    if (m_smoothDistance > 0.0f && m_followDistance > 0.0f)
        m_smoothDistance *= std::pow(m_followDistance / m_smoothDistance, move);
    else
        m_smoothDistance = m_followDistance;
    return true;
}

// [CHOSEN, not recovered] Eases the view over from where it is, like the flight of Space's focus.
void DemoSpectatorCamera::startShortFlight()
{
    if (!g_system)
        return;
    m_focusFrom    = m_transform;
    m_focusSeconds = focusMinSeconds;
    m_focusStart   = g_system->getWallClockTime();
    m_focusActive  = true;
}

// [CHOSEN, not recovered] The lock went off: the orbit's angles and its point count from the world
// again, from where the view is.
void DemoSpectatorCamera::leaveCameraLock(world::IPlayer* player, world::IObject* root)
{
    if (player->getIsAlive() && m_lockPlayerId == m_currentPlayerId)
    {
        const Vec3& position = root->getAbsolutePosition();
        float point[3];
        fromAxes(m_lockFrame, m_lockPoint, point);
        m_followShiftX = clampFloat(m_lockFrame.m[12] + point[0] - position.x, -orbitPointReach, orbitPointReach);
        m_followHeight = clampFloat(m_lockFrame.m[13] + point[1] - position.y, -orbitPointReach, orbitPointReach);
        m_followShiftZ = clampFloat(m_lockFrame.m[14] + point[2] - position.z, -orbitPointReach, orbitPointReach);
    }
    float direction[3];
    lockDirection(m_lockAxes, m_yaw, m_pitch, m_lockAimEased, direction);
    orbitAngles(direction, m_yaw, m_pitch);
    m_lockApplied = false;
    if (m_smoothOrbitValid)
        startShortFlight();
    m_smoothOrbitValid = false;
}

// [CHOSEN, not recovered] The horizon went level, or free to tilt again: the view keeps its place and
// its direction in the world, counted from the other axes.
void DemoSpectatorCamera::turnLockTilt()
{
    float direction[3];
    float point[3];
    lockDirection(m_lockFrame, m_yaw, m_pitch, m_lockAim, direction);
    fromAxes(m_lockFrame, m_lockPoint, point);
    m_lockTilt   = s_lockTilt;
    m_lockAdjust = Mat4::getIdentity();
    m_lockFrame  = m_lockSourceFrame;
    m_lockAim    = m_lockTilt ? 0.0f : levelAxes(m_lockFrame, m_lockAims);
    lockAngles(m_lockFrame, direction, m_lockAim, m_yaw, m_pitch);
    toAxes(m_lockFrame, point, m_lockPoint);
    if (m_smoothOrbitValid && !m_focusActive)
        startShortFlight();
    m_smoothOrbitValid = false;
}

// [CHOSEN, not recovered] The third-person view locked to what it follows (see the header). A dead
// player's view stays where it was until he is back.
bool DemoSpectatorCamera::updateLockedMatrix(world::IPlayer* player, world::IObject* root)
{
    if (m_lockApplied && m_lockTilt != s_lockTilt)
        turnLockTilt();
    const bool same = m_lockApplied && m_lockPlayerId == m_currentPlayerId;
    if (player->getIsAlive())
    {
        Mat4 frame;
        bool onFoot = false;
        world::IObject* const source = lockSourceOf(player, root, frame, onFoot);
        const bool aims = onFoot || source != root;
        m_lockSourceFrame = frame;
        m_lockTilt = s_lockTilt;
        const float aim = m_lockTilt ? 0.0f : levelAxes(frame, aims);
        if (!same || m_lockTemplate != root->getTemplate() || m_lockOnFoot != onFoot)
        {
            // The lock goes on, or on another player or vehicle. Going on, it leaves the view where it
            // is; after that the view keeps its angles to what it follows, and its point too between
            // soldiers and between the same seats of the same vehicle type.
            const bool sameKind = m_lockApplied && m_lockOnFoot == onFoot
                && (onFoot || (m_lockTemplate == root->getTemplate() && m_lockSourceTemplate == source->getTemplate()));
            if (!m_lockApplied)
            {
                float direction[3];
                orbitDirection(m_yaw, m_pitch, direction);
                lockAngles(frame, direction, aim, m_yaw, m_pitch);
                if (m_smoothOrbitValid && !m_focusActive)
                    startShortFlight();               // the view takes the tilt of what it follows
            }
            if (!sameKind)
            {
                const Vec3& position = root->getAbsolutePosition();
                const float centre[3] = { position.x + m_followShiftX - frame.m[12],
                                          position.y + m_followHeight - frame.m[13],
                                          position.z + m_followShiftZ - frame.m[14] };
                toAxes(frame, centre, m_lockPoint);
                m_lockAdjust = Mat4::getIdentity();
            }
            m_lockApplied      = true;
            m_lockOnFoot       = onFoot;
            m_lockPlayerId     = m_currentPlayerId;
            m_lockTemplate     = root->getTemplate();
            m_smoothOrbitValid = false;
        }
        else if (!onFoot && m_lockSource.get() && m_lockSource.get() != source)
        {
            // The same seat took another weapon: the same axes and point, held from the new one.
            Mat4 was = m_lockSource.get()->getAbsoluteTransformation();
            squareAxes(was);
            if (!m_lockTilt)
            {
                levelAxes(was, false);
                m_pitch            -= aimLift(m_yaw, aim - m_lockAim);
                m_smoothOrbitPitch -= aimLift(m_smoothOrbitYaw, aim - m_lockAim);
                m_lockAimEased     += aim - m_lockAim;
            }
            const Mat4 adjust = m_lockAdjust;
            Mat4 axes = was;
            for (int row = 0; row < 3; ++row)
                fromAxes(was, &adjust.m[row * 4], &axes.m[row * 4]);
            for (int row = 0; row < 3; ++row)
                toAxes(frame, &axes.m[row * 4], &m_lockAdjust.m[row * 4]);
            const float between[3] = { was.m[12] - frame.m[12], was.m[13] - frame.m[13], was.m[14] - frame.m[14] };
            float shift[3];
            toAxes(axes, between, shift);
            for (int i = 0; i < 3; ++i)
            {
                m_lockPoint[i]      += shift[i];
                m_lockPointEased[i] += shift[i];
            }
        }
        m_lockSource = source->getWeakPtr();
        m_lockSourceTemplate = source->getTemplate();
        m_lockAims   = aims;
        m_lockAim    = aim;
        m_lockFrame  = frame;
        for (int row = 0; row < 3; ++row)
            fromAxes(frame, &m_lockAdjust.m[row * 4], &m_lockFrame.m[row * 4]);
    }
    else if (!same)
    {
        return false;
    }

    if (easeFollowOrbit())
    {
        const float turn = smoothFraction(demoSmoothTurn[s_cameraSmoothing], m_smoothStep);
        const float move = smoothFraction(demoSmoothMove[s_cameraSmoothing], m_smoothStep);
        rowsFromQuat(slerp(quatFromRows(m_lockAxes), quatFromRows(m_lockFrame), turn), m_lockAxes);
        m_lockAimEased += (m_lockAim - m_lockAimEased) * turn;
        for (int i = 0; i < 3; ++i)
            m_lockPointEased[i] += (m_lockPoint[i] - m_lockPointEased[i]) * move;
    }
    else
    {
        m_lockAxes     = m_lockFrame;
        m_lockAimEased = m_lockAim;
        for (int i = 0; i < 3; ++i)
            m_lockPointEased[i] = m_lockPoint[i];
    }

    float direction[3];
    float point[3];
    lockDirection(m_lockAxes, ::fmodf(m_smoothOrbitYaw, 360.0f), m_smoothOrbitPitch, m_lockAimEased, direction);
    fromAxes(m_lockFrame, m_lockPointEased, point);
    const Vec3 target = { m_lockFrame.m[12] + point[0], m_lockFrame.m[13] + point[1],
                          m_lockFrame.m[14] + point[2] };
    const Vec3 eye = { target.x + direction[0] * m_smoothDistance, target.y + direction[1] * m_smoothDistance,
                       target.z + direction[2] * m_smoothDistance };
    const Vec3 up = { m_lockAxes.m[4], m_lockAxes.m[5], m_lockAxes.m[6] };
    calcLookAtMatrix(m_transform, eye, target, up);
    return true;
}

// [PLATFORM] The ELF negates a zero x angle (-0.0f); BF2.exe passes 0.0f.
void DemoSpectatorCamera::updateLookAtMatrix()
{
    world::IPlayer* const player = getCurrentPlayer();
    if (!player)
        return;
    world::IObject* const vehicle = player->getVehicle();
    if (!vehicle)
        return;

    world::IObject* const root = world::getRootParent(vehicle);
    float distance = root->getVisualBoundingRadius();

    // [CHOSEN, not recovered] The locked view; then the cinematic camera's easing: the followed
    // vehicle itself is followed as it moves.
    if (s_cameraLock && updateLockedMatrix(player, root))
        return;
    if (!s_cameraLock && m_lockApplied)
        leaveCameraLock(player, root);
    easeFollowOrbit();

    const float yaw   = ::fmodf(m_smoothOrbitYaw, 360.0f);
    const float pitch = ::fmodf(m_smoothOrbitPitch, 360.0f);
    const Vec3& position = root->getAbsolutePosition();
    const Vec3 target = { position.x + m_smoothShiftX, position.y + m_smoothHeight, position.z + m_smoothShiftZ };
    if (*g_useOffset != 0)
        distance = m_smoothDistance;
    const Vec3 offset = { distance, 0.0f, 0.0f };

    Mat4 rotation = Mat4::getIdentity();
    const Vec3 angles = { yaw, 0.0f, pitch };
    setRotationZXY(rotation, -angles.z, -angles.y, -angles.x);

    const Vec3 up = { 0.0f, 1.0f, 0.0f };
    const Vec3 eye = {
        rotation.m[0] * offset.x + rotation.m[4] * offset.y + rotation.m[8]  * offset.z
            + rotation.m[12] + target.x,
        rotation.m[1] * offset.x + rotation.m[5] * offset.y + rotation.m[9]  * offset.z
            + rotation.m[13] + target.y,
        rotation.m[2] * offset.x + rotation.m[6] * offset.y + rotation.m[10] * offset.z
            + rotation.m[14] + target.z
    };
    calcLookAtMatrix(m_transform, eye, target, up);
}

// [CHOSEN, not recovered] Space in the free camera (see the header). The candidates are the players
// updateSpectateTarget would follow: alive, in a vehicle (a soldier on foot is his own). The one
// nearest the middle of the view wins; the follow view's orbit is set so that its eye lies on the
// line from the player to the camera, which keeps the flight short and its turn small.
bool DemoSpectatorCamera::focusPlayerInView()
{
    const Vec3 eye = { m_transform.m[12], m_transform.m[13], m_transform.m[14] };
    float forward[3] = { m_transform.m[8], m_transform.m[9], m_transform.m[10] };
    normaliseVector(forward);

    const float minCosine = std::cos(focusConeDegrees * 3.14159265f / 180.0f);
    float bestCosine = minCosine;
    int best = -1;
    for (int id = 0; id < 256; ++id)
    {
        world::IPlayer* const player = world::playerManager->getPlayerFromId(id);
        if (!player || !player->getIsAlive() || !player->getVehicle())
            continue;
        world::IObject* const root = world::getRootParent(player->getVehicle());
        const Vec3& position = root->getAbsolutePosition();
        const float lift = root == player->getDefaultVehicle() ? focusSoldierHeight : 0.0f;
        float to[3] = { position.x - eye.x, position.y + lift - eye.y, position.z - eye.z };
        const float distance = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        if (distance < 0.5f)
            continue;
        const float cosine = (to[0] * forward[0] + to[1] * forward[1] + to[2] * forward[2]) / distance;
        if (cosine > bestCosine)
        {
            bestCosine = cosine;
            best = id;
        }
    }
    if (best < 0)
        return false;

    leaveFirstPersonCockpit();
    m_focusFrom = m_transform;
    setMode(Mode_FollowPlayer);                   // ends any flight; the new one starts below
    m_followShiftX = m_followHeight = m_followShiftZ = 0.0f;
    m_currentPlayerId = best;

    // The orbit's eye (updateLookAtMatrix) lies along (cos p cos y, sin p, -cos p sin y) from the
    // target, for yaw y and pitch p: point it at the camera.
    world::IPlayer* const player = world::playerManager->getPlayerFromId(best);
    const Vec3& position = world::getRootParent(player->getVehicle())->getAbsolutePosition();
    float back[3] = { eye.x - position.x, eye.y - position.y, eye.z - position.z };
    const float distance = std::sqrt(back[0] * back[0] + back[1] * back[1] + back[2] * back[2]);
    normaliseVector(back);
    orbitAngles(back, m_yaw, m_pitch);
    m_lockApplied = false;                        // these angles are the world's; a locked view takes them over

    float seconds = focusMinSeconds + distance * focusSecondsPerMetre;
    if (seconds > focusMaxSeconds)
        seconds = focusMaxSeconds;
    m_focusSeconds = seconds;
    m_focusStart   = g_system->getWallClockTime();
    m_focusActive  = true;
    return true;
}

// [CHOSEN, not recovered] Eases m_transform (the follow view, worked out this frame) in from
// m_focusFrom: the place along a straight line, the turn the shorter way round, both slow at the
// start and at the end. The follow view moves with its player, so the flight ends on him wherever
// he went.
void DemoSpectatorCamera::applyFocusTransition(double now)
{
    if (m_mode != Mode_FollowPlayer || !getCurrentPlayer() || m_focusSeconds <= 0.0f)
    {
        m_focusActive = false;
        return;
    }
    float t = static_cast<float>((now - m_focusStart) / m_focusSeconds);
    if (t >= 1.0f)
    {
        m_focusActive = false;
        return;
    }
    if (t < 0.0f)
        t = 0.0f;
    const float s = t * t * (3.0f - 2.0f * t);

    Mat4 blended = m_transform;
    rowsFromQuat(slerp(quatFromRows(m_focusFrom), quatFromRows(m_transform), s), blended);
    for (int i = 12; i < 15; ++i)
        blended.m[i] = m_focusFrom.m[i] + (m_transform.m[i] - m_focusFrom.m[i]) * s;
    m_transform = blended;
}

// [CHOSEN, not recovered] The demo's free camera, driven here (see the header). The moves are
// FreeCamera::handlePlayerInputDefault's: the mouse turns it about its own up and right axes at
// lookX/lookY * 100 degrees per second, W/S fly along its forward row and A/D along its right row
// at the speed (cam-slow with Shift, cam-fast after the sprint key until W is let go, cam-normal)
// times 20 metres per second, the prone and crouch keys move it straight up and down, and the
// ground holds it 0.2 m above the terrain. In the normal mode the right row is levelled every
// step, as shipped (no roll; over the top it goes upside down); in the roll mode A and D roll it
// at demoRollRate degrees per second and nothing levels it. The cinematic camera eases the turn
// rates and the speeds, never the place or the direction, so a fast turn of any size stays exact.
void DemoSpectatorCamera::driveFreeCamera(const io::PlayerInput& input, float deltaTime,
                                          float lookStep)
{
    world::FreeCamera* const freeCamera = getFreeCamera();
    if (!freeCamera || deltaTime <= 0.0f)
        return;
    const bool rollMode = s_cameraRollMode;
    const float lookX   = mappedInput(input, io::PIMouseLookX);
    const float lookY   = mappedInput(input, io::PIMouseLookY);
    const float side    = mappedInput(input, io::PIYaw);
    const float forward = mappedInput(input, io::PIThrottle);
    const bool  up      = mappedInput(input, io::PILie) > 0.5f;
    const bool  down    = mappedInput(input, io::PICrouch) > 0.5f;

    float speed = *g_camNormalSpeed;
    if (mappedInput(input, io::PISprint) > 0.5f)
    {
        speed = *g_camSlowSpeed;
        m_freeFast = false;
    }
    else if (mappedInput(input, io::PIAltSprint) > 0.5f || (m_freeFast && forward > 0.0f))
    {
        speed = *g_camFastSpeed;
        m_freeFast = true;
    }
    else
    {
        m_freeFast = false;
    }
    const float metres = speed * 20.0f;

    // What the controls ask, then eased toward it.
    const float lookRate = 100.0f * lookStep / deltaTime;      // the sample's whole mouse movement as a rate
    const float turn[3] = { lookX * lookRate, lookY * lookRate, rollMode ? -side * demoRollRate : 0.0f };
    const float move[3] = { rollMode ? 0.0f : side * metres, forward * metres,
                            (up ? metres : 0.0f) - (down ? metres : 0.0f) };
    const int level = s_cameraSmoothing;
    const float turnFraction = smoothFraction(demoSmoothTurn[level], deltaTime);
    const float moveFraction = smoothFraction(demoSmoothMove[level], deltaTime);
    for (int i = 0; i < 3; ++i)
    {
        m_freeTurn[i] += (turn[i] - m_freeTurn[i]) * turnFraction;
        m_freeMove[i] += (move[i] - m_freeMove[i]) * moveFraction;
    }

    Mat4 t = freeCamera->getAbsoluteTransformation();
    Vec3 position = { t.m[12], t.m[13], t.m[14] };

    // Move first, along the axes as they were, as shipped.
    const float right = m_freeMove[0] * deltaTime;
    const float ahead = m_freeMove[1] * deltaTime;
    position.x += t.m[0] * right + t.m[8] * ahead;
    position.y += t.m[1] * right + t.m[9] * ahead + m_freeMove[2] * deltaTime;
    position.z += t.m[2] * right + t.m[10] * ahead;

    // Turn: yaw about its up row, pitch about its right row, roll about its forward row.
    const int axes[3] = { 4, 0, 8 };
    for (int i = 0; i < 3; ++i)
    {
        const float degrees = m_freeTurn[i] * deltaTime;
        if (std::fabs(degrees) <= 1.192092896e-07f)
            continue;
        Mat4 rotation = Mat4::getIdentity();
        const Vec3 axis = { t.m[axes[i]], t.m[axes[i] + 1], t.m[axes[i] + 2] };
        setRotateAboutLine(rotation, degrees, axis);
        const Mat4 was = t;
        t.rotMult(was, rotation);
    }

    // Re-orthonormalise from the forward row: in the normal mode the right row is levelled (as
    // shipped; one standing on end, after the roll mode, is rebuilt from the forward row).
    float f[3] = { t.m[8], t.m[9], t.m[10] };
    normaliseVector(f);
    float r[3] = { t.m[0], t.m[1], t.m[2] };
    if (!rollMode)
    {
        r[1] = 0.0f;
        if (r[0] * r[0] + r[2] * r[2] < 1.0e-6f)
        {
            r[0] = f[2];
            r[2] = -f[0];
        }
    }
    else
    {
        const float along = r[0] * f[0] + r[1] * f[1] + r[2] * f[2];
        for (int i = 0; i < 3; ++i)
            r[i] -= f[i] * along;
    }
    normaliseVector(r);
    // up = forward x right, then forward = right x up: the shipped element order.
    float u[3] = { f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0] };
    normaliseVector(u);
    if (!rollMode)
    {
        f[0] = r[1] * u[2] - r[2] * u[1];
        f[1] = r[2] * u[0] - r[0] * u[2];
        f[2] = r[0] * u[1] - r[1] * u[0];
        normaliseVector(f);
    }
    for (int i = 0; i < 3; ++i)
    {
        t.m[i]     = r[i];
        t.m[4 + i] = u[i];
        t.m[8 + i] = f[i];
    }

    // The ground clamp.
    if (world::heightmapCluster)
    {
        const float ground = reinterpret_cast<world::IHeightmapCluster*>(world::heightmapCluster)
                                 ->getHeightInWorldCoords(position.x, position.z) + 0.2f;
        if (ground > position.y)
            position.y = ground;
    }
    t.m[12] = position.x;
    t.m[13] = position.y;
    t.m[14] = position.z;
    freeCamera->setAbsoluteTransformation(t);
}

// [CHOSEN, not recovered] A cut for the driven free camera: no turn or speed carries over.
void DemoSpectatorCamera::stopFreeCamera()
{
    for (int i = 0; i < 3; ++i)
    {
        m_freeTurn[i] = 0.0f;
        m_freeMove[i] = 0.0f;
    }
}

void DemoSpectatorCamera::calcCameraFromUpdates(float)
{
    // [FRONTIER] [TEMP] [CHOSEN, not recovered] [RETIRE-WHEN: demo-camera-track] Camera-track
    // playback, reached only after initPlayback's camera-track arm, which still stops. Retire
    // together with readCameraUpdates and CameraUpdate::readFromStream.
    std::fprintf(stderr, "[FRONTIER] dice::hfe::DemoSpectatorCamera::calcCameraFromUpdates "
                         "reached\n");
    std::fflush(stderr);
    std::abort();
}

DemoSpectatorCamera::Mode DemoSpectatorCamera::intToMode(int value)
{
    return value == 1 ? Mode_FollowPlayer : Mode_FreeCamera;
}

} // namespace hfe
} // namespace dice
