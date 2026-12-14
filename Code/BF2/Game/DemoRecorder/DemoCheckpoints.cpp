// [CHOSEN, not recovered] OpenBF2 addition: demo checkpoints. See DemoCheckpoints.h.

#include "DemoCheckpoints.h"

#include "../../Core/Debug.h"
#include "../../Core/Ids.h"
#include "../../Core/System.h"                          // g_system, WorldPref
#include "../../IO/BitStream.h"
#include "../../IO/Network/INetworkable.h"
#include "../../IO/Network/INetworkableObject.h"
#include "../../IO/Network/NetworkManager.h"
#include "../../IO/Network/NetworkableBase.h"
#include "../../IO/Network/NetworkableInfo.h"
#include "../../Math/Mat4.h"                            // getRotationZXY
#include "../../Scene/Object/PlayerManager.h"
#include "../../Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "../Common/CreateObjectEvent.h"
#include "../Common/GameEvent.h"
#include "../Common/GameEventManager.h"
#include "../GameEvents/BeginRoundEvent.h"
#include "../GameEvents/CommanderEvent.h"
#include "../GameEvents/CreatePlayerEvent.h"
#include "../GameEvents/EnterVehicleEvent.h"
#include "../GameEvents/GrapplingHookContainerCreateEvent.h"
#include "../GameEvents/GrapplingHookCreateEvent.h"
#include "../GameEvents/HandlePickupEvent.h"
#include "../GameEvents/StickyProjectileEvent.h"
#include "../GameEvents/VoipOnOffEvent.h"
#include "../GameLogic/SpawnSystem/SpawnManager.h"
#include "../GameLogic/SquadManager/SquadManager.h"
#include "../GameServer/ServerSettings.h"
#include "../IGameClient.h"
#include "../IGameLogic.h"
#include "../Objects/Game/GrapplingHookRope.h"
#include "../Objects/Game/GrapplingHookRopeContainer.h"
#include "../Objects/Game/KitTemplate.h"
#include "../Objects/Game/StickyProjectileManager.h"
#include "../Objects/Game/Zipline.h"
#include "../Objects/IObject.h"
#include "../Objects/IObjectTemplate.h"
#include "../Objects/IPlayer.h"
#include "../Objects/ISoldier.h"
#include "../Objects/IObjectComponent.h"
#include "../Objects/GameLogicComp/IArmorGLComp.h"
#include "../Objects/Game/Soldier.h"
#include "../Objects/Projectiles/GenericProjectile.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <typeinfo>
#include <map>
#include <set>

