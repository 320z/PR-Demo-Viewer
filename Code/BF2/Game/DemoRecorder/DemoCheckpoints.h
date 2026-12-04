// [CHOSEN, not recovered] OpenBF2 addition: demo checkpoints. BF2.exe has nothing like it.
//
// A checkpoint lets a seek start from a saved point of the demo instead of replaying it from the
// beginning. The demo stream itself starts like a client joining a server (GameServer::recordDemo:
// client info, load complete, the world database, database complete, then the timed frames), so a
// checkpoint is that same join, built at tick T from the client's own world:
//   - the database events the server's join logic would send at T (players, dynamic objects, kits,
//     ropes, ziplines, vehicle and kit associations, commanders, sticky projectiles, spawn groups,
//     the round state, squad names, database complete), serialized as on the wire;
//   - the full ghost state of every networked object that has received an update, written by
//     NetworkManager::getNetUpdate exactly as a server writes a ghost's first update; on the client
//     every networkable's newest update record holds its merged received state;
//   - the packet-stream position and the event-block counter, so reading resumes after T.
#pragma once

#include "DemoRecorder.h"

#include <string>
#include <utility>
#include <vector>

namespace dice {
namespace hfe {

class GameEventManager;

struct DemoCheckpoint
{
    struct Ghost
    {
        unsigned short netId;
        bool           active;
        unsigned int   bitOffset;      // into ghostData
        unsigned int   bitCount;       // 0 for an inactive ghost
    };

    int tick;
    DemoRecorder::StreamPosition stream;
    int nextRecvBlockIndex;            // GameEventManager's in-order block window
    std::vector<unsigned char> events; // serialized events, type id first (GameEvent::serialize)
    unsigned int eventCount;
    std::vector<unsigned char> ghostData;
    std::vector<Ghost> ghosts;
    unsigned int skippedGhosts;        // ghosts left out: never updated, or a refused write
    // Every networked id that existed at the capture, with its object's template id (0 for an
    // id without an object). After a restore, objects outside this list are destroyed: the level
    // reload brings back the map's original objects, some of which were gone by the checkpoint.
    // An object in the object cache at the capture is left out, so its level-reload copy goes too.
    std::vector<std::pair<unsigned short, unsigned int> > live;
    // Each soldier lying in a ragdoll at the capture, with the ragdoll's centre.
    struct Body
    {
        unsigned short netId;
        float          position[3];
    };
    std::vector<Body> bodies;
    // Each unoccupied control object (a soldier's body, an empty vehicle) whose team is not its
    // default team: the team its last occupant gave it. Nothing on the wire carries it - the
    // object's create event has only the default team - so the restore sets it again.
    std::vector<std::pair<unsigned short, int> > teams;

    DemoCheckpoint() : tick(-1), nextRecvBlockIndex(0), eventCount(0), skippedGhosts(0) {}
};

// Builds a checkpoint of the current client world. False (with the reason) when the moment is not
// capturable, e.g. an event block or a data block is still arriving; the caller tries again later.
bool captureDemoCheckpoint(DemoCheckpoint& out, int tick, const DemoRecorder::StreamPosition& stream,
                           GameEventManager* events, std::string& why);

// The restore halves, run by GameClient after its world reset and the stream's setup frames.
// Each returns how many items it applied; `failed` counts the ones it could not.
class IGameClient;
unsigned int executeDemoCheckpointEvents(const DemoCheckpoint& checkpoint, GameEventManager* events,
                                         IGameClient* client, unsigned int& failed);
// Destroys every object whose id the checkpoint did not have; returns how many.
unsigned int removeObjectsNotInDemoCheckpoint(const DemoCheckpoint& checkpoint, IGameClient* client);
unsigned int applyDemoCheckpointGhosts(const DemoCheckpoint& checkpoint, unsigned int& failed);
// After the ghosts: every soldier with no hit points and no ragdoll falls again, from its body
// position at the capture when the checkpoint has one. Returns how many.
unsigned int restartDemoCheckpointDeaths(const DemoCheckpoint& checkpoint);
// The teams the checkpoint kept for unoccupied control objects; returns how many were set.
unsigned int restoreDemoCheckpointTeams(const DemoCheckpoint& checkpoint);

// The checkpoints of the open demo, in tick order.
class DemoCheckpointStore
{
public:
    static DemoCheckpointStore& get();

    bool enabled() const;
    int  interval() const { return 1800; }          // one minute of demo (about 85 KB each)
    bool has(int tick) const;
    const DemoCheckpoint* findAtOrBefore(int tick) const;
    void add(const DemoCheckpoint& checkpoint);
    void clear();
    unsigned int size() const { return static_cast<unsigned int>(m_points.size()); }

private:
    std::vector<DemoCheckpoint> m_points;
};

} // namespace hfe
} // namespace dice
