// [CHOSEN, not recovered] OpenBF2's demo viewer: the progress bar's layout, in the HUD's 800x600
// coordinates (layoutFor moves it out to a wider window's edges), and its counts. The bar's HUD script (Menu/DemoViewerHudFiles.cpp) places each part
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

// The panel along the bottom, behind the rest. Its node reaches far past both sides: a window wider
// than 4:3 shows the HUD past 0 and 800 (Ref2System::prepareRenderView), and the panel runs to the
// window's edges there while the rest stays in the middle.
const Rect panel = { 0, 454, 800, 146 };
const Rect panelNode = { -1000, panel.y, 2800, panel.h };

// The controls row: the speeds at the left, -10 s / pause / +10 s with the time after them, each
// team's tickets at the right. The camera row below it, at the left: a movie camera icon, the
// smoothing levels, the roll mode, the cinematic view, the camera lock and the part it holds to, the
// flight between players and the field of view.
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
const Rect lockButton = { cinemaButton.x + cinemaButton.w + 4, row2Y, 24, buttonH };
// The part of the followed player the lock holds the view to (demoLockPart): a box with the chosen one's
// name, and a click on it opens the list of them, upwards. The names (Menu/DemoViewerTexts.h) are a
// vehicle's, or a soldier's for a player on foot, who has as many parts.
enum LockPart { LockPart_Auto, LockPart_Vehicle, LockPart_Turret, LockPart_Muzzle, lockPartCount,
                LockPart_Head = LockPart_Vehicle, LockPart_Torso, LockPart_Weapon };
const Rect lockPartSelect = { lockButton.x + lockButton.w + 2, row2Y, 64, buttonH };
const Rect lockPartMenu = { lockPartSelect.x, row2Y - 2 - lockPartCount * buttonH, lockPartSelect.w,
                            lockPartCount * buttonH };
// How the view gets from one player to the next (demoPlayerFlight): a box with the chosen way's icon,
// and a click on it opens the list of them, upwards.
enum Flight { Flight_Off, Flight_Jump, Flight_Straight, Flight_Overhead, flightCount };
const Rect flightSelect = { lockPartSelect.x + lockPartSelect.w + 4, row2Y, 36, buttonH };
const Rect flightMenu = { flightSelect.x, row2Y - 2 - flightCount * buttonH, flightSelect.w,
                          flightCount * buttonH };

// Each team's tickets, the pair centred on the right-hand space and mirrored about its middle:
// team 1's count then its flag, team 2's flag then its count. The flags are the scoreboard's; a
// team the game has no flag for shows its name before its count instead. A seek's "Loading..."
// replaces them.
const int rightX0 = 590;
const int rightX1 = 794;
const int rightMid = (rightX0 + rightX1) / 2;
const int ticketsGap = 6;
const int flagW = 18;
const int flagH = 12;
const int flagGap = 4;
const Rect flag1 = { rightMid - ticketsGap / 2 - flagW, rowY + (buttonH - flagH) / 2, flagW, flagH };
const Rect flag2 = { rightMid + ticketsGap / 2, flag1.y, flagW, flagH };
const Rect tickets1 = { rightX0, textY, flag1.x - flagGap - rightX0, 14 };
const Rect tickets2 = { flag2.x + flagW + flagGap, textY, rightX1 - (flag2.x + flagW + flagGap), 14 };
const Rect seekText = { rightX0, textY, rightX1 - rightX0, 14 };
// The view tools, on the camera row under the tickets, from its right end: a fog icon and the fog
// levels (0 = the map's own fog, 3 = none), then the followed player's line of sight, the players
// through walls, their names and the health bars.
const int fogLevels = 4;
const int viewToolsW = 14 + 4 + fogLevels * smoothW + (fogLevels - 1) * smoothGap + 8 + 4 * 24 + 3 * 4;
const Rect fogIcon = { rightX1 - viewToolsW, row2Y + 4, 14, 10 };
const int fogX0 = fogIcon.x + fogIcon.w + 4;
const Rect sightButton = { fogX0 + fogLevels * smoothW + (fogLevels - 1) * smoothGap + 8, row2Y, 24,
                           buttonH };