namespace dice {
namespace hfe {

extern IBase* spawnManager;                             // Core/Globals.cpp
extern IBase* squadManager;                             // Core/Globals.cpp

// The rope, zipline and rope-container fields the server's join reads, opened to checkpoints the
// way those classes open them to ServerConnection.
struct DemoCheckpointObjectAccess
{
    static GameEvent* ropeCreate(world::GrapplingHookRope* rope, unsigned short netId)
    {
        return new GrapplingHookCreateEvent(netId, rope->m_ownerPlayerId, rope->m_creationScalar,
                                            rope->m_creationPosition, rope->m_creationDirection);
    }
    static Vec3 ziplineEnd(const world::Zipline* zipline) { return zipline->m_endPoint; }
    static GameEvent* containerCreate(world::IPlayer* player,
                                      const world::GrapplingHookRopeContainer* container)
    {
        if (!container->m_rope)
            return 0;
        return new GrapplingHookContainerCreateEvent(player->getId(),
                                                     container->m_rope->m_networkableId,
                                                     container->m_segmentIndex,
                                                     container->m_entryAngle);
    }
};

namespace {

// Sizes of the two scratch streams. A 100-player round serializes to well under these.
const unsigned int kEventStreamBytes = 4u << 20;
const unsigned int kGhostStreamBytes = 16u << 20;

// ServerConnection::clientSendPlayerDatabase for a connection with no player of its own: every
// player is announced. (The joining player's UnlockEvent has no counterpart in a demo.)
void collectPlayerDatabase(std::vector<GameEvent*>& out)
{
    const std::list<world::IPlayer*>& players = world::playerManager->getPlayers();
    for (std::list<world::IPlayer*>::const_iterator it = players.begin(); it != players.end(); ++it)
        out.push_back(new CreatePlayerEvent(*it, true));
}

// ServerConnection::clientSendDatabase phases A-C, E, F and H (phase G, the static ghosts, is the
// ghost half of the checkpoint), run against the client world. Where the server asserts (std::abort),
// the checkpoint leaves the item out instead.
void collectDatabase(std::vector<GameEvent*>& out)
{
    // Phase A: create events for dynamic descriptors.
    std::map<unsigned short, io::NetworkableDescriptor*>& descMap =
        io::networkManager->getDescriptorMap();
    for (std::map<unsigned short, io::NetworkableDescriptor*>::iterator it = descMap.begin();
         it != descMap.end(); ++it)
    {
        if (!it->second->addedToNetwork)
            continue;
        if (it->second->properties.empty() || it->second->properties[0].networkables.empty())
            continue;
        io::INetworkable* const descNetworkable = it->second->properties[0].networkables[0];
        io::INetworkableObject* const networkableObject =
            descNetworkable ? descNetworkable->m_networkableObject : 0;
        world::IObject* const object = networkableObject ? networkableObject->m_object : 0;
        if (!object)
            continue;

        io::INetworkable* const networkable = object->getNetworkable();
        if (!networkable || networkable->m_networkableInfo->getForceNetworkableId()
            || (object->getFlags() & 0x20))
            continue;

        const world::IObjectTemplate* const templ = object->getTemplate();
        if (!templ)
            continue;
        if (networkable->m_networkableId <= 0x281)
            continue;

        const unsigned int classId = templ->getClassID();
        if (classId == world::CID_KitTemplate)
        {
            out.push_back(new CreateKitEvent(
                templ->getId(), networkable->m_networkableId,
                world::kitCreationIndex(object), world::kitChosenUnlockLevel(object),
                object->getAbsolutePosition()));
            continue;
        }

        int defTeam = 0;
        for (world::IObject* p = object; p; p = p->getParent())
        {
            world::IPlayerControlObject* const pco = static_cast<world::IPlayerControlObject*>(
                p->queryInterface(world::IID_IPlayerControlObject));
            if (pco)
            {
                defTeam = pco->getDefaultTeam();
                break;
            }
        }

        if (classId == world::CID_GrapplingHookRopeTemplate)
        {
            world::GrapplingHookRope* const rope = static_cast<world::GrapplingHookRope*>(object);
            Vec3 ropeRotation;
            float ropeZ, ropeX, ropeY;
            getRotationZXY(object->getParent() ? object->getRelativeTransformation()
                                               : object->getAbsoluteTransformation(),
                           ropeZ, ropeX, ropeY);
            ropeRotation.x = -ropeY;
            ropeRotation.y = -ropeX;
            ropeRotation.z = -ropeZ;
            out.push_back(new CreateObjectEvent(templ->getId(), networkable->m_networkableId,
                                                defTeam, object->getAbsolutePosition(),
                                                ropeRotation));
            out.push_back(DemoCheckpointObjectAccess::ropeCreate(rope, networkable->m_networkableId));
            continue;
        }

        if (classId == world::CID_ZiplineTemplate)
        {
            const world::Zipline* const zipline = static_cast<const world::Zipline*>(object);
            out.push_back(new CreateObjectEvent(templ->getId(), networkable->m_networkableId,
                                                defTeam, object->getAbsolutePosition(),
                                                DemoCheckpointObjectAccess::ziplineEnd(zipline)));
            continue;
        }

        const Vec3 position = object->getAbsolutePosition();
        Vec3 rotation;
        float rotZ, rotX, rotY;
        getRotationZXY(object->getParent() ? object->getRelativeTransformation()
                                           : object->getAbsoluteTransformation(),
                       rotZ, rotX, rotY);
        rotation.x = -rotY;
        rotation.y = -rotX;
        rotation.z = -rotZ;
        out.push_back(new CreateObjectEvent(templ->getId(), networkable->m_networkableId, defTeam,
                                            position, rotation));
    }

    // Phase B: per-player associations.
    const std::list<world::IPlayer*>& players = world::playerManager->getPlayers();
    for (std::list<world::IPlayer*>::const_iterator it = players.begin(); it != players.end(); ++it)
    {
        world::IPlayer* const player = *it;
        world::IObject* const defVeh = player->getDefaultVehicle();
        if (defVeh && defVeh->getNetworkable())
        {
            out.push_back(new EnterVehicleEvent(
                player->getId(), defVeh->getNetworkable()->m_networkableId, true));
            if (defVeh->getTemplate()->getClassID() == world::CID_SoldierTemplate
                && !(defVeh->getFlags() & 0x20))
            {
                world::ISoldier* const soldier = static_cast<world::ISoldier*>(
                    defVeh->queryInterface(world::IID_ISoldier));
                world::IObject* const kit = soldier
                    ? reinterpret_cast<world::IObject*>(soldier->getKit()) : 0;
                if (kit && !(kit->getFlags() & 0x20) && kit->getNetworkable())
                    out.push_back(new HandlePickupEvent(
                        static_cast<unsigned char>(player->getId()),
                        kit->getNetworkable()->m_networkableId,
                        defVeh->getNetworkable()->m_networkableId));
            }
        }

        world::IObject* const veh = player->getVehicle();
        if (veh && veh != defVeh)
        {
            const unsigned int vehClass = veh->getTemplate()->getClassID();
            if (vehClass == world::CID_GrapplingHookRopeContainerTemplate)
            {
                const world::GrapplingHookRopeContainer* const container =
                    static_cast<const world::GrapplingHookRopeContainer*>(veh);
                if (GameEvent* const event =
                        DemoCheckpointObjectAccess::containerCreate(player, container))
                    out.push_back(event);
            }
            else if (vehClass != world::CID_FreeCameraTemplate
                     && vehClass != world::CID_LadderContainerTemplate
                     && vehClass != world::CID_ZiplineContainerTemplate)
            {
                if (player->getDefaultVehicle() && !(veh->getFlags() & 0x20) && veh->getNetworkable())
                    out.push_back(new EnterVehicleEvent(
                        player->getId(), veh->getNetworkable()->m_networkableId, false));
            }
        }

        out.push_back(new VoipOnOffEvent(player->getId(), player->getVoipEnabled()));
        if (player->getIsCommander())
            out.push_back(new CommanderEvent(
                static_cast<CommanderEvent::CommanderEventTypes>(3), player->getTeam(),
                player->getId()));
    }

    // Phase C: sticky projectiles with a live parent link.
    if (world::stickyProjectileManager)
    {
        const std::set<world::GenericProjectile*>& sticky =
            world::stickyProjectileManager->getAllStickyProjectiles();
        for (std::set<world::GenericProjectile*>::const_iterator it = sticky.begin();
             it != sticky.end(); ++it)
        {
            world::GenericProjectile* const projectile = *it;
            if (projectile->getParent())
            {
                const Mat4& transform = projectile->getStickTransformation();
                world::IObject* const target = projectile->getStickOnParent();
                out.push_back(new StickyProjectileEvent(projectile, target, transform));
            }
        }
    }

    // Phase E: spawn groups.
    if (spawnManager)
        static_cast<SpawnManager*>(spawnManager)->collectSpawnGroupCreateEvents(out);

    // Phase F: the round state.
    out.push_back(new BeginRoundEvent(gameLogic->getBeginRoundState(),
                                      gameLogic->getNextStateChangeAtTick(),
                                      serverSettings ? serverSettings->getNoVehicles() : false,
                                      true));

    // GameServer::clientSendDatabase: the squad names and privacy, after the database.
    if (squadManager)
        static_cast<SquadManager*>(squadManager)->collectSquadManagerStateEvents(out);

    // Phase H: close the database.
    out.push_back(new PostRemoteEvent(ECNetwork, 4, false, 0, 0, 0.0f));
}

// GameServer::clientSendDatabaseComplete for the recording connection.
void collectDatabaseComplete(std::vector<GameEvent*>& out)
{
    out.push_back(new PostRemoteEvent(ECNetwork, 3, false, 0, 0, 0.0f));
    int gameStatus = gameLogic->getGameStatus();
    out.push_back(new PostRemoteEvent(ECGameLogic, 1, false, &gameStatus, 4, 0.0f));
}

// Networkables whose received state the client writes into the object rather than into the update
// ring: a destroyable object's hit points, a free camera's transform, and a vehicle's position after a
// respawn the client applies without a network update (a respawned vehicle keeps its last field
// position in the ring). For these the capture first takes the server's own
// snapshot of the object, updateStateMask, into the ring. Identified by class name because two
// headers declare FreeCameraNetworkable; updateStateMask is virtual on INetworkable.
bool stateLivesInObject(io::INetworkable* networkable)
{
    const char* const name = typeid(*networkable).name();
    return std::strstr(name, "DestroyableObjectNetworkable")
        || std::strstr(name, "FreeCameraNetworkable")
        || std::strstr(name, "PlayerControlObjectNetworkable");
}

void prepareReadStream(io::BitStream& stream, unsigned char* data, unsigned int bytes)
{
    stream.setBuffer(data, bytes);
    stream.m_readBitPos      = 0;
    stream.m_bitPos          = 0;
    stream.m_readWriteSwitch = 1;
}

}

bool captureDemoCheckpoint(DemoCheckpoint& out, int tick, const DemoRecorder::StreamPosition& stream,
                           GameEventManager* events, std::string& why)
{
    if (!events || !io::networkManager || !world::playerManager || !gameLogic)
    {
        why = "the connection or a manager is missing";
        return false;
    }
    if (!events->m_pendingRecvBlocks.empty())
    {
        why = "an event block is waiting for an earlier one";
        return false;
    }

    out = DemoCheckpoint();
    out.tick = tick;
    out.stream = stream;
    out.nextRecvBlockIndex = events->m_nextRecvBlockIndex;

    // The database, serialized as on the wire.
    std::vector<GameEvent*> list;
    collectPlayerDatabase(list);
    collectDatabase(list);
    collectDatabaseComplete(list);
    {
        io::BitStream writer(kEventStreamBytes);
        bool ok = true;
        for (size_t i = 0; i < list.size(); ++i)
        {
            if (ok && !list[i]->serialize(&writer))
                ok = false;
            list[i]->release();
        }
        if (!ok || writer.m_error)
        {
            why = "an event did not serialize";
            return false;
        }
        const unsigned int bytes = (writer.m_bitPos + 7) / 8;
        out.events.assign(writer.getBuffer(), writer.getBuffer() + bytes);
        out.eventCount = static_cast<unsigned int>(list.size());
    }

    // The ghosts: every networked object that has received an update.
    {
        io::BitStream writer(kGhostStreamBytes);
        std::map<unsigned short, io::NetworkableDescriptor*>& descMap =
            io::networkManager->getDescriptorMap();
        for (std::map<unsigned short, io::NetworkableDescriptor*>::iterator it = descMap.begin();
             it != descMap.end(); ++it)
        {
            io::NetworkableDescriptor* const descriptor = it->second;
            {
                world::IObject* const object = io::networkManager->getObject(it->first);
                const world::IObjectTemplate* const templ = object ? object->getTemplate() : 0;
                // An object back in the object cache (a destroyed vehicle waiting for its respawn)
                // is not in the world: left out here, the copy the level reload makes of it goes
                // back to the cache on restore (removeObjectsNotInDemoCheckpoint).
                if (!object || !(object->getFlags() & world::IObject::OFIsInObjectCache))
                    out.live.push_back(std::make_pair(it->first, templ ? templ->getId() : 0u));
                Vec3 body;
                if (templ && templ->getClassID() == world::CID_SoldierTemplate
                    && static_cast<world::Soldier*>(object)->demoBodyPosition(body))
                {
                    DemoCheckpoint::Body entry;
                    entry.netId = it->first;
                    entry.position[0] = body.x;
                    entry.position[1] = body.y;
                    entry.position[2] = body.z;
                    out.bodies.push_back(entry);
                }
                if (object && !object->getParent())
                    if (world::IPlayerControlObject* const pco = static_cast<world::IPlayerControlObject*>(
                            object->queryInterface(world::IID_IPlayerControlObject)))
                        if (!pco->getOccupingPlayer() && pco->getTeam() != pco->getDefaultTeam())
                            out.teams.push_back(std::make_pair(it->first, pco->getTeam()));
            }
            if (!descriptor || descriptor->properties.empty()
                || descriptor->properties[0].networkables.empty())
                continue;
            io::INetworkable* const networkable = descriptor->properties[0].networkables[0];
            io::NetworkableBase* const base = dynamic_cast<io::NetworkableBase*>(networkable);
            if (!base || base->getValidUpdateCount() == 0)
            {
                ++out.skippedGhosts;
                continue;
            }
            DemoCheckpoint::Ghost ghost;
            ghost.netId = it->first;
            ghost.active = networkable->m_ghostActive;
            ghost.bitOffset = writer.m_bitPos;
            ghost.bitCount = 0;
            if (ghost.active)
            {
                for (size_t p = 0; p < descriptor->properties.size(); ++p)
                {
                    if (descriptor->properties[p].networkables.empty())
                        continue;
                    io::INetworkable* const property = descriptor->properties[p].networkables[0];
                    if (property && stateLivesInObject(property))
                    {
                        unsigned int changed = 0;
                        property->updateStateMask(&changed);
                    }
                }
                writer.resetCompressionVector();
                DebugErrorsContinue errorsContinue;      // an object that cannot be saved is left out
                if (!io::networkManager->getNetUpdate(writer, descriptor, 0, io::StatePrecisionGhost,
                                                      true) || writer.m_error)
                {
                    writer.m_error = false;
                    writer.m_errorCode = 0;
                    writer.m_bitPos = ghost.bitOffset;
                    ++out.skippedGhosts;
                    continue;
                }
                ghost.bitCount = writer.m_bitPos - ghost.bitOffset;
            }
            out.ghosts.push_back(ghost);
        }
        const unsigned int bytes = (writer.m_bitPos + 7) / 8;
        out.ghostData.assign(writer.getBuffer(), writer.getBuffer() + bytes);
    }
    return true;
}

namespace {
// Objects a checkpoint does not have leave without being blown up: no wreck state, effects or sound.
void removeObject(IGameClient* client, unsigned short netId)
{
    const bool previous = world::IObject::useForceDestroy;
    world::IObject::useForceDestroy = true;
    client->destroyObject(netId);
    world::IObject::useForceDestroy = previous;
}
} // namespace

unsigned int executeDemoCheckpointEvents(const DemoCheckpoint& checkpoint, GameEventManager* events,
                                         IGameClient* client, unsigned int& failed)
{
    failed = 0;
    if (!events || checkpoint.events.empty())
        return 0;
    std::vector<unsigned char> data(checkpoint.events);
    io::BitStream reader(&data[0], static_cast<unsigned int>(data.size()));
    prepareReadStream(reader, &data[0], static_cast<unsigned int>(data.size()));
    unsigned int executed = 0;
    unsigned int skippedCreates = 0;
    unsigned int placedKits = 0;
    for (unsigned int i = 0; i < checkpoint.eventCount; ++i)
    {
        GameEvent* const event = events->readGameEvent(&reader);
        if (!event)
        {
            failed = checkpoint.eventCount - i;
            break;
        }
        // An object an earlier event already made (a player's own objects come with the player)
        // keeps its id; the create is left out rather than tripping NetworkManager's
        // already-added assertion.
        // An id already holding an object of another template (a map object of the level reload
        // whose id was reused by the checkpoint) is destroyed first.
        unsigned short createId = 0;
        unsigned int createTemplate = 0;
        if (const CreateObjectEvent* const create = dynamic_cast<const CreateObjectEvent*>(event))
        {
            createId = create->m_networkableId;
            createTemplate = create->m_templateId;
        }
        else if (const CreateKitEvent* const kit = dynamic_cast<const CreateKitEvent*>(event))
        {
            createId = kit->m_networkableId;
            createTemplate = kit->m_kitTemplateId;
        }
        if (createId)
        {
            // An object back in the object cache still holds its id (the client takes a pooled object
            // only out of the active map); the create takes it out of the cache again, as
            // createNetworkedObject does, so it is not an object that already exists.
            world::IObject* const existing = io::networkManager->getObject(createId);
            if (existing && !(existing->getFlags() & world::IObject::OFIsInObjectCache))
            {
                const world::IObjectTemplate* const templ = existing->getTemplate();
                if (templ && templ->getId() == createTemplate)
                {
                    // A kit comes back with its player, where the player's creation puts it (his
                    // spawn); one lying on the ground at the capture goes back where it lay.
                    if (const CreateKitEvent* const kit = dynamic_cast<const CreateKitEvent*>(event))
                        if (!existing->getParent())
                        {
                            existing->setAbsolutePosition(kit->m_position);
                            ++placedKits;
                        }
                    event->release();
                    ++skippedCreates;
                    continue;
                }
                std::fprintf(stderr, "[CHECKPOINT]   event %u: id %u holds '%s', replaced%s", i,
                             static_cast<unsigned>(createId), templ ? templ->getName().c_str() : "?",
                             "\n");
                if (client)
                    removeObject(client, createId);
            }
        }
        event->executeClient();
        event->release();
        ++executed;
    }
    if (skippedCreates)
    {
        std::fprintf(stderr, "[CHECKPOINT]   %u creates left out (the object already exists), %u kits placed%s",
                     skippedCreates, placedKits, "\n");
        std::fflush(stderr);
    }
    return executed;
}

unsigned int applyDemoCheckpointGhosts(const DemoCheckpoint& checkpoint, unsigned int& failed)
{
    failed = 0;
    if (!io::networkManager)
        return 0;
    std::vector<unsigned char> data(checkpoint.ghostData);
    if (data.empty())
        data.push_back(0);
    io::BitStream reader(&data[0], static_cast<unsigned int>(data.size()));
    prepareReadStream(reader, &data[0], static_cast<unsigned int>(data.size()));
    const float timeMs = 1000.0f * static_cast<float>(checkpoint.tick) / 30.0f;

    unsigned int applied = 0;
    for (size_t i = 0; i < checkpoint.ghosts.size(); ++i)
    {
        const DemoCheckpoint::Ghost& ghost = checkpoint.ghosts[i];
        io::NetworkableDescriptor* const descriptor = io::networkManager->getDescriptor(ghost.netId);
        if (!descriptor || descriptor->properties.empty()
            || descriptor->properties[0].networkables.empty())
        {
            ++failed;
            continue;
        }
        io::INetworkable* const networkable = descriptor->properties[0].networkables[0];
        if (ghost.active)
        {
            // GhostManager::readData, action 1: a ghost's first update brings its object back.
            if (!networkable->m_ghostActive)
            {
                world::IObject* const object = io::networkManager->getObject(ghost.netId);
                if (object)
                    enableObject(object);
                networkable->setGhostActive(true);
                io::networkManager->addActiveDescriptor(descriptor);
            }
            reader.m_readBitPos = ghost.bitOffset;
            reader.resetCompressionVector();
            DebugErrorsContinue errorsContinue;
            io::networkManager->setNetUpdate(reader, descriptor, timeMs, true,
                                             io::StatePrecisionGhost);
            if (reader.m_error || reader.m_readBitPos != ghost.bitOffset + ghost.bitCount)
            {
                reader.m_error = false;
                reader.m_errorCode = 0;
                ++failed;
                continue;
            }
        }
        else if (networkable->m_ghostActive)
        {
            // GhostManager::readData, action 3, without its disable test: a ghost that was
            // removed stays removed.
            networkable->setGhostActive(false);
            io::networkManager->removeActiveDescriptor(descriptor);
        }
        ++applied;
    }
    return applied;
}

unsigned int removeObjectsNotInDemoCheckpoint(const DemoCheckpoint& checkpoint, IGameClient* client)
{
    if (!client || !io::networkManager)
        return 0;
    std::set<unsigned short> live;
    for (size_t i = 0; i < checkpoint.live.size(); ++i)
        live.insert(checkpoint.live[i].first);
    std::vector<unsigned short> stray;
    std::map<unsigned short, io::NetworkableDescriptor*>& descMap =
        io::networkManager->getDescriptorMap();
    for (std::map<unsigned short, io::NetworkableDescriptor*>::iterator it = descMap.begin();
         it != descMap.end(); ++it)
        if (live.find(it->first) == live.end() && io::networkManager->getObject(it->first))
            stray.push_back(it->first);
    unsigned int removed = 0;
    for (size_t i = 0; i < stray.size(); ++i)
    {
        if (!io::networkManager->getObject(stray[i]))
            continue;                                   // went with a parent destroyed before it
        removeObject(client, stray[i]);
        ++removed;
    }
    return removed;
}

unsigned int restartDemoCheckpointDeaths(const DemoCheckpoint& checkpoint)
{
    if (!io::networkManager)
        return 0;
    std::map<unsigned short, Vec3> bodies;
    for (size_t i = 0; i < checkpoint.bodies.size(); ++i)
    {
        Vec3 position;
        position.x = checkpoint.bodies[i].position[0];
        position.y = checkpoint.bodies[i].position[1];
        position.z = checkpoint.bodies[i].position[2];
        bodies[checkpoint.bodies[i].netId] = position;
    }
    unsigned int restarted = 0;
    std::map<unsigned short, io::NetworkableDescriptor*>& descMap =
        io::networkManager->getDescriptorMap();
    for (std::map<unsigned short, io::NetworkableDescriptor*>::iterator it = descMap.begin();
         it != descMap.end(); ++it)
    {
        world::IObject* const object = io::networkManager->getObject(it->first);
        if (!object || !object->getTemplate()
            || object->getTemplate()->getClassID() != world::CID_SoldierTemplate)
            continue;
        world::IObjectComponent* const armor = object->getArmorComponent();
        world::IArmorGLComp* const armorGL = armor
            ? static_cast<world::IArmorGLComp*>(armor->queryInterface(world::IID_IArmorGLComp)) : 0;
        if (!armorGL || armorGL->getHitPoints() > 0.0f)
            continue;
        world::Soldier* const soldier = static_cast<world::Soldier*>(object);
        Vec3 unused;
        if (soldier->demoBodyPosition(unused))
            continue;                                   // already lying
        std::map<unsigned short, Vec3>::const_iterator body = bodies.find(it->first);
        soldier->demoRestartDeath(body != bodies.end() ? &body->second : 0);
        ++restarted;
    }
    return restarted;
}

unsigned int restoreDemoCheckpointTeams(const DemoCheckpoint& checkpoint)
{
    if (!io::networkManager)
        return 0;
    unsigned int set = 0;
    for (size_t i = 0; i < checkpoint.teams.size(); ++i)
    {
        world::IObject* const object = io::networkManager->getObject(checkpoint.teams[i].first);
        world::IPlayerControlObject* const pco = object
            ? static_cast<world::IPlayerControlObject*>(object->queryInterface(world::IID_IPlayerControlObject))
            : 0;
        if (!pco || pco->getOccupingPlayer())
            continue;
        pco->setTeam(checkpoint.teams[i].second);
        ++set;
    }
    return set;
}

DemoCheckpointStore& DemoCheckpointStore::get()
{
    static DemoCheckpointStore store;
    return store;
}

// On unless OPENBF2_CHECKPOINTS=0.
bool DemoCheckpointStore::enabled() const
{
    static int on = -1;
    if (on < 0)
    {
        const char* const env = std::getenv("OPENBF2_CHECKPOINTS");
        on = (env && std::strcmp(env, "0") == 0) ? 0 : 1;
    }
    return on == 1;
}

bool DemoCheckpointStore::has(int tick) const
{
    for (size_t i = 0; i < m_points.size(); ++i)
        if (m_points[i].tick / interval() == tick / interval())
            return true;
    return false;
}

const DemoCheckpoint* DemoCheckpointStore::findAtOrBefore(int tick) const
{
    const DemoCheckpoint* best = 0;
    for (size_t i = 0; i < m_points.size(); ++i)
        if (m_points[i].tick <= tick && (!best || m_points[i].tick > best->tick))
            best = &m_points[i];
    return best;
}

void DemoCheckpointStore::add(const DemoCheckpoint& checkpoint)
{
    m_points.push_back(checkpoint);
}

void DemoCheckpointStore::clear()
{
    m_points.clear();
}

} // namespace hfe
} // namespace dice
