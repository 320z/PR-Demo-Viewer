// [CHOSEN, not recovered] OpenBF2's demo viewer: the list of players (see the header).
#include "DemoPlayerListNode.h"
#if !DEDICATED
#include "Ref2System.h"
#include "../Core/Ids.h"
#include "../Core/StringUtil.h"
#include "../Core/System.h"
#include "../External/BFMeme/Effect.h"
#include "../External/BFMeme/System.h"
#include "../External/BFMeme/TypeDescriptor.h"
#include "../Game/DemoProgressBarLayout.h"
#include "../Game/DemoRecorder/DemoPlayerOrder.h"
#include "../Game/IGame.h"
#include "../Game/IGameClient.h"
#include "../Game/Main/BF2.h"
#include "../Game/Main/BF2ClientSeams.h"
#include "../Game/Objects/IPlayer.h"
#include "../Scene/Object/PlayerManager.h"
#include "../Sound/BfSound.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
namespace dice { namespace meme {
namespace {
using hfe::demoBar::playerListHeader;
using hfe::demoBar::playerListRow;

const float rowHeight       = static_cast<float>(playerListRow);
const float headerHeight    = static_cast<float>(playerListHeader);
const float headerInset     = 6.0f;
const float gripInset       = 3.0f;
const float gripWidth       = 8.0f;                        // 8 x 10, as drawn
const float gripHeight      = 10.0f;
const float textInset       = gripInset + gripWidth + 3.0f;
const float barWidth        = 5.0f;
const float barInset        = 2.0f;
const float barReach        = 4.0f;                        // the pointer finds the bar this far to its left
const float minThumb        = 18.0f;
const float dragStart       = 4.0f;                        // a press that moves less is a click
const float wheelRows       = 3.0f;
const float scrollRate      = 16.0f;                       // per second, the wheel's and the rows' easing
// The list scrolls under a dragged name this close to its top or bottom edge: at the edge this fast, in
// HUD units a second, with the square of the distance into the zone, which goes on past the edge.
const float edgeZone        = 56.0f;
const float edgeSpeed       = 380.0f;
const float edgeMaxDepth    = 1.6f;
// Longer without an update and the list was hidden.
const double hiddenSeconds  = 0.5;

const Color panelColor      = { 0.0f, 0.0f, 0.0f, 0.69f };
const Color headerColor     = { 0.937f, 0.929f, 0.831f, 0.10f };
const Color white           = { 1.0f, 1.0f, 1.0f, 1.0f };  // a picture's own colours
const Color gripColor       = { 0.937f, 0.929f, 0.831f, 0.40f };
const Color gripLitColor    = { 0.937f, 0.929f, 0.831f, 0.95f };
const Color followedColor   = { 0.996f, 0.753f, 0.082f, 0.35f };   // the scoreboard's
const Color hoveredColor    = { 0.937f, 0.929f, 0.831f, 0.14f };
const Color draggedColor    = { 0.27f, 0.29f, 0.27f, 0.96f };
const Color barBackColor    = { 0.937f, 0.929f, 0.831f, 0.10f };
const Color barColor        = { 0.827f, 0.824f, 0.702f, 0.65f };

float clamped(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}
bool contains(const Rect& box, float x, float y)
{
    return x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height;
}
// The share of the way an easing covers in step seconds.
float easing(float step) { return 1.0f - std::exp(-scrollRate * step); }

hfe::IGameClient* demoClient()
{
    return hfe::game && hfe::game->isPlayingDemo()
        ? static_cast<hfe::IGameClient*>(hfe::game->queryInterface(hfe::IID_IGameClient)) : nullptr;
}
}

DemoPlayerListNode::DemoPlayerListNode(const char* name, int font, const Pictures& pictures)
    : m_name(name ? name : ""), m_font(font), m_pictures(pictures), m_style("", font), m_updateClock(-1.0),
      m_clock(-1.0), m_pointerY(0.0f), m_scroll(0.0f), m_scrollTarget(0.0f), m_followed(-1), m_hovered(-1), m_wasPressed(true), m_pressedPlayer(-1),
      m_pressY(0.0f), m_grabY(0.0f), m_dragging(false), m_leftEdges(false), m_thumbHeld(false),
      m_thumbGrabY(0.0f)
{
}
TypeDescriptor* DemoPlayerListNode::getClassType()
{
    static ClassTypeDescriptor<DemoPlayerListNode, Node> type("dice::meme::DemoPlayerListNode");
    return &type;
}
TypeDescriptor* DemoPlayerListNode::getType() { return getClassType(); }
unsigned int DemoPlayerListNode::getObjectSize() { return sizeof(DemoPlayerListNode); }
const char* DemoPlayerListNode::getName() { return m_name.c_str(); }
bool DemoPlayerListNode::setName(const char* name) { m_name = name ? name : ""; return true; }
bool DemoPlayerListNode::slot_0x24() { return true; }

Rect DemoPlayerListNode::bodyOf(const Rect& bounds) const
{
    const Rect body = { bounds.x, bounds.y + headerHeight, bounds.width, bounds.height - headerHeight, bounds.z };
    return body;
}
float DemoPlayerListNode::maxScroll(const Rect& body) const
{
    return std::max(0.0f, rowHeight * static_cast<float>(m_players.size()) - body.height);
}
void DemoPlayerListNode::thumbOf(const Rect& body, float* top, float* height) const
{
    const float most = maxScroll(body);
    *height = std::max(minThumb, body.height * body.height / (body.height + most));
    *top = body.y + (most > 0.0f ? m_scroll / most * (body.height - *height) : 0.0f);
}
int DemoPlayerListNode::placeOf(int playerId) const
{
    for (std::size_t i = 0; i < m_players.size(); ++i)
        if (m_players[i] == playerId)
            return static_cast<int>(i);
    return -1;
}

// The dragged row follows the pointer, the list scrolls under it near an edge, and the row takes the
// place its middle is over.
void DemoPlayerListNode::drag(const Rect& body, float step)
{
    const float pointerY = m_pointerY;
    const float zone = std::min(edgeZone, body.height / 3.0f);
    const float up = clamped((body.y + zone - pointerY) / zone, 0.0f, edgeMaxDepth);
    const float down = clamped((pointerY - (body.y + body.height - zone)) / zone, 0.0f, edgeMaxDepth);
    if (up == 0.0f && down == 0.0f)
        m_leftEdges = true;
    // A name picked up inside a zone moves the list only towards that edge, not on its way out.
    if (up > 0.0f && (m_leftEdges || pointerY < m_pressY))
        m_scroll -= edgeSpeed * up * up * step;
    if (down > 0.0f && (m_leftEdges || pointerY > m_pressY))
        m_scroll += edgeSpeed * down * down * step;
    m_scroll = clamped(m_scroll, 0.0f, maxScroll(body));
    m_scrollTarget = m_scroll;

    const float onScreen = clamped(pointerY - body.y - m_grabY, 0.0f, body.height - rowHeight);
    const float lastRow = rowHeight * static_cast<float>(m_players.size() - 1);
    const float y = clamped(onScreen + m_scroll, 0.0f, lastRow);
    m_rowY[m_pressedPlayer] = y;
    const int place = static_cast<int>(std::floor(y / rowHeight + 0.5f));
    if (place != placeOf(m_pressedPlayer)) {
        hfe::DemoPlayerOrder::get().move(m_pressedPlayer, place);
        m_players = hfe::DemoPlayerOrder::get().players();
    }
}

// The motion up to this picture: the drag and its scrolling, or the scrolling to where the wheel and the
// followed player ask, and the rows on their way to new places.
void DemoPlayerListNode::animate(const Rect& body)
{
    const double now = hfe::g_system ? hfe::g_system->getWallClockTime() : 0.0;
    const float step = now > m_clock ? clamped(static_cast<float>(now - m_clock), 0.0f, 0.1f) : 0.0f;
    m_clock = now;
    const float most = maxScroll(body);
    if (m_dragging && placeOf(m_pressedPlayer) >= 0)
        drag(body, step);
    else if (!m_thumbHeld)
        m_scroll = std::fabs(m_scrollTarget - m_scroll) < 0.25f
            ? m_scrollTarget : m_scroll + (m_scrollTarget - m_scroll) * easing(step);
    m_scroll = clamped(m_scroll, 0.0f, most);

    std::map<int, float> rowY;
    for (std::size_t i = 0; i < m_players.size(); ++i) {
        const int id = m_players[i];
        const float place = rowHeight * static_cast<float>(i);
        const std::map<int, float>::const_iterator last = m_rowY.find(id);
        float y = place;
        if (last != m_rowY.end()) {
            y = last->second;
            if (!(m_dragging && id == m_pressedPlayer))
                y = std::fabs(place - y) < 0.25f ? place : y + (place - y) * easing(step);
        }
        rowY[id] = y;
    }
    m_rowY.swap(rowY);
}

bool DemoPlayerListNode::updateSelf(System* system, const NodeState*, const Rect* bounds, float)
{
    hfe::IGameClient* const client = demoClient();
    if (!client)
        return true;
    // The wall clock: the same at every playback speed and in a pause.
    const double now = hfe::g_system ? hfe::g_system->getWallClockTime() : 0.0;
    const bool opened = m_updateClock < 0.0 || now - m_updateClock > hiddenSeconds || now < m_updateClock;
    m_updateClock = now;

    m_players = hfe::DemoPlayerOrder::get().players();
    const Rect body = bodyOf(*bounds);
    const float most = maxScroll(body);
    const float* const pointer = system->getPointerPosition();
    const float pointerX = pointer[0], pointerY = pointer[1];
    m_pointerY = pointerY;
    const bool overBody = contains(body, pointerX, pointerY);
    hfe::menu::Ref2System* const hud = static_cast<hfe::menu::Ref2System*>(system);
    const bool pressed = hud->pointerPressed();

    if (opened) {
        m_clock = now;
        m_rowY.clear();
        m_wasPressed = true;                               // a button already down is no press here
        m_pressedPlayer = -1;
        m_dragging = m_thumbHeld = false;
    }
    if (m_pressedPlayer >= 0 && placeOf(m_pressedPlayer) < 0) {    // he left
        m_pressedPlayer = -1;
        m_dragging = false;
    }

    const int underPointer = overBody && pointerX < body.x + body.width - barWidth - barInset - barReach
        ? static_cast<int>(std::floor((pointerY - body.y + m_scroll) / rowHeight)) : -1;
    const bool onRow = underPointer >= 0 && underPointer < static_cast<int>(m_players.size());

    if (pressed && !m_wasPressed && overBody) {
        if (onRow) {
            m_pressedPlayer = m_players[underPointer];
            m_pressY = pointerY;
            m_grabY = pointerY - body.y + m_scroll - rowHeight * static_cast<float>(underPointer);
            m_leftEdges = false;
        } else if (most > 0.0f && pointerX >= body.x + body.width - barWidth - barInset - barReach) {
            float top, height;
            thumbOf(body, &top, &height);
            m_thumbHeld = true;
            m_thumbGrabY = pointerY >= top && pointerY < top + height ? pointerY - top : height * 0.5f;
        }
    } else if (!pressed) {
        if (m_pressedPlayer >= 0 && !m_dragging && onRow && m_players[underPointer] == m_pressedPlayer) {
            client->followDemoPlayer(m_pressedPlayer);
            if (hfe::g_bfSound)
                hfe::g_bfSound->playSound("rosePress");
        }
        m_pressedPlayer = -1;
        m_dragging = m_thumbHeld = false;
    }
    m_wasPressed = pressed;

    if (m_pressedPlayer >= 0 && !m_dragging && std::fabs(pointerY - m_pressY) >= dragStart)
        m_dragging = true;
    if (m_thumbHeld) {
        float top, height;
        thumbOf(body, &top, &height);
        if (body.height > height)
            m_scroll = (pointerY - m_thumbGrabY - body.y) / (body.height - height) * most;
        m_scroll = m_scrollTarget = clamped(m_scroll, 0.0f, most);
    } else if (!m_dragging) {
        if (contains(*bounds, pointerX, pointerY))
            m_scrollTarget -= wheelRows * rowHeight * static_cast<float>(hud->wheelSteps());
        // The followed player comes into view when the list opens and when the view goes to another.
        const int followed = client->getIsDemoFreeFlying() ? -1 : client->getCurrentDemoPlayerId();
        const int place = placeOf(followed);
        if ((opened || followed != m_followed) && place >= 0 && m_pressedPlayer < 0) {
            const float y = rowHeight * static_cast<float>(place);
            if (y < m_scrollTarget || y + rowHeight > m_scrollTarget + body.height)
                m_scrollTarget = std::floor(y - (body.height - rowHeight) * 0.5f);
        }
        m_followed = followed;
        m_scrollTarget = clamped(m_scrollTarget, 0.0f, most);
        if (opened)
            m_scroll = m_scrollTarget;
    }

    m_hovered = onRow && !m_dragging && !m_thumbHeld ? m_players[underPointer] : -1;
    if (m_pressedPlayer >= 0 || m_thumbHeld || contains(*bounds, pointerX, pointerY))
        system->setPointerOwner(this);                     // nothing behind the list takes the click
    return true;
}

void DemoPlayerListNode::drawBox(System* system, const Rect& box, const Rect* clip, const Color& color,
                                 RenderContext* context, int texture) const
{
    Quad quad(&box, clip, &color);
    drawContextTexture(context, system, texture, &quad);
}

float DemoPlayerListNode::textWidth(System* system, const std::wstring& text) const
{
    float width = 0.0f;
    for (std::size_t i = 0; i < text.size(); ++i) {
        GlyphMetrics metrics = {};
        if (system->getGlyphMetrics(text[i], m_font, &metrics))
            width += metrics.leftBearing + metrics.width + metrics.rightBearing;
    }
    return width;
}

// One line, cut with dots where it would pass width.
void DemoPlayerListNode::drawText(System* system, const std::wstring& text, float x, float y, float width, float z,
                                  const Rect* clip, const Color& color, RenderContext* context)
{
    std::wstring shown = text;
    if (textWidth(system, shown) > width) {
        while (!shown.empty() && textWidth(system, shown + L"...") > width)
            shown.erase(shown.size() - 1);
        shown += L"...";
    }
    m_style.prepareFont();
    float penX = x, penY = y;
    for (std::size_t i = 0; i < shown.size(); ++i) {
        GlyphMetrics metrics = {};
        if (!system->getGlyphMetrics(shown[i], m_font, &metrics))
            continue;
        penX += metrics.leftBearing;
        Rect glyph = { 0.0f, 0.0f, metrics.width, metrics.height, z };
        m_style.positionGlyph(&glyph, &metrics, &penX, &penY);
        Quad quad(&glyph, clip, &color);
        drawContextCharacter(context, system, shown[i], m_font, static_cast<int>(i), &quad);
        penX += metrics.width + metrics.rightBearing;
    }
}

// y: the row's top in the body. A player Space passes over, dead or not yet in the world, is dimmed.
void DemoPlayerListNode::drawRow(System* system, int playerId, float y, const Rect& body, const Rect* clip,
                                 RenderContext* context)
{
    hfe::world::IPlayer* const player = hfe::world::playerManager->getPlayerFromId(playerId);
    if (!player)
        return;
    const int team = player->getTeam();
    const float* const tint = hfe::demoBar::teamColors[team == 1 || team == 2 ? team : 0];
    const bool living = player->getIsAlive() && player->getVehicle();
    const Color color = { tint[0], tint[1], tint[2], living ? 1.0f : 0.42f };
    const Rect grip = { body.x + gripInset, body.y + y + (rowHeight - gripHeight) * 0.5f, gripWidth, gripHeight,
                        body.z };
    const bool lit = playerId == m_hovered || (m_dragging && playerId == m_pressedPlayer);
    drawBox(system, grip, clip, lit ? gripLitColor : gripColor, context, m_pictures.grip);
    // The middle of the font's line is 8 below its pen.
    drawText(system, hfe::toWideString(player->getName()), body.x + textInset, body.y + y + rowHeight * 0.5f - 8.0f,
             body.width - textInset - barWidth - barInset - barReach, body.z, clip, color, context);
}

void DemoPlayerListNode::paintSelf(System* system, const NodeState*, const Rect* bounds, const Rect* clip,
                                   RenderContext* context)
{
    if (!demoClient())
        return;
    drawBox(system, *bounds, clip, panelColor, context);
    const Rect header = { bounds->x, bounds->y, bounds->width, headerHeight, bounds->z };
    drawBox(system, header, clip, headerColor, context);
    const Rect camera = { header.x + headerInset, header.y + 4.0f, 14.0f, 10.0f, header.z };
    const Rect order = { camera.x + camera.width + 5.0f, camera.y, 8.0f, 10.0f, header.z };
    drawBox(system, camera, clip, white, context, m_pictures.camera);
    drawBox(system, order, clip, white, context, m_pictures.order);

    // The rows are cut at the body's edges, and wherever the HUD itself is.
    const Rect body = bodyOf(*bounds);
    animate(body);
    Rect rows = body;
    if (clip) {
        const float right = std::min(rows.x + rows.width, clip->x + clip->width);
        const float bottom = std::min(rows.y + rows.height, clip->y + clip->height);
        rows.x = std::max(rows.x, clip->x);
        rows.y = std::max(rows.y, clip->y);
        rows.width = std::max(0.0f, right - rows.x);
        rows.height = std::max(0.0f, bottom - rows.y);
    }
    const int dragged = m_dragging ? m_pressedPlayer : -1;
    for (std::size_t i = 0; i < m_players.size(); ++i) {
        const int id = m_players[i];
        const std::map<int, float>::const_iterator at = m_rowY.find(id);
        if (id == dragged || at == m_rowY.end())
            continue;
        const float y = at->second - m_scroll;
        if (y + rowHeight <= 0.0f || y >= body.height)
            continue;
        const Rect row = { body.x, body.y + y, body.width - barWidth - 2.0f * barInset, rowHeight, body.z };
        if (id == m_followed)
            drawBox(system, row, &rows, followedColor, context);
        if (id == m_hovered)
            drawBox(system, row, &rows, hoveredColor, context);
        drawRow(system, id, y, body, &rows, context);
    }
    const std::map<int, float>::const_iterator held = m_rowY.find(dragged);
    if (dragged >= 0 && held != m_rowY.end()) {
        const float y = held->second - m_scroll;
        const Rect row = { body.x, body.y + y, body.width - barWidth - 2.0f * barInset, rowHeight, body.z };
        const Rect topLine = { row.x, row.y, row.width, 1.0f, row.z };
        const Rect bottomLine = { row.x, row.y + rowHeight - 1.0f, row.width, 1.0f, row.z };
        drawBox(system, row, &rows, draggedColor, context);
        if (dragged == m_followed)
            drawBox(system, row, &rows, followedColor, context);
        drawBox(system, topLine, &rows, barColor, context);
        drawBox(system, bottomLine, &rows, barColor, context);
        drawRow(system, dragged, y, body, &rows, context);
    }

    if (maxScroll(body) > 0.0f) {
        float top, height;
        thumbOf(body, &top, &height);
        const float x = body.x + body.width - barWidth - barInset;
        const Rect back = { x, body.y, barWidth, body.height, body.z };
        const Rect thumb = { x, top, barWidth, height, body.z };
        drawBox(system, back, clip, barBackColor, context);
        drawBox(system, thumb, clip, barColor, context);
    }
}
} }
#endif
