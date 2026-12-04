// [CHOSEN, not recovered] OpenBF2 addition for demo checkpoints. BF2.exe has nothing like it.
#pragma once

namespace dice {
namespace hfe {

// Writes a canonical text summary of the client world at the current tick - players (team, squad,
// vehicle, score), every networked object (template, parent, position, hit points, ghost state)
// and both teams' tickets - sorted by id, so two seeks that end on the same tick can be compared
// line by line. Positions are rounded to 0.1 m and hit points to whole points. False if the file
// could not be written.
bool writeDemoStateDump(const char* path);

} // namespace hfe
} // namespace dice