const Rect wallsButton = { sightButton.x + sightButton.w + 4, row2Y, 24, buttonH };
const Rect namesButton = { wallsButton.x + wallsButton.w + 4, row2Y, 24, buttonH };
const Rect healthButton = { namesButton.x + namesButton.w + 4, row2Y, 24, buttonH };
// How far from the camera the names and the health bars show: a strip over the view tools, under the
// list of players, there while either is on. The slider's steps grow with the distance, from tagRangeMin
// to tagRangeMax; its last pixels are for no limit, which is 0 metres.
const int tagRangeMin = 10;
const int tagRangeMax = 1000;
const int tagRangeDefault = 150;
const int tagRangeAllReach = 5;
const Rect tagRangeBox = { rightX0, 434, rightX1 - rightX0, buttonH };
const Rect tagRangeLabel = { tagRangeBox.x + 6, tagRangeBox.y + 2 - textRaise, 48, 14 };
const Rect tagRangeTrack = { tagRangeLabel.x + tagRangeLabel.w + 6, tagRangeBox.y + 7, 96, 4 };
const Rect tagRangeValue = { tagRangeTrack.x + tagRangeTrack.w + 8, tagRangeLabel.y, 38, 14 };
const Rect tagRangeArea = { tagRangeTrack.x - 6, tagRangeBox.y, tagRangeTrack.w + 12, buttonH };
const int tagRangeSteps = tagRangeTrack.w - 1 - tagRangeAllReach;
inline int tagRangeAtPixel(int pixel)
{
    if (pixel > tagRangeSteps)
        return 0;
    const float share = (pixel < 0 ? 0 : pixel) / static_cast<float>(tagRangeSteps);
    const float metres = tagRangeMin + (tagRangeMax - tagRangeMin) * share * share * share;
    const int step = metres < 100.0f ? 5 : metres < 300.0f ? 10 : 50;
    return static_cast<int>(metres / step + 0.5f) * step;
}
inline int tagRangePixel(int metres)
{
    if (metres <= 0)
        return tagRangeTrack.w - 1;
    int pixel = 0;
    while (pixel < tagRangeSteps && tagRangeAtPixel(pixel) < metres)
        ++pixel;
    return pixel;
}

// The list of players over the bar, at the right, while Q frees the pointer (Menu/DemoPlayerListNode.h):
// between the map in the corner and the bar, and clear of the demo controls in the middle; a wider
// window has room for a wider one. A line with its symbol, then the rows.
const int playerListRight = 794;
const int playerListW = 130;
const int playerListMoreW = 40;
const int playerListY = 190;
const int playerListHeader = 18;
const int playerListRow = 15;
const int playerListRows = 15;
const int playerListH = playerListHeader + playerListRows * playerListRow;

// The field of view, after the flight between players: its name, a slider and its value in degrees. A line
// marks the original one, which catches the pointer this many pixels either side.
const int fovMin = 5;
const int fovMax = 160;
const int fovOriginal = 90;                              // DemoConfig::renderFieldOfView's default
const int fovSnapReach = 4;
const Rect fovLabel = { flightSelect.x + flightSelect.w + 6, text2Y, 28, 14 };
const Rect fovTrack = { fovLabel.x + fovLabel.w + 8, row2Y + 7, 169, 4 };
const int fovHandleW = 5;
const int fovHandleH = 14;
const Rect fovValue = { fovTrack.x + fovTrack.w + 8, text2Y, 38, 14 };
const Rect fovArea = { fovTrack.x - 6, row2Y, fovTrack.w + 12, buttonH };
// The track's pixel of a field of view, and the field of view of a pixel, in whole degrees.
inline int fovPixel(float degrees)
{
    return static_cast<int>((degrees - fovMin) * (fovTrack.w - 1) / (fovMax - fovMin) + 0.5f);
}
inline float fovAtPixel(int pixel)
{
    if (pixel < 0) pixel = 0;
    if (pixel > fovTrack.w - 1) pixel = fovTrack.w - 1;
    const int fromOriginal = pixel - fovPixel(static_cast<float>(fovOriginal));
    if (fromOriginal >= -fovSnapReach && fromOriginal <= fovSnapReach)
        return static_cast<float>(fovOriginal);
    return static_cast<float>(fovMin + (pixel * (fovMax - fovMin) + (fovTrack.w - 1) / 2) / (fovTrack.w - 1));
}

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
// The X over the followed player's deaths lane where he was dead for good, centred on its pixel: the
// lane's red mark is where he was shot down. An odd width, with blank columns that make the picture
// at least 8 wide.
const int deadMarkW = 9;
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

// The controls' names and descriptions (Menu/DemoTipNode.h) can stand anywhere in the HUD, past both sides of
// its 800 too.
const Rect tipLayer = { -1000, 0, 2800, 600 };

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

