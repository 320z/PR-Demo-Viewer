// [CHOSEN, not recovered] OpenBF2 addition, not in BF2.exe or the ELF: what happened when in the
// playing demo, for the markers of the demo progress bar.
//
// The demo is the server's stream to a recording connection, so it carries no list of events: the
// timeline is filled while the demo plays (and while a seek fast-forwards it) from the same packets
// the world applies - control point owners, vehicle hit points, kill events. A rewind replays the
// stream; an event seen again within half a second is the same one and is dropped. GameClient runs
// a fast pass to the end and back when a demo opens, so the bar has every marker from the start.

#ifndef GAME_DEMORECORDER_DEMOTIMELINE_H
#define GAME_DEMORECORDER_DEMOTIMELINE_H

#include <map>
#include <set>
#include <string>
#include <vector>

namespace dice {
namespace hfe {

class DemoRecorder;
namespace world { class IObject; }

struct DemoTimelineEvent
{
    enum Kind
    {
        Capture     = 0,   // a control point taken: team = the new owner
        Neutralize  = 1,   // a control point lost to neutral: team = the team that lost it
        VehicleLost = 2,   // a vehicle destroyed: team = the vehicle's team
        Kill        = 3,   // a kill event, when the victim is shot down: player = killer (-1 for
                           // none), other = victim
        Death       = 4    // a player dead for good, at once or when nobody revived him in time:
                           // player = victim
    };

    int kind;
    int tick;              // world ticks since the demo's first timed frame
    int team;              // see the kinds; Kill and Death: the victim's team
    int playerId;
    int otherId;
    std::string playerName;
    std::string otherName;
    std::string label;     // Capture/Neutralize: the control point's name key
    unsigned int templateId;       // VehicleLost: the vehicle; Kill: the weapon
    unsigned int otherTemplateId;  // Kill: the killer's vehicle
};

class DemoTimeline
{
public:
    enum Prepass { Prepass_NotStarted, Prepass_ToEnd, Prepass_ToStart, Prepass_Done };

    static DemoTimeline& get();

    // A demo opened for playback: forget the last one. end() when it closes.
    void begin(DemoRecorder* recorder);
    void end(DemoRecorder* recorder);
    // The world was reset for a rewind: the objects seen so far are gone.
    void worldReset();
    // While a checkpoint restore rebuilds the world nothing is an event: the stream's opening
    // frames bring the demo start's state, the checkpoint then sets the capture's (owners, wrecks),
    // and that difference is no capture or loss. The hooks still mark objects seen.
    void hold(bool on) { m_holding = on; }

    // A demo is open for playback.
    bool active() const;
    // World ticks since the demo's first timed frame, or -1 when no demo plays or its clock has not
    // synced yet (the initial state).
    int now() const;
    void add(const DemoTimelineEvent& event);

    // The first network update of an object is its starting state, not a change: true once the
    // object was seen before, and marks it seen.
    bool seenBefore(const void* object);
    // The last team (1 or 2) seen using a vehicle, 0 for none.
    void rememberTeam(const void* object, int team);
    int rememberedTeam(const void* object) const;

    const std::vector<DemoTimelineEvent>& events() const { return m_events; }
    unsigned int version() const { return m_version; }

    Prepass prepass() const { return m_prepass; }
    void setPrepass(Prepass state) { m_prepass = state; }
    bool preparing() const { return m_prepass == Prepass_ToEnd || m_prepass == Prepass_ToStart; }

private:
    DemoTimeline();

    DemoRecorder* m_recorder;
    std::vector<DemoTimelineEvent> m_events;   // in tick order
    std::set<const void*> m_seen;
    std::map<const void*, int> m_lastTeam;
    unsigned int m_version;
    Prepass m_prepass;
    bool m_holding;
};

// What the viewer takes for a vehicle: a root object with a seat and a vehicle HUD, not a soldier and not
// one of the containers a soldier rides in (ladder, zipline, rope, parachute).
bool demoIsVehicle(world::IObject* object);

// The hooks; each does nothing unless a demo plays with its clock synced.
// ControlPointNetworkable::setNetUpdate: oldTeam is -2 when the update did not carry the owner.
void demoTimelineControlPoint(world::IObject* controlPoint, int oldTeam, int newTeam);
// SimpleObjectNetworkable::setNetUpdate, around the hit points: a vehicle that became destroyed.
void demoTimelineArmor(world::IObject* object, bool wasDestroyed, bool isDestroyed);
// KilledByEvent::executeClient. killerValid is the event's killer flag.
void demoTimelineKill(int killerId, bool killerValid, int victimId, unsigned int weaponTemplateId,
                      unsigned int vehicleTemplateId);
// GameClient's remote player-killed event.
void demoTimelineDeath(int victimId);

} // namespace hfe
} // namespace dice

#endif // GAME_DEMORECORDER_DEMOTIMELINE_H
