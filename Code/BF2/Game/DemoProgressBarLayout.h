// [CHOSEN, not recovered] OpenBF2's demo viewer: the progress bar's layout, in the HUD's 800x600
// coordinates, and its counts. The bar's HUD script (Menu/DemoViewerHudFiles.cpp) places each part
// from these numbers, and HudInformationLayer uses the same ones to place what moves and to find
// what lies under the pointer, so the two cannot drift apart.

#ifndef GAME_DEMOPROGRESSBARLAYOUT_H
#define GAME_DEMOPROGRESSBARLAYOUT_H

namespace dice {
namespace hfe {
namespace demoBar {

struct Rect { int x, y, w, h; };

// Counts: the markers each lane can show, the speed and smoothing buttons, the description's lines.
const int flagSlots = 64;
const int vehicleSlots = 128;
const int playerSlots = 64;
const int speedCount = 6;
const int smoothLevels = 4;
const int descriptionLines = 6;

const int hudWidth = 800;

// The panel along the bottom, behind the rest.
const Rect panel = { 0, 454, 800, 146 };

// The controls row: the speeds at the left, -10 s / pause / +10 s with the time after them, each
// team's tickets at the right. The camera row below it, at the left: a movie camera icon, the
// smoothing levels, the roll mode and the cinematic view.
const int rowY = 459;
const int row2Y = 481;
const int buttonH = 18;
const Rect backButton = { 347, rowY, 34, buttonH };
const Rect pauseButton = { 385, rowY, 30, buttonH };
const Rect forwardButton = { 419, rowY, 34, buttonH };
// The font draws below the middle of its text node, so text nodes sit this much higher.
const int textRaise = 2;
const int textY = rowY + 2 - textRaise;
const int text2Y = row2Y + 2 - textRaise;
const Rect timeText = { forwardButton.x + forwardButton.w + 6, textY, 120, 14 };
const int speedX0 = 6;
const int speedW = 36;
const int speedGap = 4;
const char* const speedLabels[speedCount] = { "0.25x", "0.5x", "1x", "2x", "4x", "8x" };
const int speedRates[speedCount] = { 25, 50, 100, 200, 400, 800 };   // simulation rates
const Rect cameraIcon = { 6, row2Y + 4, 14, 10 };
const int smoothW = 18;
const int smoothGap = 3;
const int smoothX0 = cameraIcon.x + cameraIcon.w + 4;
const Rect rollButton = { smoothX0 + smoothLevels * smoothW + (smoothLevels - 1) * smoothGap + 8, row2Y,
                          24, buttonH };
const Rect cinemaButton = { rollButton.x + rollButton.w + 4, row2Y, 24, buttonH };

// Each team's tickets, the pair centred on the right-hand space; a seek's "Loading..." replaces them.
const int rightX0 = 590;
const int rightX1 = 794;
const int rightMid = (rightX0 + rightX1) / 2;
const int ticketsGap = 6;
const Rect tickets1 = { rightX0, textY, rightMid - ticketsGap - rightX0, 14 };
const Rect tickets2 = { rightMid + ticketsGap, textY, rightX1 - rightMid - ticketsGap, 14 };
const Rect seekText = { rightX0, textY, rightX1 - rightX0, 14 };
// The view tools, on the camera row under the tickets and centred like them: a fog icon and the fog
// levels (0 = the map's own fog, 3 = none), then the followed player's line of sight and the players
// through walls.
const int fogLevels = 4;
const int viewToolsW = 14 + 4 + fogLevels * smoothW + (fogLevels - 1) * smoothGap + 8 + 24 + 4 + 24;
const Rect fogIcon = { rightX0 + (rightX1 - rightX0 - viewToolsW) / 2, row2Y + 4, 14, 10 };
const int fogX0 = fogIcon.x + fogIcon.w + 4;
const Rect sightButton = { fogX0 + fogLevels * smoothW + (fogLevels - 1) * smoothGap + 8, row2Y, 24,
                           buttonH };
const Rect wallsButton = { sightButton.x + sightButton.w + 4, row2Y, 24, buttonH };

// The track: five lanes over one band, each lane an icon at the left and a strip along the track.
// Lanes, top to bottom: captures, vehicles lost, the match's deaths, the followed player's deaths
// and kills. A track pixel is one column of the timeline.
const int trackX = 24;
const int trackWidth = 768;
const int laneH = 11;
enum Lane { Lane_Flags, Lane_Vehicles, Lane_Deaths, Lane_FollowedDeaths, Lane_FollowedKills,
            Lane_Count };
const int laneY[Lane_Count] = { 516, 531, 546, 561, 576 };
// The bands the pointer finds each lane in: they meet halfway between the lanes and together cover
// the click area below.
const int laneBands[Lane_Count][2] = { { 512, 529 }, { 529, 544 }, { 544, 559 }, { 559, 574 },
                                       { 574, 592 } };
const int laneIconX = 6;
const int laneIconW = 12;
// Captures and the followed player's marks are this wide, centred on their pixel; the match's
// deaths and the vehicles lost are one pixel each.
const int markW = 3;
// The playhead and the hover line span the lanes.
const int lineTop = 513;
const int lineH = 77;
const int playheadW = 2;
// The invisible button over the lanes: a click seeks where the hover line stands. It reaches this
// far past each end of the track.
const int clickSlack = 6;
const Rect clickArea = { trackX - clickSlack, 512, trackWidth + 2 * clickSlack, 80 };

// The time under the hover line, in a box that follows it.
const int tipW = 44;
const int tipH = 13;
const int tipY = 500;

// The description above the strip: one event per line, line 0 at the bottom, in one box per line
// count. A death line: "<time> <killer>" right-aligned before a weapon icon in the middle (a skull
// when nobody killed the victim), "<victim> (<team>)" after it.
const int descX = trackX;
const int descW = trackWidth;
const int descLineH = 16;
const int descBottomY = 436;
const int descMid = descX + descW / 2;
const int killIconW = 16;
const int killIconGap = 3;

// Team 1 warm, team 2 cool, anything else near white: a demo has no "friendly" side.
const float teamColors[3][3] = { { 0.90f, 0.90f, 0.85f }, { 0.96f, 0.47f, 0.36f },
                                 { 0.45f, 0.69f, 1.00f } };

} // namespace demoBar
} // namespace hfe
} // namespace dice

#endif // GAME_DEMOPROGRESSBARLAYOUT_H
