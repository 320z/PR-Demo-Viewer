// Demo playback spectator camera, recovered from the symbolized dedicated ELF.

#include "DemoSpectatorCamera.h"

#include "DemoRecorder.h"
#include "DemoPlayerOrder.h"              // [CHOSEN, not recovered] the order of the players
#include "DemoViewerOverlay.h"            // [CHOSEN, not recovered] players shown through walls
#include "DemoViewerKeys.h"               // [CHOSEN, not recovered] the viewer's own keys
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
#include "../../Core/SettingsRepostitory.h" // [CHOSEN, not recovered] the overhead flight's view distance
#include "../../Core/System.h"              // [CHOSEN, not recovered] the first-person view's clock
#include "../../IO/Console/Console.h"
#include "../../IO/Input/PlayerInput.h"
#include "../../Scene/Object/ObjectManager.h"     // [CHOSEN, not recovered] the line to a player
#include "../../Scene/Object/ObjectPredicator.h"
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

// [CHOSEN, not recovered] Two of the viewer's keys as one axis, as the control map's key pairs are.
inline float demoKeyAxis(DemoKey positive, DemoKey negative)
{
    return (demoKeyHeld(positive) ? 1.0f : 0.0f) - (demoKeyHeld(negative) ? 1.0f : 0.0f);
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
// What the lock holds to (demoBar::LockPart), in a vehicle and on foot; how the followed player is now,
// and which of the parts he has.
int    s_lockPart[2] = { demoBar::LockPart_Auto, demoBar::LockPart_Auto };
bool   s_lockOnFoot = true;
bool   s_lockPartHere[demoBar::lockPartCount] = { true, true, true, true };
double s_lockPartsClock = -1.0;
const double lockPartsEvery = 0.1;             // seconds between two looks at what he has
const float bodyPartEase = 0.20f;              // seconds: a soldier's head or torso without its sway
bool s_freeFlying = true;                      // the view is the free camera
int s_playerFlight = demoBar::Flight_Off;      // how the view gets to the player it changes to
// The arrow keys (holdDemoViewKeys): which are held, and how fast the two values move now, in degrees
// and in powers of two of the distance a second. Let go, the field of view coasts to a stop; one that
// would stop by the original comes to rest on it, unless it started there.
int    s_widerKey = 0;
int    s_nearerKey = 0;
double s_heldKeysClock = -1.0;
float  s_fieldOfViewRate = 0.0f;
float  s_fieldOfViewFrom = 0.0f;
bool   s_fieldOfViewSettles = false;
float  s_zoomRate = 0.0f;
const float fieldOfViewKeyRate  = 45.0f;       // degrees a second, held, and from this field of view down
                                               // as many as the view has, so that it narrows evenly
const float fieldOfViewGather   = 0.30f;       // seconds, the time constants of its speed
const float fieldOfViewCoast    = 0.16f;
const float fieldOfViewCatch    = 2.5f;        // degrees either side of the original
const float fieldOfViewFullLook = 20.0f;       // below it the mouse turns the free camera slower, as the
                                               // picture is nearer
const float zoomKeyRate         = 2.0f;        // a quarter, or four times, the distance in a second
const float zoomKeyEase         = 0.10f;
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

// Brings a speed toward the wanted one and returns the way gone meanwhile, exactly, so that it is the
// same at every frame rate.
inline float easeRate(float& rate, float wanted, float tau, float step)
{
    const float gained = smoothFraction(tau, step);
    const float way = wanted * step + (rate - wanted) * tau * gained;
    rate += (wanted - rate) * gained;
    return way;
}

// [CHOSEN, not recovered] Space in the free camera (focusPlayerInView). A player counts up to
// focusConeDegrees past his own size from the middle of the view, and up to focusNearConeDegrees more
// the nearer he is (half of it at focusNearMetres). Among those, each doubling of the distance weighs as
// much as focusDoublingDegrees off the middle, counted from focusCloseMetres on, and not being in sight
// as much as focusHiddenDegrees. Degrees and metres are those of the original field of view.
const float focusConeDegrees     = 12.0f;
const float focusNearConeDegrees = 12.0f;
const float focusNearMetres      = 30.0f;
const float focusDoublingDegrees = 1.5f;
const float focusCloseMetres     = 10.0f;
const float focusHiddenDegrees   = 8.0f;
const float focusSoldierRadius   = 1.0f;
const float focusVehicleShare    = 0.5f;          // of a vehicle's bounding radius
// The flight to the follow view takes from focusMinSeconds, plus focusSecondsPerMetre for each metre to
// go, up to focusMaxSeconds.
const float focusMinSeconds      = 0.6f;
const float focusSecondsPerMetre = 0.004f;
const float focusMaxSeconds      = 1.8f;
// The flight from one followed player to the next rises by this much of its length, up to a limit, so
// that it passes over what stands between them; it keeps this far above the ground.
const float flightLiftPerMetre   = 0.15f;
const float flightMaxLift        = 90.0f;
const float flightGroundGap      = 2.0f;
// A flight into a first-person view ends this close to the player's eyes: past that the view would go
// through his own head.
const float flightEyeReach       = 0.6f;
// A soldier's position is the middle of his body, a metre over his feet; the view aims at his chest, with
// his head this far over it.
const float focusSoldierHeight   = 0.2f;
const float focusSoldierHead     = 0.4f;

// The overhead flight (see the header): its heights over the player, in metres, and from how far apart
// it goes up to each. No higher than this share of what the view distance and the fog leave to see:
// all the heights shrink together.
const int   overheadLevels = 3;
const float overheadHeights[overheadLevels]  = { 32.0f, 115.0f, 330.0f };
const float overheadDistance[overheadLevels] = { 0.0f, 90.0f, 400.0f };
const float overheadViewShare = 0.55f;
// It reaches each height a little short and drifts on while it rests there.
const float overheadDrift     = 0.93f;
// Seconds: up to the first height, a rest, a jump, the way across, and down into the player's view.
const float overheadRise      = 0.60f;
const float overheadRest      = 0.20f;
const float overheadJump      = 0.26f;
const float overheadPanMin    = 0.60f;
const float overheadPanMax    = 1.60f;
const float overheadPanPerMetre = 0.0008f;
const float overheadDrop      = 0.75f;
// It rises over the player it leaves when he is no farther from the view than this.
const float overheadLeftReach = 150.0f;
// The ground stays at least this share of its height below it, over a hill on the way.
const float overheadGroundGap = 0.5f;

struct OverheadStep
{
    enum Kind { Rise, Jump, Rest, Pan, Drop };
    Kind  kind;
    float seconds;
    float fromHeight, toHeight;
    bool  arrived;                    // over the next player
};

// The flight's steps, for the heights up to top; from: the height it starts at, or 0 for a view that
// has to rise first. Returns their count.
int overheadSteps(float scale, int top, float from, float pan, OverheadStep* steps)
{
    int count = 0;
    float height = from;
    for (int i = 0; i <= top; ++i)
    {
        const float level = overheadHeights[i] * scale;
        if (from > 0.0f && level <= from * 1.1f)
            continue;                 // it is up there already
        const OverheadStep climb = { count == 0 && from <= 0.0f ? OverheadStep::Rise : OverheadStep::Jump,
                                     count == 0 && from <= 0.0f ? overheadRise : overheadJump, height,
                                     level * overheadDrift, false };
        const OverheadStep rest = { OverheadStep::Rest, overheadRest, level * overheadDrift, level, false };
        steps[count++] = climb;
        steps[count++] = rest;
        height = level;
    }
    const OverheadStep across = { OverheadStep::Pan, pan, height, overheadHeights[top] * scale, false };
    steps[count++] = across;
    for (int i = top; i >= 0; --i)
    {
        const float level = overheadHeights[i] * scale;
        const OverheadStep rest = { OverheadStep::Rest, overheadRest, level, level * overheadDrift, true };
        steps[count++] = rest;
        const OverheadStep down = { i > 0 ? OverheadStep::Jump : OverheadStep::Drop,
                                    i > 0 ? overheadJump : overheadDrop, level * overheadDrift,
                                    i > 0 ? overheadHeights[i - 1] * scale : level * overheadDrift, true };
        steps[count++] = down;
    }
    return count;
}
const int overheadMaxSteps = 4 * overheadLevels + 1;

inline float smoothStep(float t) { return t * t * (3.0f - 2.0f * t); }

float groundHeight(float x, float z, float fallback)
{
    return world::heightmapCluster
        ? reinterpret_cast<world::IHeightmapCluster*>(world::heightmapCluster)->getHeightInWorldCoords(x, z)
        : fallback;
}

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

// [CHOSEN, not recovered] The parts of a vehicle a locked view can hold to. A gun's muzzle is where it
// carries its flash, an effect the game's content names e_muzz_*, on the gun or on a part of it. Its turret
// is the outermost turning mount between the gun and the seat it belongs to.
inline bool isOfClass(const world::IObject* object, unsigned int classId)
{
    return object && object->getTemplate() && object->getTemplate()->getClassID() == classId;
}

world::IObject* muzzleOf(world::IObject* part, int depth = 0)
{
    for (world::IObject* child = part->getChild(); child; child = child->getSibling())
    {
        if (!child->getTemplate())
            continue;
        const std::string& name = child->getTemplate()->getName();
        if (name.size() > 6 && (name[0] == 'e' || name[0] == 'E') && name[1] == '_'
            && (name[2] == 'm' || name[2] == 'M') && (name[3] == 'u' || name[3] == 'U')
            && (name[4] == 'z' || name[4] == 'Z') && (name[5] == 'z' || name[5] == 'Z'))
            return child;
        if (depth < 3 && !isOfClass(child, world::CID_GenericFireArmTemplate))
            if (world::IObject* const found = muzzleOf(child, depth + 1))
                return found;
    }
    return 0;
}

world::IObject* turretOf(world::IObject* gun)
{
    world::IObject* turret = 0;
    for (world::IObject* mount = gun->getParent();
         mount && !mount->queryInterface(world::IID_IPlayerControlObject); mount = mount->getParent())
        if (isOfClass(mount, world::CID_RotationalBundleTemplate))
            turret = mount;
    return turret;
}

// A launcher has no flash; what it fires tells it from the cameras that are weapons too.
bool launches(world::IObject* gun)
{
    world::GenericFireArm* const weapon = static_cast<world::GenericFireArm*>(gun);
    return weapon->getProjectileTemplate() && weapon->getVelocity() > 0.0f;
}

// The guns of a seat, or of a whole vehicle: the first with a muzzle of each turret, with how many more
// the turret has, the first that is on none, and the first launcher on a turret.
struct GunSearch
{
    enum { maxTurrets = 16 };
    world::IObject* turrets[maxTurrets];
    world::IObject* guns[maxTurrets];
    int  gunCounts[maxTurrets];
    int  turretCount;
    world::IObject* fixedGun;
    world::IObject* launcher;

    GunSearch() : turretCount(0), fixedGun(0), launcher(0) {}

    void search(world::IObject* part, bool seatOnly, int depth = 0)
    {
        for (world::IObject* child = part->getChild(); child && depth < 24; child = child->getSibling())
        {
            if (isOfClass(child, world::CID_SoldierTemplate))      // who sits there, with his own guns
                continue;
            if (isOfClass(child, world::CID_GenericFireArmTemplate))
                add(child);
            else if (!seatOnly || !child->queryInterface(world::IID_IPlayerControlObject))
                search(child, seatOnly, depth + 1);
        }
    }

    void add(world::IObject* gun)
    {
        world::IObject* const turret = turretOf(gun);
        if (!muzzleOf(gun))
        {
            if (turret && !launcher && launches(gun))
                launcher = gun;
            return;
        }
        if (!turret)
        {
            if (!fixedGun)
                fixedGun = gun;
            return;
        }
        for (int i = 0; i < turretCount; ++i)
            if (turrets[i] == turret)
            {
                ++gunCounts[i];
                return;
            }
        if (turretCount < maxTurrets)
        {
            turrets[turretCount]   = turret;
            guns[turretCount]      = gun;
            gunCounts[turretCount] = 1;
            ++turretCount;
        }
    }

    // The main gun: of the turret with the most guns, as a tank's has its coaxial one too and the mount
    // of its hull's has one, and among equals of the first, where the content puts the main turret.
    world::IObject* mainGun(bool onTurret) const
    {
        int best = -1;
        for (int i = 0; i < turretCount; ++i)
            if (best < 0 || gunCounts[i] > gunCounts[best])
                best = i;
        return best >= 0 ? guns[best] : (onTurret ? 0 : fixedGun);
    }
};

// The gun whose turret or muzzle the view holds to: the one the seat has in use, else the seat's main one,
// else the vehicle's, so that a driver's view can hold to the gunner's turret.
world::IObject* gunToFollow(world::IObject* seat, world::IObject* root, world::IObject* inUse, bool forTurret)
{
    const bool gunInUse = isOfClass(inUse, world::CID_GenericFireArmTemplate);
    const bool onTurret = gunInUse && turretOf(inUse);
    const bool launcherInUse = onTurret && launches(inUse);
    if (gunInUse && (forTurret ? onTurret && (launcherInUse || muzzleOf(inUse)) : muzzleOf(inUse) != 0))
        return inUse;
    GunSearch ofSeat;
    ofSeat.search(seat, true);
    if (world::IObject* const gun = ofSeat.mainGun(forTurret))
        return gun;
    GunSearch ofVehicle;
    ofVehicle.search(root, false);
    if (world::IObject* const gun = ofVehicle.mainGun(forTurret))
        return gun;
    return launcherInUse ? inUse : (ofSeat.launcher ? ofSeat.launcher : ofVehicle.launcher);
}

// The axes and the origin of what a locked view holds to in a vehicle: the object's own, or with its gun's
// axes the muzzle's origin.
Mat4 partFrame(world::IObject* source, int part)
{
    Mat4 frame = source->getAbsoluteTransformation();
    squareAxes(frame);
    if (part == demoBar::LockPart_Muzzle)
        if (world::IObject* const muzzle = muzzleOf(source))
        {
            const Vec3& position = muzzle->getAbsolutePosition();
            frame.m[12] = position.x;
            frame.m[13] = position.y;
            frame.m[14] = position.z;
        }
    return frame;
}

world::IObject* weaponInUse(world::IObject* seat)
{
    world::IPlayerControlObject* const control =
        static_cast<world::IPlayerControlObject*>(seat->queryInterface(world::IID_IPlayerControlObject));
    return control ? control->getActiveWeapon(0) : 0;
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
    world::IObject* const weapon = weaponInUse(seat);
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

bool demoLockOnFoot()
{
    return s_lockOnFoot;
}

int demoLockPart()
{
    return s_lockPart[s_lockOnFoot];
}

bool demoLockPartHere(int part)
{
    return part >= 0 && part < demoBar::lockPartCount && s_lockPartHere[part];
}

void setDemoLockPart(int part)
{
    if (!demoLockPartHere(part))
        return;
    s_lockPart[s_lockOnFoot] = part;
    if (part != demoBar::LockPart_Auto)
        setDemoCameraLock(true);
}

int demoPlayerFlight()
{
    return s_playerFlight;
}

void setDemoPlayerFlight(int flight)
{
    if (flight >= 0 && flight < demoBar::flightCount)
        s_playerFlight = flight;
}

void holdDemoViewKeys(int wider, int nearer)
{
    if (wider != 0 && s_widerKey == 0)
        s_fieldOfViewFrom = s_fieldOfView;
    if (wider != 0)
        s_fieldOfViewSettles = false;
    else if (s_widerKey != 0)
    {
        const float original = static_cast<float>(demoBar::fovOriginal);
        s_fieldOfViewSettles = std::fabs(s_fieldOfView + s_fieldOfViewRate * fieldOfViewCoast - original)
                                   < fieldOfViewCatch
                            && std::fabs(s_fieldOfViewFrom - original) >= fieldOfViewCatch;
    }
    s_widerKey  = wider;
    s_nearerKey = nearer;
}

float demoFieldOfView()
{
    return s_fieldOfView;
}

void setDemoFieldOfView(float degrees)
{
    s_fieldOfViewRate    = 0.0f;                   // a key's motion gives way
    s_fieldOfViewSettles = false;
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
    m_focusLift        = 0.0f;
    m_awaitingPlace    = false;
    m_flight           = demoBar::Flight_Off;   // [CHOSEN, not recovered] the overhead flight
    m_overheadStart[0] = m_overheadStart[1] = m_overheadStart[2] = 0.0f;
    m_overheadHeading  = 0.0f;
    m_overheadFrom     = 0.0f;
    m_overheadScale    = 1.0f;
    m_overheadTop      = 0;
    m_overheadPan      = overheadPanMin;
    m_smoothHeight     = 0.0f;
    m_smoothShiftX     = 0.0f;
    m_smoothShiftZ     = 0.0f;
    m_lockApplied      = false;                 // [CHOSEN, not recovered] the camera lock
    m_lockOnFoot       = false;
    m_lockPart         = demoBar::LockPart_Auto;
    m_bodyPart         = 0;
    m_bodyPlayerId     = -1;
    m_bodyPoint.x = m_bodyPoint.y = m_bodyPoint.z = 0.0f;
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

    // [CHOSEN, not recovered] The viewer's own keys (DemoViewerKeys.h) in place of the alternate fire,
    // action, sprint, use and weapon keys of the player's control map (as shipped the weapon keys set the
    // simulation rates 0, 100, 5, 25, 50, 75, 150, 300 and 1000 %); the reload key stays.
    if (demoKeyPressed(DemoKey_NextCamera))
        nextCamera();
    if (demoKeyPressed(DemoKey_FreeCamera))
        goToMode(Mode_FreeCamera);
    if (demoKeyPressed(DemoKey_ThirdPerson))
        goToMode(Mode_FollowPlayer);
    if (demoKeyPressed(DemoKey_FirstPerson))
        goToMode(Mode_FirstPerson);
    const bool previous = demoKeyPressed(DemoKey_PreviousPlayer);
    const bool next = demoKeyPressed(DemoKey_NextPlayer);
    if (previous)
        previousPlayer();
    else if (next && (m_mode != Mode_FreeCamera || !focusPlayerInView()))
        nextPlayer();
    if (demoKeyPressed(DemoKey_PlayerInView))
        focusPlayerInView();
    if (demoKeyPressed(DemoKey_Recenter))
        recenterFollowView();
    if (checkSingleKey(input, io::PIReload, m_keyLatches[2]))
    {
        if (m_recordStream)
            m_recorder->stopCameraRecording();
        io::mainConsole->executeLine(std::string("renderer.stopRenderMovie\n"),
                                     io::Console::ignoredString_,
                                     false, false, false, false, false);
    }
    // [CHOSEN, not recovered] the lock key locks the third-person view to what it follows
    if (demoKeyPressed(DemoKey_CameraLock) && m_mode == Mode_FollowPlayer)
        setDemoCameraLock(!demoCameraLock());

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
    return switchPlayer(1);
}

bool DemoSpectatorCamera::previousPlayer()
{
    return switchPlayer(-1);
}

// [CHOSEN, not recovered] The next (1) or previous (-1) player, as shipped, keeping the first person
// and flying there (see the header).
bool DemoSpectatorCamera::switchPlayer(int direction)
{
    const Mat4 from = m_transform;
    const int before = m_mode != Mode_FreeCamera ? m_currentPlayerId : -1;
    leaveFirstPersonCockpit();                                // before the shown player changes
    if (m_mode != Mode_FirstPerson)
        setMode(Mode_FollowPlayer);
    updateSpectateTarget(direction);
    if (m_mode != Mode_FreeCamera && m_currentPlayerId != before)
        flyToCurrentPlayer(from, before);
    return true;
}

// [CHOSEN, not recovered] See the header. From the free camera the orbit starts on the camera's side of
// the player, as with focusPlayerInView, but no higher than flies well over a soldier's shoulder.
bool DemoSpectatorCamera::followPlayer(int playerId)
{
    world::IPlayer* const player = playerId >= 0 ? world::playerManager->getPlayerFromId(playerId) : 0;
    if (!player || m_playbackMode || viewHeldForSeek())
        return false;
    if (m_mode != Mode_FreeCamera && m_currentPlayerId == playerId)
        return true;
    const Mat4 from = m_transform;
    const int before = m_mode != Mode_FreeCamera ? m_currentPlayerId : -1;
    leaveFirstPersonCockpit();                                // before the shown player changes
    if (m_mode == Mode_FreeCamera)
    {
        setMode(Mode_FollowPlayer);
        m_followShiftX = m_followHeight = m_followShiftZ = 0.0f;
        if (hasPlace(player))
        {
            const Vec3& position = world::getRootParent(player->getVehicle())->getAbsolutePosition();
            float back[3] = { from.m[12] - position.x, from.m[13] - position.y, from.m[14] - position.z };
            if (back[0] * back[0] + back[2] * back[2] > 1.0f)
            {
                normaliseVector(back);
                orbitAngles(back, m_yaw, m_pitch);
                m_pitch = clampFloat(m_pitch, 5.0f, 35.0f);
                m_lockApplied = false;                        // the world's angles; a locked view takes them over
            }
        }
    }
    m_focusActive     = false;
    m_currentPlayerId = playerId;
    flyToCurrentPlayer(from, before);
    return true;
}

// [CHOSEN, not recovered] A dead player's vehicle is his own camera, which stays where he died; one who
// has not spawned since he joined has his at the world's origin.
bool DemoSpectatorCamera::hasPlace(world::IPlayer* player)
{
    world::IObject* const vehicle = player ? player->getVehicle() : 0;
    if (!vehicle)
        return false;
    if (player->getIsAlive())
        return true;
    const Vec3& position = world::getRootParent(vehicle)->getAbsolutePosition();
    return std::fabs(position.x) > 0.5f || std::fabs(position.z) > 0.5f;
}

// [CHOSEN, not recovered] True while the followed player has no place yet: the view stays where it is.
// Once he has one, it goes there.
bool DemoSpectatorCamera::awaitPlace(world::IPlayer* player)
{
    if (!hasPlace(player))
    {
        m_awaitingPlace = true;
        m_focusActive   = false;
        return true;
    }
    if (m_awaitingPlace)
        flyToCurrentPlayer(m_transform);
    return false;
}

// [CHOSEN, not recovered] The view was at from, on leftPlayerId or on nobody (-1), and now belongs to the
// current player: the flight there, as long as focusPlayerInView's for the same distance.
void DemoSpectatorCamera::flyToCurrentPlayer(const Mat4& from, int leftPlayerId)
{
    world::IPlayer* const player = getCurrentPlayer();
    m_focusActive   = false;
    m_awaitingPlace = player && !hasPlace(player);
    if (!player || m_awaitingPlace || s_playerFlight == demoBar::Flight_Off || !g_system)
        return;
    const Vec3& position = world::getRootParent(player->getVehicle())->getAbsolutePosition();
    const float way[3] = { position.x - from.m[12], position.y - from.m[13], position.z - from.m[14] };
    const float distance = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    m_focusFrom    = from;
    m_focusSeconds = clampFloat(focusMinSeconds + distance * focusSecondsPerMetre, focusMinSeconds,
                                focusMaxSeconds);
    m_flight       = s_playerFlight;
    m_focusLift    = m_flight == demoBar::Flight_Jump
                   ? clampFloat(distance * flightLiftPerMetre, 0.0f, flightMaxLift) : 0.0f;
    m_focusStart   = g_system->getWallClockTime();
    m_focusActive  = true;
    if (m_flight == demoBar::Flight_Overhead)
        startOverheadFlight(from, leftPlayerId, distance);
}

// [CHOSEN, not recovered] See the header: what the overhead flight starts from, and how long it takes.
void DemoSpectatorCamera::startOverheadFlight(const Mat4& from, int leftPlayerId, float distance)
{
    float seen = 1000.0f;
    if (settings)
    {
        static const int noView = 0;
        static const Vec4 noFog = { 0.0f, 0.0f, 0.0f, 0.0f };
        const int view = settings->intGet(std::string("GSViewDistance"), noView);
        const Vec4 fog = settings->Vec4Get(std::string("GSFogStartEndAndBase"), noFog);
        if (view > 0)
            seen = static_cast<float>(view);
        if (fog.y > 0.0f && fog.y < seen)
            seen = fog.y;
    }
    const float highest = overheadHeights[overheadLevels - 1];
    m_overheadScale = clampFloat(seen * overheadViewShare / highest, 0.2f, 1.0f);

    // Over the player it leaves; over the view itself when there is none, when the view had not got to
    // him yet, or when it is up there.
    for (int i = 0; i < 3; ++i)
        m_overheadStart[i] = from.m[12 + i];
    m_overheadFrom = 0.0f;
    const float above = from.m[13] - groundHeight(from.m[12], from.m[14], from.m[13]);
    world::IPlayer* const left = leftPlayerId >= 0 ? world::playerManager->getPlayerFromId(leftPlayerId) : 0;
    if (from.m[9] < -0.98f && above > overheadHeights[0] * m_overheadScale * 0.6f)
    {
        m_overheadFrom      = above;
        m_overheadStart[1] -= above;
    }
    else if (hasPlace(left))
    {
        const Vec3& position = world::getRootParent(left->getVehicle())->getAbsolutePosition();
        const float x = position.x - from.m[12], z = position.z - from.m[14];
        if (x * x + z * z < overheadLeftReach * overheadLeftReach)
        {
            m_overheadStart[0] = position.x;
            m_overheadStart[1] = position.y;
            m_overheadStart[2] = position.z;
        }
    }
    Mat4 axes = from;
    squareAxes(axes);
    levelAxes(axes, false);
    m_overheadHeading = std::atan2(axes.m[8], axes.m[10]);

    m_overheadTop = 0;
    for (int i = 1; i < overheadLevels; ++i)
        if (distance >= overheadDistance[i]
            || overheadHeights[i] * m_overheadScale <= m_overheadFrom * 1.1f)
            m_overheadTop = i;
    m_overheadPan = clampFloat(overheadPanMin + distance * overheadPanPerMetre, overheadPanMin, overheadPanMax);
    OverheadStep steps[overheadMaxSteps];
    const int count = overheadSteps(m_overheadScale, m_overheadTop, m_overheadFrom, m_overheadPan, steps);
    m_focusSeconds = 0.0f;
    for (int i = 0; i < count; ++i)
        m_focusSeconds += steps[i].seconds;
}

// [CHOSEN, not recovered] The overhead flight's view straight down: across, 0 to 1 of the way from the
// place it left to the current player, this high over the two. The screen's up turns on the way to
// where that player's own view (m_transform) looks, so that the drop into it only has to tilt.
void DemoSpectatorCamera::overheadView(float across, float height, Mat4& out)
{
    const Vec3& to = world::getRootParent(getCurrentPlayer()->getVehicle())->getAbsolutePosition();
    Mat4 axes = m_transform;
    squareAxes(axes);
    levelAxes(axes, false);
    const float pi = 3.14159265f;
    float turn = std::atan2(axes.m[8], axes.m[10]) - m_overheadHeading;
    while (turn > pi)
        turn -= 2.0f * pi;
    while (turn < -pi)
        turn += 2.0f * pi;
    const float heading = m_overheadHeading + turn * across;
    const float upX = std::sin(heading), upZ = std::cos(heading);
    out = m_transform;
    out.m[0] = upZ;  out.m[1] = 0.0f;  out.m[2]  = -upX;
    out.m[4] = upX;  out.m[5] = 0.0f;  out.m[6]  = upZ;
    out.m[8] = 0.0f; out.m[9] = -1.0f; out.m[10] = 0.0f;
    out.m[12] = m_overheadStart[0] + (to.x - m_overheadStart[0]) * across;
    out.m[13] = m_overheadStart[1] + (to.y - m_overheadStart[1]) * across + height;
    out.m[14] = m_overheadStart[2] + (to.z - m_overheadStart[2]) * across;
    const float lowest = groundHeight(out.m[12], out.m[14], out.m[13] - height) + height * overheadGroundGap;
    if (out.m[13] < lowest)
        out.m[13] = lowest;
}

// [CHOSEN, not recovered] The first-person view is the player's own only once the flight to it is over.
bool DemoSpectatorCamera::inFirstPerson() const
{
    return m_mode == Mode_FirstPerson && !m_focusActive;
}

int DemoSpectatorCamera::getCurrentDemoPlayerId()
{
    return m_currentPlayerId;
}

// Follows the next alive player in a vehicle, wrapping; direction 0 keeps the current one as the first
// candidate.
// [CHOSEN, not recovered] As shipped it goes over the 256 ids; here down the viewer's list of players
// (1) or up it (-1), which starts in that order and the user can change (DemoPlayerOrder.h). With
// nobody followed it starts at that end of the list.
void DemoSpectatorCamera::updateSpectateTarget(int direction)
{
    m_focusActive = false;
    const std::vector<int>& order = DemoPlayerOrder::get().players();
    const int count = static_cast<int>(order.size());
    const int step = direction < 0 ? -1 : 1;
    int at = -1;
    if (getCurrentPlayer())
        for (int i = 0; i < count; ++i)
            if (order[i] == m_currentPlayerId)
                at = i;
    if (at < 0)
        at = step > 0 ? 0 : count - 1;
    else if (direction != 0)
        at += step;
    for (int tries = 0; tries < count; ++tries, at += step)
    {
        const int id = order[(at + count) % count];
        world::IPlayer* const player = world::playerManager->getPlayerFromId(id);
        if (player && player->getIsAlive() && player->getVehicle())
        {
            m_currentPlayerId = id;
            break;
        }
    }
    if (!getCurrentPlayer())
        setMode(Mode_FreeCamera);
}

// [CHOSEN, not recovered] See the header: the field of view and the third-person view's distance move on
// with the arrow keys, by the wall clock - the same at every playback speed and in a pause.
void DemoSpectatorCamera::easeHeldKeys(double now)
{
    const float step = s_heldKeysClock >= 0.0 && now > s_heldKeysClock
                     ? clampFloat(static_cast<float>(now - s_heldKeysClock), 0.0f, 0.1f) : 0.0f;
    s_heldKeysClock = now;

    const float original = static_cast<float>(demoBar::fovOriginal);
    if (s_fieldOfViewSettles)
    {
        s_fieldOfView += (original - s_fieldOfView) * smoothFraction(fieldOfViewCoast, step);
        if (std::fabs(s_fieldOfView - original) < 0.02f)
            setDemoFieldOfView(original);
    }
    else if (s_widerKey != 0 || s_fieldOfViewRate != 0.0f)
    {
        float rate = s_fieldOfViewRate;
        const float way = easeRate(rate, s_widerKey * fieldOfViewKeyRate,
                                   s_widerKey != 0 ? fieldOfViewGather : fieldOfViewCoast, step);
        const float pace = s_fieldOfView < fieldOfViewKeyRate ? s_fieldOfView / fieldOfViewKeyRate : 1.0f;
        setDemoFieldOfView(s_fieldOfView + way * pace);
        const bool between = s_fieldOfView > demoBar::fovMin && s_fieldOfView < demoBar::fovMax;
        if (between && (s_widerKey != 0 || std::fabs(rate) > 0.1f))
            s_fieldOfViewRate = rate;                         // else it is at an end, or at rest
    }

    const float zoom = easeRate(s_zoomRate, s_nearerKey * zoomKeyRate, zoomKeyEase, step);
    if (s_nearerKey == 0 && std::fabs(s_zoomRate) < 0.01f)
        s_zoomRate = 0.0f;
    if (zoom != 0.0f && m_mode == Mode_FollowPlayer && !viewHeldForSeek())
        m_followDistance = clampFloat(m_followDistance * std::pow(2.0f, -zoom), *g_offsetMinDistance, 1000.0f);
}

void DemoSpectatorCamera::getPlaybackMatrixAndFOV(Mat4* out, float* fov, float interpolation)
{
    if (fov)
        *fov = 1.0f;
    if (!out)
        return;

    if (!m_playbackMode && g_system)                          // [CHOSEN, not recovered]
        easeHeldKeys(g_system->getWallClockTime());

    if (!m_playbackMode && viewHeldForSeek())                 // [CHOSEN, not recovered]
    {
        if (demoViewFrameHook)
            demoViewFrameHook(getCurrentPlayer() ? m_currentPlayerId : -1, inFirstPerson());
    }
    else if (!m_playbackMode)
    {
        // [CHOSEN, not recovered] the cinematic camera's wall-clock step (the exact time stands
        // still while the demo is paused); a mode change is a cut.
        // No system, no wall clock (a harness): every view is then a cut.
        const double now = g_system ? g_system->getWallClockTime() : 0.0;
        // A flight that is over ends before the view is worked out, so that a first-person view starts
        // whole: the player's own model and the view from his eyes in the same frame.
        if (m_focusActive && now - m_focusStart >= m_focusSeconds)
            m_focusActive = false;
        refreshLockParts(now);                                // [CHOSEN, not recovered]
        syncFirstPersonView();                                // [CHOSEN, not recovered]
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
            demoViewFrameHook(getCurrentPlayer() ? m_currentPlayerId : -1, inFirstPerson());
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
        m_awaitingPlace = false;                                  // [CHOSEN, not recovered]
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

// [CHOSEN, not recovered] The keys of the views: straight to one of them, the way nextMode gets there.
// Without a player to follow the view stays free.
void DemoSpectatorCamera::goToMode(Mode mode)
{
    if (mode == m_mode)
        return;
    if (mode == Mode_FreeCamera)
    {
        setMode(Mode_FreeCamera);
        return;
    }
    if (m_mode == Mode_FreeCamera)
    {
        nextMode();
        if (m_mode == Mode_FreeCamera)
            return;
    }
    if (mode == Mode_FollowPlayer)
        setMode(Mode_FollowPlayer);
    else if (getCurrentPlayer())
        setMode(Mode_FirstPerson);
}

// [CHOSEN, not recovered] The recentre key: the third-person view back over what it follows, undoing
// what the movement keys moved it by; locked, where the lock starts it.
void DemoSpectatorCamera::recenterFollowView()
{
    m_followShiftX = m_followHeight = m_followShiftZ = 0.0f;
    world::IPlayer* const player = getCurrentPlayer();
    if (!s_cameraLock || !m_lockApplied || !player || !player->getVehicle())
        return;
    if (demoLockPart() != demoBar::LockPart_Auto)
    {
        m_lockPoint[0] = m_lockPoint[1] = m_lockPoint[2] = 0.0f;
        return;
    }
    const Vec3& position = world::getRootParent(player->getVehicle())->getAbsolutePosition();
    const float centre[3] = { position.x - m_lockFrame.m[12], position.y - m_lockFrame.m[13],
                              position.z - m_lockFrame.m[14] };
    toAxes(m_lockFrame, centre, m_lockPoint);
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
    if (awaitPlace(player))
        return;
    // On the way there the view's end is the player's eyes, or his seat's camera, with nothing of the
    // first-person view set up yet.
    if (m_focusActive)
    {
        if (player->getVehicle() != player->getDefaultVehicle()
            || !demoSoldierView(player->getVehicle(), m_transform))
            m_transform = camera->getTransformation(0.0f);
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
    return inFirstPerson() && getCurrentPlayer() ? m_currentPlayerId : -1;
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
    const float throttle = demoKeyAxis(DemoKey_Forward, DemoKey_Back);
    const float up       = demoKeyHeld(DemoKey_Up) ? 1.0f : 0.0f;
    const float down     = demoKeyHeld(DemoKey_Down) ? 1.0f : 0.0f;
    const float sprint   = demoKeyHeld(DemoKey_Slow) ? 1.0f : 0.0f;

    m_pitch = lookY * lookStep * *g_freeCamSpeed + m_pitch;
    m_yaw   = lookX * lookStep * *g_freeCamSpeed + m_yaw;

    // [CHOSEN, not recovered] W/S move the view up and down and A/D sideways, faster from afar; the
    // mouse wheel alone sets its distance. As shipped W/S set the distance too.
    const float step = (0.2f + 0.6f * m_followDistance) * *g_offsetSpeed
                     * (1.0f - sprint * *g_offsetSlowFactor) * deltaTime;
    const float side = demoKeyAxis(DemoKey_Right, DemoKey_Left);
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

    // [CHOSEN, not recovered] the wheel's binds of the nearer and farther keys (the keys' own, held,
    // move it smoothly: holdDemoViewKeys)
    if (demoKeyTurned(DemoKey_Closer))
        m_followDistance = *g_mouseWheelFactor * m_followDistance;
    else if (demoKeyTurned(DemoKey_Farther))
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
    m_focusLift    = 0.0f;
    m_focusSeconds = focusMinSeconds;
    m_focusStart   = g_system->getWallClockTime();
    m_focusActive  = true;
    m_flight       = demoBar::Flight_Off;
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

// [CHOSEN, not recovered] What the locked view holds to (see the header). A part the followed one does not
// have gives way to Auto's.
void DemoSpectatorCamera::lockedOn(world::IPlayer* player, world::IObject* root, LockedOn& on)
{
    on.part   = demoBar::LockPart_Auto;
    on.source = lockSourceOf(player, root, on.frame, on.onFoot);
    on.aims   = on.onFoot || on.source != root;
    const int wanted = s_lockPart[on.onFoot];
    if (wanted == demoBar::LockPart_Auto)
        return;
    if (on.onFoot)
    {
        Mat4 pose;                                    // the one last drawn, in the soldier's axes
        if (!on.source->getTemplate() || on.source->getTemplate()->getClassID() != world::CID_SoldierTemplate
            || !static_cast<world::Soldier*>(on.source)->demoPartTransform(wanted, pose))
            return;
        const bool same = m_bodyPart == wanted && m_bodyPlayerId == m_currentPlayerId;
        const Mat4& body = on.source->getAbsoluteTransformation();
        m_bodyPart     = wanted;
        m_bodyPlayerId = m_currentPlayerId;
        if (wanted == demoBar::LockPart_Weapon)
        {
            // The weapon itself, place and axes, with all his animations do to it.
            on.frame.mult(pose, body);
            squareAxes(on.frame);
            on.part = wanted;
            return;
        }
        // The head and the torso keep the aim's axes, and their place is eased in the soldier's own: he
        // moves and turns as he is, and his steps do not shake the view.
        const float ease = same ? smoothFraction(bodyPartEase, m_smoothStep) : 1.0f;
        m_bodyPoint.x += (pose.m[12] - m_bodyPoint.x) * ease;
        m_bodyPoint.y += (pose.m[13] - m_bodyPoint.y) * ease;
        m_bodyPoint.z += (pose.m[14] - m_bodyPoint.z) * ease;
        for (int i = 0; i < 3; ++i)
            on.frame.m[12 + i] = body.m[i] * m_bodyPoint.x + body.m[4 + i] * m_bodyPoint.y
                               + body.m[8 + i] * m_bodyPoint.z + body.m[12 + i];
        on.part = wanted;
        return;
    }
    world::IObject* source = root;
    if (wanted != demoBar::LockPart_Vehicle)
    {
        world::IObject* const seat = player->getVehicle();
        const bool turret = wanted == demoBar::LockPart_Turret;
        world::IObject* const gun = gunToFollow(seat, root, weaponInUse(seat), turret);
        if (!gun)
            return;
        source = turret ? turretOf(gun) : gun;
    }
    on.part   = wanted;
    on.source = source;
    on.aims   = wanted == demoBar::LockPart_Muzzle;
    on.frame  = partFrame(source, wanted);
}

// [CHOSEN, not recovered] For the progress bar's box: how the followed player is now and which parts he
// has. A dead player, or none, leaves them as they were.
void DemoSpectatorCamera::refreshLockParts(double now)
{
    if (s_lockPartsClock >= 0.0 && now >= s_lockPartsClock && now - s_lockPartsClock < lockPartsEvery)
        return;
    s_lockPartsClock = now;
    world::IPlayer* const player = getCurrentPlayer();
    world::IObject* const seat = player && player->getIsAlive() ? player->getVehicle() : 0;
    if (!seat || seat == player->getFreeCamera())
        return;
    s_lockOnFoot = seat == player->getDefaultVehicle();
    world::IObject* const root = world::getRootParent(seat);
    world::IObject* const weapon = s_lockOnFoot ? 0 : weaponInUse(seat);
    s_lockPartHere[demoBar::LockPart_Turret] = s_lockOnFoot || gunToFollow(seat, root, weapon, true);
    s_lockPartHere[demoBar::LockPart_Muzzle] = s_lockOnFoot || gunToFollow(seat, root, weapon, false);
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
        LockedOn on;
        lockedOn(player, root, on);
        Mat4& frame = on.frame;
        const bool onFoot = on.onFoot;
        world::IObject* const source = on.source;
        const bool aims = on.aims;
        m_lockSourceFrame = frame;
        m_lockTilt = s_lockTilt;
        const float aim = m_lockTilt ? 0.0f : levelAxes(frame, aims);
        const bool sameThing = same && m_lockTemplate == root->getTemplate() && m_lockOnFoot == onFoot;
        if (!sameThing || m_lockPart != on.part)
        {
            // The lock goes on, or on another player, vehicle or part. Going on, or to another part, it
            // leaves the view's direction as it is, and Auto its place too; after that the view keeps its
            // angles to what it follows, and its point too between soldiers and between the same seats of
            // the same vehicle type. A part that was chosen is the point itself, until W/A/S/D move it.
            const bool sameKind = m_lockApplied && m_lockOnFoot == onFoot && m_lockPart == on.part
                && (onFoot || (m_lockTemplate == root->getTemplate() && m_lockSourceTemplate == source->getTemplate()));
            if (!m_lockApplied || sameThing)
            {
                float direction[3];
                if (m_lockApplied)
                    lockDirection(m_lockFrame, m_yaw, m_pitch, m_lockAim, direction);
                else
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
                if (on.part != demoBar::LockPart_Auto)
                    m_lockPoint[0] = m_lockPoint[1] = m_lockPoint[2] = 0.0f;
                m_lockAdjust = Mat4::getIdentity();
            }
            m_lockApplied      = true;
            m_lockOnFoot       = onFoot;
            m_lockPart         = on.part;
            m_lockPlayerId     = m_currentPlayerId;
            m_lockTemplate     = root->getTemplate();
            m_smoothOrbitValid = false;
        }
        else if (!onFoot && m_lockSource.get() && m_lockSource.get() != source)
        {
            // The same seat took another weapon: the same axes and point, held from the new one.
            Mat4 was = partFrame(m_lockSource.get(), on.part);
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
    if (awaitPlace(player))                                   // [CHOSEN, not recovered]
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

// [CHOSEN, not recovered] True while nothing that stops a bullet stands between the two points; `own` is
// the player's soldier or vehicle itself.
static bool pointInSight(const Vec3& from, const Vec3& to, world::IObject* own)
{
    if (!world::objectManager)
        return true;
    const Vec3 direction = { to.x - from.x, to.y - from.y, to.z - from.z };
    world::IObject* hitObject = 0;
    Vec3 hitPoint = { 0.0f, 0.0f, 0.0f };
    Vec3 hitNormal = { 0.0f, 0.0f, 0.0f };
    int hitPart = 0;
    world::ProjectileVsTargetPredicator predicator(0x100u, 8u, own, 0);
    return !world::objectManager->intersectLine(hitObject, hitPoint, hitNormal, hitPart, from, direction,
                                                &predicator, true, false, false, true, 0u);
}

// [CHOSEN, not recovered] Space in the free camera (see the header). The candidates are the players
// updateSpectateTarget would follow: alive, in a vehicle (a soldier on foot is his own). The one
// nearest the middle of the view wins, where a nearer player may be further off it than a distant one,
// and one in sight further than one behind a wall or a hill (all are in sight while the players show
// through walls). The follow view's orbit is set so that its eye lies on the line from the player to the
// camera, which keeps the flight short and its turn small.
bool DemoSpectatorCamera::focusPlayerInView()
{
    const Vec3 eye = { m_transform.m[12], m_transform.m[13], m_transform.m[14] };
    float forward[3] = { m_transform.m[8], m_transform.m[9], m_transform.m[10] };
    normaliseVector(forward);

    // How far the picture's edge lies from its middle, against the original field of view (one radian
    // from top to bottom): a narrower one brings the players closer and spreads them out.
    const float zoom = std::tan(0.5f) / std::tan(0.5f * demoFieldOfViewScale());
    const float degrees = 180.0f / 3.14159265f;
    const bool throughWalls = demoPlayersThroughWalls();
    float bestCost = 0.0f;
    int best = -1;
    for (int id = 0; id < 256; ++id)
    {
        world::IPlayer* const player = world::playerManager->getPlayerFromId(id);
        if (!player || !player->getIsAlive() || !player->getVehicle())
            continue;
        if (m_mode != Mode_FreeCamera && id == m_currentPlayerId)     // following him: another one
            continue;
        world::IObject* const root = world::getRootParent(player->getVehicle());
        const bool onFoot = root == player->getDefaultVehicle();
        Vec3 middle = root->getAbsolutePosition();
        if (onFoot)
            middle.y += focusSoldierHeight;
        const float to[3] = { middle.x - eye.x, middle.y - eye.y, middle.z - eye.z };
        const float distance = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        const float ahead = to[0] * forward[0] + to[1] * forward[1] + to[2] * forward[2];
        if (distance < 0.5f || ahead <= 0.0f)
            continue;
        float radius = onFoot ? focusSoldierRadius : focusVehicleShare * root->getVisualBoundingRadius();
        if (radius < focusSoldierRadius)
            radius = focusSoldierRadius;

        const float aside = std::sqrt(clampFloat(distance * distance - ahead * ahead, 0.0f, distance * distance));
        const float angle = std::atan2(aside * zoom, ahead) * degrees;
        const float size  = std::atan2(radius * zoom, distance) * degrees;
        const float away  = distance / zoom;
        if (angle - size > focusConeDegrees + focusNearConeDegrees / (1.0f + away / focusNearMetres))
            continue;
        // Within his own size the angle counts a quarter, so that of two players side by side the one in
        // the middle still wins.
        float cost = angle - 0.75f * (angle < size ? angle : size)
                   + focusDoublingDegrees * std::log(1.0f + away / focusCloseMetres) / std::log(2.0f);
        if (best >= 0 && cost >= bestCost)
            continue;
        if (!throughWalls)
        {
            Vec3 top = middle;
            top.y += onFoot ? focusSoldierHead : 0.5f * radius;     // a vehicle's roof
            if (!pointInSight(eye, middle, root) && !pointInSight(eye, top, root))
                cost += focusHiddenDegrees;
            if (best >= 0 && cost >= bestCost)
                continue;
        }
        bestCost = cost;
        best = id;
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
    m_focusLift    = 0.0f;                        // nothing stands between: the player was in view
    m_focusStart   = g_system->getWallClockTime();
    m_focusActive  = true;
    m_flight       = demoBar::Flight_Off;         // this one is always the same
    return true;
}

// [CHOSEN, not recovered] Eases m_transform (the player's view, worked out this frame) in from
// m_focusFrom, or takes the overhead flight's step (overheadSteps): the place along a straight line, or an arc over it (m_focusLift), the turn the shorter
// way round, both slow at the start and at the end. The view moves with its player, so the flight ends
// on him wherever he went.
void DemoSpectatorCamera::applyFocusTransition(double now)
{
    if (m_mode == Mode_FreeCamera || !getCurrentPlayer() || m_focusSeconds <= 0.0f)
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

    // The two ends of the blend: the whole flight's, or the overhead flight's step's.
    Mat4 start = m_focusFrom;
    Mat4 end = m_transform;
    if (m_flight == demoBar::Flight_Overhead)
    {
        if (!getCurrentPlayer()->getVehicle())
        {
            m_focusActive = false;
            return;
        }
        OverheadStep steps[overheadMaxSteps];
        const int count = overheadSteps(m_overheadScale, m_overheadTop, m_overheadFrom, m_overheadPan, steps);
        float into = static_cast<float>(now - m_focusStart);
        int at = 0;
        while (at < count - 1 && into >= steps[at].seconds)
            into -= steps[at++].seconds;
        const OverheadStep& step = steps[at];
        t = clampFloat(into / step.seconds, 0.0f, 1.0f);
        if (step.kind == OverheadStep::Rise)
        {
            overheadView(0.0f, step.toHeight, end);
        }
        else if (step.kind == OverheadStep::Drop)
        {
            overheadView(1.0f, step.fromHeight, start);
        }
        else
        {
            const float eased = step.kind == OverheadStep::Rest ? t : smoothStep(t);
            const float across = step.kind == OverheadStep::Pan ? eased : step.arrived ? 1.0f : 0.0f;
            // By ratio: each jump looks as long as the next.
            const float height = step.fromHeight * std::pow(step.toHeight / step.fromHeight, eased);
            Mat4 view;
            overheadView(across, height, view);
            m_transform = view;
            return;
        }
    }
    const float s = smoothStep(t);

    Mat4 blended = m_transform;
    rowsFromQuat(slerp(quatFromRows(start), quatFromRows(end), s), blended);
    for (int i = 12; i < 15; ++i)
        blended.m[i] = start.m[i] + (end.m[i] - start.m[i]) * s;
    if (m_flight == demoBar::Flight_Jump || m_flight == demoBar::Flight_Straight)
    {
        blended.m[13] += m_focusLift * 4.0f * s * (1.0f - s);
        // Above the ground on the way; at both ends the view is where its player's is, a tunnel's or a
        // cellar's included.
        if (world::heightmapCluster)
        {
            const float ground = reinterpret_cast<world::IHeightmapCluster*>(world::heightmapCluster)
                                     ->getHeightInWorldCoords(blended.m[12], blended.m[14]) + flightGroundGap;
            const float weight = clampFloat(8.0f * (s < 0.5f ? s : 1.0f - s), 0.0f, 1.0f);
            if (ground > blended.m[13])
                blended.m[13] += (ground - blended.m[13]) * weight;
        }
    }
    // Into a first-person view: over once the view is about to go through the player's head.
    if (m_mode == Mode_FirstPerson && t > 0.5f)
    {
        float left = 0.0f;
        for (int i = 12; i < 15; ++i)
            left += (m_transform.m[i] - blended.m[i]) * (m_transform.m[i] - blended.m[i]);
        if (left < flightEyeReach * flightEyeReach)
            m_focusSeconds = 0.0f;                // the next view ends it
    }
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
    const float side    = demoKeyAxis(DemoKey_Right, DemoKey_Left);
    const float forward = demoKeyAxis(DemoKey_Forward, DemoKey_Back);
    const bool  up      = demoKeyHeld(DemoKey_Up);
    const bool  down    = demoKeyHeld(DemoKey_Down);
    // As PR's sprint: the fast key, or forward pressed twice; fast holds while forward does.
    const bool  fast    = demoKeyHeld(DemoKey_Fast)
                       || demoKeyTappedTwice(DemoKey_Forward, g_system ? g_system->getWallClockTime() : 0.0);

    float speed = *g_camNormalSpeed;
    if (demoKeyHeld(DemoKey_Slow))
    {
        speed = *g_camSlowSpeed;
        m_freeFast = false;
    }
    else if (fast || (m_freeFast && forward > 0.0f))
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
    const float lookPace = s_fieldOfView < fieldOfViewFullLook ? s_fieldOfView / fieldOfViewFullLook : 1.0f;
    const float lookRate = 100.0f * lookPace * lookStep / deltaTime;   // the sample's whole mouse movement as a rate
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