// The bar in a window wider than 4:3, where the HUD shows `extra` units past each side of its 800
// (Ref2System::prepareRenderView): it runs from edge to edge. The speeds, the camera row and the lane
// icons move left by extra, the tickets and the view tools right by extra, -10 s / pause / +10 s, the
// time and the description stay in the middle, and the track widens by 2 * extra - one column per
// HUD unit. The bar is built once, with the HUD (Menu/DemoViewerHud.cpp sets the extra from the
// window), and HudInformationLayer places what moves from the same extra.
const int maxTrackWidth = 1600;                          // the most columns: a HUD 1632 wide (2.7:1)
const int maxExtra = (maxTrackWidth - trackWidth) / 2;

inline int& extraStorage() { static int extra = 0; return extra; }
// The extra the bar was built with, 0 to maxExtra.
inline int builtExtra() { return extraStorage(); }
inline void setBuiltExtra(int extra) { extraStorage() = extra < 0 ? 0 : (extra > maxExtra ? maxExtra : extra); }

inline Rect movedBy(Rect rect, int dx) { rect.x += dx; return rect; }

struct Layout
{
    int left, right;                         // the HUD's visible x range
    int trackX, trackWidth;
    int laneIconX, speedX0, smoothX0, fogX0;
    Rect cameraIcon, rollButton, cinemaButton, lockButton, lockPartSelect, lockPartMenu, flightSelect, flightMenu;
    Rect fovLabel, fovTrack, fovValue, fovArea;
    Rect flag1, flag2, tickets1, tickets2, seekText, fogIcon, sightButton, wallsButton,
         namesButton, healthButton, tagRangeBox, tagRangeLabel, tagRangeTrack, tagRangeValue, tagRangeArea;
    Rect clickArea;
    Rect playerList;
};

inline Layout layoutFor(int extra)
{
    Layout l;
    l.left = -extra;
    l.right = hudWidth + extra;
    l.trackX = trackX - extra;
    l.trackWidth = trackWidth + 2 * extra;
    l.laneIconX = laneIconX - extra;
    l.speedX0 = speedX0 - extra;
    l.smoothX0 = smoothX0 - extra;
    l.fogX0 = fogX0 + extra;
    l.cameraIcon = movedBy(cameraIcon, -extra);
    l.rollButton = movedBy(rollButton, -extra);
    l.cinemaButton = movedBy(cinemaButton, -extra);
    l.lockButton = movedBy(lockButton, -extra);
    l.lockPartSelect = movedBy(lockPartSelect, -extra);
    l.lockPartMenu = movedBy(lockPartMenu, -extra);
    l.flightSelect = movedBy(flightSelect, -extra);
    l.flightMenu = movedBy(flightMenu, -extra);
    l.fovLabel = movedBy(fovLabel, -extra);
    l.fovTrack = movedBy(fovTrack, -extra);
    l.fovValue = movedBy(fovValue, -extra);
    l.fovArea = movedBy(fovArea, -extra);
    l.flag1 = movedBy(flag1, extra);
    l.flag2 = movedBy(flag2, extra);
    l.tickets1 = movedBy(tickets1, extra);
    l.tickets2 = movedBy(tickets2, extra);
    l.seekText = movedBy(seekText, extra);
    l.fogIcon = movedBy(fogIcon, extra);
    l.sightButton = movedBy(sightButton, extra);
    l.wallsButton = movedBy(wallsButton, extra);
    l.namesButton = movedBy(namesButton, extra);
    l.healthButton = movedBy(healthButton, extra);
    l.tagRangeBox = movedBy(tagRangeBox, extra);
    l.tagRangeLabel = movedBy(tagRangeLabel, extra);
    l.tagRangeTrack = movedBy(tagRangeTrack, extra);
    l.tagRangeValue = movedBy(tagRangeValue, extra);
    l.tagRangeArea = movedBy(tagRangeArea, extra);
    l.clickArea.x = l.trackX - clickSlack;
    l.clickArea.y = clickArea.y;
    l.clickArea.w = l.trackWidth + 2 * clickSlack;
    l.clickArea.h = clickArea.h;
    l.playerList.w = playerListW + (extra < playerListMoreW ? extra : playerListMoreW);
    l.playerList.x = playerListRight + extra - l.playerList.w;
    l.playerList.y = playerListY;
    l.playerList.h = playerListH;
    return l;
}

// Team 1 warm, team 2 cool, anything else near white: a demo has no "friendly" side.
const float teamColors[3][3] = { { 0.90f, 0.90f, 0.85f }, { 0.96f, 0.47f, 0.36f },
                                 { 0.45f, 0.69f, 1.00f } };

} // namespace demoBar
} // namespace hfe
} // namespace dice

#endif // GAME_DEMOPROGRESSBARLAYOUT_H
