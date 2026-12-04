// [CHOSEN, not recovered] OpenBF2 addition: the demo timeline, see the header.

#include "DemoTimeline.h"

#include "DemoRecorder.h"
#include "../Objects/IObject.h"
#include "../Objects/IObjectTemplate.h"
#include "../Objects/IPlayer.h"
#include "../Objects/IControlPointTemplate.h"
#include "../../Core/Ids.h"
#include "../../Core/System.h"                      // WorldPref::getTickCount
#include "../../Scene/Object/PlayerManager.h"
#include "../../Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"

#include <algorithm>
#include <cstdlib>

namespace dice {
namespace hfe {

namespace {
// Two sightings of the same event this close are one event replayed by a rewind.
const int sameEventTicks = 15;

bool sameEvent(const DemoTimelineEvent& a, const DemoTimelineEvent& b)
{
    return a.kind == b.kind && a.team == b.team && a.playerId == b.playerId
        && a.otherId == b.otherId && a.templateId == b.templateId && a.label == b.label
        && std::abs(a.tick - b.tick) <= sameEventTicks;
}

bool earlier(const DemoTimelineEvent& event, int tick) { return event.tick < tick; }

DemoTimelineEvent makeEvent(DemoTimelineEvent::Kind kind, int tick)
{
    DemoTimelineEvent event;
    event.kind = kind;
    event.tick = tick;
    event.team = 0;
    event.playerId = -1;
    event.otherId = -1;
    event.templateId = 0;
    event.otherTemplateId = 0;
    return event;
}

// The vehicles a marker is for: a root object with a seat and a vehicle HUD, not a soldier and not
// one of the containers a soldier rides in (ladder, zipline, rope, parachute).
bool isVehicle(world::IObject* object)
{
    if (!object || object->getParent())
        return false;
    if (!object->queryInterface(world::IID_IPlayerControlObject))
        return false;
    world::IObjectTemplate* const objectTemplate =
        const_cast<world::IObjectTemplate*>(object->getTemplate());
    if (!objectTemplate)
        return false;
    switch (objectTemplate->getClassID())
    {
    case world::CID_SoldierTemplate:
    case world::CID_LadderContainerTemplate:
    case world::CID_ZiplineContainerTemplate:
    case world::CID_GrapplingHookRopeContainerTemplate:
    case world::CID_ParachuteTemplate:
        return false;
    default:
        break;
    }
    return objectTemplate->queryComponent(world::IID_IVehicleHudCompTemplate) != 0;
}
} // namespace

DemoTimeline::DemoTimeline()
    : m_recorder(0)
    , m_version(0)
    , m_prepass(Prepass_NotStarted)
    , m_holding(false)
{
}

DemoTimeline& DemoTimeline::get()
{
    static DemoTimeline timeline;
    return timeline;
}

void DemoTimeline::begin(DemoRecorder* recorder)
{
    m_recorder = recorder;
    m_events.clear();
    m_seen.clear();
    m_lastTeam.clear();
    m_prepass = Prepass_NotStarted;
    ++m_version;
}

void DemoTimeline::end(DemoRecorder* recorder)
{
    if (m_recorder != recorder)
        return;
    m_recorder = 0;
    m_events.clear();
    m_seen.clear();
    m_lastTeam.clear();
    m_prepass = Prepass_NotStarted;
    ++m_version;
}

void DemoTimeline::worldReset()
{
    m_seen.clear();
    m_lastTeam.clear();
}

bool DemoTimeline::active() const
{
    return m_recorder && m_recorder->isOpenForPlayback();
}

int DemoTimeline::now() const
{
    if (!m_recorder || !m_recorder->isOpenForPlayback() || !m_recorder->playbackTickSynced
        || m_recorder->progressFirstTick < 0)
        return -1;
    const int tick = WorldPref::getTickCount() - m_recorder->progressFirstTick;
    return tick < 0 ? 0 : tick;
}

void DemoTimeline::add(const DemoTimelineEvent& event)
{
    if (m_holding)
        return;
    std::vector<DemoTimelineEvent>::iterator it =
        std::lower_bound(m_events.begin(), m_events.end(), event.tick - sameEventTicks, earlier);
    for (std::vector<DemoTimelineEvent>::iterator scan = it;
         scan != m_events.end() && scan->tick <= event.tick + sameEventTicks; ++scan)
    {
        if (sameEvent(*scan, event))
            return;
    }
    // After the events of the same tick, so they keep their arrival order.
    while (it != m_events.end() && it->tick <= event.tick)
        ++it;
    m_events.insert(it, event);
    ++m_version;
}

bool DemoTimeline::seenBefore(const void* object)
{
    return !m_seen.insert(object).second;
}

void DemoTimeline::rememberTeam(const void* object, int team)
{
    m_lastTeam[object] = team;
}

int DemoTimeline::rememberedTeam(const void* object) const
{
    std::map<const void*, int>::const_iterator it = m_lastTeam.find(object);
    return it == m_lastTeam.end() ? 0 : it->second;
}

void demoTimelineControlPoint(world::IObject* controlPoint, int oldTeam, int newTeam)
{
    DemoTimeline& timeline = DemoTimeline::get();
    if (!timeline.active() || !controlPoint)
        return;
    // Seen even before the clock syncs: the initial state is the starting owner, not a change.
    const bool seen = timeline.seenBefore(controlPoint);
    const int tick = timeline.now();
    if (tick < 0 || !seen || oldTeam == -2 || oldTeam == newTeam)
        return;

    DemoTimelineEvent event = makeEvent(newTeam == 0 ? DemoTimelineEvent::Neutralize
                                                     : DemoTimelineEvent::Capture, tick);
    event.team = newTeam == 0 ? oldTeam : newTeam;
    if (world::IControlPointTemplate* const pointTemplate =
            static_cast<world::IControlPointTemplate*>(
                const_cast<world::IObjectTemplate*>(controlPoint->getTemplate())
                    ->queryInterface(world::IID_IControlPointTemplate)))
        event.label = pointTemplate->getControlPointName();
    timeline.add(event);
}

void demoTimelineArmor(world::IObject* object, bool wasDestroyed, bool isDestroyed)
{
    DemoTimeline& timeline = DemoTimeline::get();
    if (!timeline.active() || !object)
        return;
    const bool seen = timeline.seenBefore(object);   // as demoTimelineControlPoint
    if (!isVehicle(object))
        return;
    world::IPlayerControlObject* const pco = static_cast<world::IPlayerControlObject*>(
        object->queryInterface(world::IID_IPlayerControlObject));
    // A client vehicle's team is its occupants', else the default team its spawner gave it, which
    // a vehicle already in the world when the recording began may never have received; the team
    // last seen in it stands in for that.
    const int current = pco->getTeam();
    if (current == 1 || current == 2)
        timeline.rememberTeam(object, current);
    const int tick = timeline.now();
    if (tick < 0 || !seen || wasDestroyed || !isDestroyed)
        return;

    DemoTimelineEvent event = makeEvent(DemoTimelineEvent::VehicleLost, tick);
    // The vehicle's own side: its spawner's team, else the last team seen using it.
    int team = pco->getDefaultTeam();
    if (team != 1 && team != 2)
        team = timeline.rememberedTeam(object);
    if (team != 1 && team != 2)
        team = current;
    event.team = team;
    event.templateId = object->getTemplate()->getId();
    timeline.add(event);
}

void demoTimelineKill(int killerId, bool killerValid, int victimId, unsigned int weaponTemplateId,
                      unsigned int vehicleTemplateId)
{
    DemoTimeline& timeline = DemoTimeline::get();
    const int tick = timeline.now();
    if (tick < 0)
        return;
    world::IPlayer* const victim = world::playerManager->getPlayerFromId(victimId);
    world::IPlayer* const killer =
        killerValid ? world::playerManager->getPlayerFromId(killerId) : 0;

    DemoTimelineEvent event = makeEvent(DemoTimelineEvent::Kill, tick);
    event.playerId = killer ? killerId : -1;
    event.otherId = victimId;
    if (killer)
        event.playerName = killer->getName();
    if (victim)
    {
        event.otherName = victim->getName();
        event.team = victim->getTeam();
    }
    event.templateId = weaponTemplateId;
    event.otherTemplateId = vehicleTemplateId;
    timeline.add(event);
}

void demoTimelineDeath(int victimId)
{
    DemoTimeline& timeline = DemoTimeline::get();
    const int tick = timeline.now();
    if (tick < 0)
        return;
    world::IPlayer* const victim = world::playerManager->getPlayerFromId(victimId);
    if (!victim)
        return;

    DemoTimelineEvent event = makeEvent(DemoTimelineEvent::Death, tick);
    event.playerId = victimId;
    event.playerName = victim->getName();
    event.team = victim->getTeam();
    timeline.add(event);
}

} // namespace hfe
} // namespace dice
