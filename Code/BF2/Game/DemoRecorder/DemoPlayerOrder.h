// [CHOSEN, not recovered] OpenBF2 addition, not in BF2.exe or the ELF: the order in which Space goes
// through a demo's players, which the viewer's list at the right of the screen shows and changes
// (Menu/DemoPlayerListNode.h). It starts as the shipped one, by player id.
//
// A player who leaves, or who is gone while a rewind replays the stream, keeps his place and is back in
// it when he returns. One who joins goes to his id's place, or to the end once the order was changed.

#ifndef GAME_DEMORECORDER_DEMOPLAYERORDER_H
#define GAME_DEMORECORDER_DEMOPLAYERORDER_H

#include <string>
#include <vector>

namespace dice {
namespace hfe {

class DemoPlayerOrder
{
public:
    static DemoPlayerOrder& get();

    // A demo opened for playback: forget the last one's.
    void clear();
    // The ids of the players in the demo now, dead ones included, in order.
    const std::vector<int>& players();
    // Puts a player at this place (0 = the top) among those players() gives.
    void move(int playerId, int place);

private:
    DemoPlayerOrder();

    struct Entry
    {
        int id;
        std::string name;      // ids are used again: another name is another player
        bool present;
    };
    std::vector<Entry> m_entries;
    std::vector<int> m_present;
    bool m_changed;            // by the user
};

} // namespace hfe
} // namespace dice

#endif // GAME_DEMORECORDER_DEMOPLAYERORDER_H
