// [CHOSEN, not recovered] OpenBF2's demo viewer: names and health bars over the world (see the header).
#include "DemoPlayerTagsNode.h"
#if !DEDICATED
#include "Ref2System.h"
#include "../Core/Ids.h"
#include "../Core/StringUtil.h"
#include "../Core/System.h"
#include "../External/BFMeme/Effect.h"
#include "../External/BFMeme/System.h"
#include "../External/BFMeme/TypeDescriptor.h"
#include "../Game/DemoProgressBarLayout.h"
#include "../Game/DemoRecorder/DemoSpectatorCamera.h"
#include "../Game/DemoRecorder/DemoTimeline.h"
#include "../Game/DemoRecorder/DemoViewerOverlay.h"
#include "../Game/IGame.h"
#include "../Game/HudInformationLayer.h"
#include "../Game/Main/BF2.h"
#include "../Game/Objects/GameLogicComp/IArmorGLComp.h"
#include "../Game/Objects/IObject.h"
#include "../Game/Objects/IObjectTemplate.h"
#include "../Game/Objects/IPlayer.h"
#include "../Math/Mat4.h"
#include "../RendMisc/IRenderView.h"
#include "../Scene/Object/ObjectManager.h"
#include "../Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "../Scene/Object/PlayerManager.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
namespace dice { namespace hfe { namespace world {
// ObjectSpawner.cpp: the first engine among an object, its children and its siblings.
void getEngineFromChildsAndSiblings(IObject* object, IObject*& out);
} } }
namespace dice { namespace meme {
namespace {
using hfe::Mat4;
using hfe::Vec3;
namespace world = hfe::world;

// How far over a soldier's eyes his tag stands; over the middle of his body, where his position is, when he
// waits for a medic.
const float overEyes        = 0.45f;
const float overMiddle      = 0.60f;
// Over a vehicle's own place: this share of its radius and a little more, as the game's name tags have
// it, within these bounds.
const float vehicleRadiusShare = 0.35f;
const float vehicleRise     = 0.45f;
const float vehicleLowest   = 1.6f;
const float vehicleHighest  = 6.0f;

// The bar, in HUD units, near and (at barFarMetres and past it) far.
const float soldierBarWidth = 34.0f;
const float vehicleBarWidth = 50.0f;
const float barHeight       = 4.0f;
const float barFarScale     = 0.5f;
const float barNearMetres   = 25.0f;
const float barFarMetres    = 350.0f;
const float barToName       = 2.0f;
const float nameLine        = 16.0f;                       // the font's line; its middle is 8 below its pen
const float nameInk         = 11.0f;                       // what the letters take of it
const float nameStep        = 12.0f;                       // from one name of a vehicle's to the next

// Tags get fainter from the first distance to the second, or to the end of the range when that is nearer;
// over the last share of the range they go away, so that none pops in or out.
const float fadeNearMetres  = 120.0f;
const float fadeFarMetres   = 700.0f;
const float faintest        = 0.5f;
const float rangeEdgeShare  = 0.08f;
const float waitingAlpha    = 0.65f;                       // a player waiting for a medic
// The camera this near a vehicle's side gets the names of all in it.
const float crewMetres      = 25.0f;
// An empty vehicle's bar shows up to here: no name says who is in it.
const float emptyVehicleMetres = 300.0f;
const double listSeconds    = 0.5;

const Color healthColor     = { 0.36f, 0.83f, 0.36f, 1.0f };
const Color goneColor       = { 0.20f, 0.21f, 0.21f, 0.85f };

float clamped(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}
Color faded(const Color& color, float alpha)
{
    const Color result = { color.r, color.g, color.b, color.a * alpha };
    return result;
}

// A share of the whole, 0 to 1; false for an object without armor.
bool healthOf(world::IObject* object, float* health)
{
    world::IArmorGLComp* const armor = object ? static_cast<world::IArmorGLComp*>(
        object->queryComponent(world::IID_IArmorGLComp, world::IID_IArmorGLComp)) : nullptr;
    if (!armor || !(armor->getMaxHitPoints() > 0.0f))
        return false;
    *health = clamped(armor->getHitPoints() / armor->getMaxHitPoints(), 0.0f, 1.0f);
    return true;
}

Vec3 tagPlace(world::IObject* soldier, bool waiting)
{
    Mat4 eyes;
    Vec3 at = soldier->getAbsolutePosition();
    if (!waiting && hfe::demoSoldierView(soldier, eyes)) {
        at.x = eyes.m[12];
        at.y = eyes.m[13] + overEyes;
        at.z = eyes.m[14];
    } else {
        at.y += overMiddle;
    }
    return at;
}

// Those in a vehicle, in the order of its seats.
typedef std::vector<world::IPlayer*> Crew;
void sortBySeat(world::IObject* root, Crew* crew)
{
    world::IPlayerControlObject* const control = static_cast<world::IPlayerControlObject*>(
        root->queryInterface(world::IID_IPlayerControlObject));
    const std::map<int, world::IPlayerControlObject*>* const seats = control ? control->getPcos() : nullptr;
    if (!seats)
        return;
    Crew::iterator next = crew->begin();
    for (std::map<int, world::IPlayerControlObject*>::const_iterator it = seats->begin(); it != seats->end(); ++it) {
        const Crew::iterator found = it->second && it->second->isOccupied()
            ? std::find(next, crew->end(), it->second->getOccupingPlayer()) : crew->end();
        if (found != crew->end())
            std::rotate(next++, found, found + 1);
    }
}

// The scene's camera, as the world was drawn with it, and the HUD's extent around the screen's middle.
struct Screen {
    Mat4 toClip;
    Vec3 eye;
    float halfWidth;
    float zoom;                                            // 1 in the game's own free view
    float range;                                           // metres, 0 for no limit

    // False out of the range, behind the camera or well off the screen.
    bool place(const Vec3& at, float* x, float* y, float* distance, float* alpha, float* metresAway = nullptr) const
    {
        const float* const m = toClip.m;
        const float w = at.x * m[3] + at.y * m[7] + at.z * m[11] + m[15];
        if (w < 0.3f)
            return false;
        *x = (at.x * m[0] + at.y * m[4] + at.z * m[8] + m[12]) / w * halfWidth;
        *y = -(at.x * m[1] + at.y * m[5] + at.z * m[9] + m[13]) / w * 300.0f;
        const float dx = at.x - eye.x, dy = at.y - eye.y, dz = at.z - eye.z;
        const float metres = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (range > 0.0f && metres >= range)
            return false;
        *distance = metres / zoom;
        if (metresAway)
            *metresAway = metres;
        const float fadeTo = range > 0.0f && range < fadeFarMetres ? range : fadeFarMetres;
        const float fadeFrom = std::min(fadeNearMetres, fadeTo * 0.5f);
        *alpha = 1.0f - (1.0f - faintest) * clamped((metres - fadeFrom) / (fadeTo - fadeFrom), 0.0f, 1.0f);
        if (range > 0.0f)
            *alpha *= clamped((range - metres) / (range * rangeEdgeShare), 0.0f, 1.0f);
        return *x > -halfWidth - 60.0f && *x < halfWidth + 60.0f && *y > -310.0f && *y < 330.0f;
    }
};

bool screenOf(System* system, Screen* screen)
{
    hfe::menu::Ref2System* const hud = static_cast<hfe::menu::Ref2System*>(system);
    hfe::dx9rend::IRenderView* const scene =
        static_cast<hfe::dx9rend::IRenderView*>(hud->getPreviousRenderView());
    if (!scene)
        return false;
    screen->toClip = *scene->getViewProjectionMatrixPtr();
    const Mat4& camera = *scene->getViewMatrixPtr();
    screen->eye.x = camera.m[12];
    screen->eye.y = camera.m[13];
    screen->eye.z = camera.m[14];
    // getWidthForWindow reads the scene's view, which is not the current one while the HUD is drawn.
    screen->halfWidth = static_cast<hfe::dx9rend::IRenderView*>(hud->getRenderView())->getOrthoWidth() * 0.5f;
    // The game's free view is one radian high.
    const float upright = std::fabs(scene->getProjectionMatrixPtr()->m[5]) * std::tan(0.5f);
    screen->zoom = upright > 0.01f ? upright : 1.0f;
    screen->range = static_cast<float>(hfe::demoTagRange());
    return true;
}
}

DemoPlayerTagsNode::DemoPlayerTagsNode(const char* name, int font)
    : m_name(name ? name : ""), m_font(font), m_style("", font), m_listClock(-1.0)
{
}
TypeDescriptor* DemoPlayerTagsNode::getClassType()
{
    static ClassTypeDescriptor<DemoPlayerTagsNode, Node> type("dice::meme::DemoPlayerTagsNode");
    return &type;
}
TypeDescriptor* DemoPlayerTagsNode::getType() { return getClassType(); }
unsigned int DemoPlayerTagsNode::getObjectSize() { return sizeof(DemoPlayerTagsNode); }
const char* DemoPlayerTagsNode::getName() { return m_name.c_str(); }
bool DemoPlayerTagsNode::setName(const char* name) { m_name = name ? name : ""; return true; }
bool DemoPlayerTagsNode::slot_0x24() { return true; }

// A vehicle, against a weapon on its stand: who uses that one is out in the open, and his own health is
// the one to show.
bool DemoPlayerTagsNode::moves(world::IObject* root)
{
    const unsigned int id = root->getTemplate()->getId();
    const std::map<unsigned int, bool>::const_iterator known = m_moves.find(id);
    if (known != m_moves.end())
        return known->second;
    world::IObject* engine = nullptr;
    world::getEngineFromChildsAndSiblings(root->getChild(), engine);
    return m_moves[id] = engine != nullptr;
}

// Ids, not objects: one may be gone by the next picture.
void DemoPlayerTagsNode::listEmptyVehicles()
{
    const double now = hfe::g_system ? hfe::g_system->getWallClockTime() : 0.0;
    if (m_listClock >= 0.0 && now >= m_listClock && now - m_listClock < listSeconds)
        return;
    m_listClock = now;
    m_emptyVehicles.clear();
    const std::map<unsigned int, world::IObject*>& objects = world::objectManager->getAllRegisteredObjects();
    for (std::map<unsigned int, world::IObject*>::const_iterator it = objects.begin(); it != objects.end(); ++it)
        if (it->second && hfe::demoIsVehicle(it->second) && moves(it->second))
            m_emptyVehicles.push_back(it->first);
}

DemoPlayerTagsNode::Name DemoPlayerTagsNode::nameOf(world::IPlayer* player)
{
    const Name name = { hfe::toWideString(player->getName()), player->getTeam() };
    return name;
}

void DemoPlayerTagsNode::listTags(System* system, bool names, bool bars)
{
    m_tags.clear();
    Screen screen;
    if (!screenOf(system, &screen))
        return;
    // In first person the view is inside what its player's tag would stand on.
    world::IPlayer* const viewer = hfe::demoFirstPersonPlayer() >= 0
        ? world::playerManager->getPlayerFromId(hfe::demoFirstPersonPlayer()) : nullptr;
    world::IObject* const viewerRoot = viewer && viewer->getVehicle()
        ? world::getRootParent(viewer->getVehicle()) : nullptr;

    std::map<world::IObject*, Crew> inVehicle;
    for (int id = 0; id < 256; ++id) {
        world::IPlayer* const player = world::playerManager->getPlayerFromId(id);
        if (!player || !player->getIsAlive() || !player->getVehicle())
            continue;
        world::IObject* const root = world::getRootParent(player->getVehicle());
        if (root->getTemplate()->getClassID() == world::CID_FreeCameraTemplate)
            continue;
        if (root != player->getDefaultVehicle() && hfe::demoIsVehicle(root) && moves(root)) {
            inVehicle[root].push_back(player);
            continue;
        }
        // On foot, on a ladder, under a parachute or at a weapon on its stand.
        world::IObject* const soldier = player->getDefaultVehicle();
        if (root == viewerRoot || player == viewer || !soldier)
            continue;
        Tag tag;
        tag.vehicle = false;
        tag.health = 0.0f;
        tag.hasHealth = healthOf(soldier, &tag.health);
        const Vec3 at = tagPlace(soldier, tag.hasHealth && tag.health <= 0.0f);
        if (!screen.place(at, &tag.x, &tag.y, &tag.distance, &tag.alpha))
            continue;
        if (names)
            tag.names.push_back(nameOf(player));
        m_tags.push_back(tag);
    }

    if (bars) {
        listEmptyVehicles();
        for (std::size_t i = 0; i < m_emptyVehicles.size(); ++i)
            if (world::IObject* const object =
                    world::objectManager->getRegisteredObject(static_cast<int>(m_emptyVehicles[i])))
                if (hfe::demoIsVehicle(object))
                    inVehicle.insert(std::make_pair(object, Crew()));
    }
    for (std::map<world::IObject*, Crew>::iterator it = inVehicle.begin(); it != inVehicle.end(); ++it) {
        world::IObject* const root = it->first;
        Crew& crew = it->second;
        if (root == viewerRoot)
            continue;
        Tag tag;
        tag.vehicle = true;
        tag.health = 0.0f;
        tag.hasHealth = healthOf(root, &tag.health);
        if (crew.empty() && !(tag.hasHealth && tag.health > 0.0f))
            continue;                                      // a wreck
        Vec3 at = root->getAbsolutePosition();
        at.y += clamped(root->getVisualBoundingRadius() * vehicleRadiusShare + vehicleRise, vehicleLowest,
                        vehicleHighest);
        float metres = 0.0f;
        if (!screen.place(at, &tag.x, &tag.y, &tag.distance, &tag.alpha, &metres)
            || (crew.empty() && tag.distance > emptyVehicleMetres))
            continue;
        if (names && !crew.empty()) {
            sortBySeat(root, &crew);
            const bool all = metres < crewMetres + root->getVisualBoundingRadius();
            for (std::size_t i = 0; i < (all ? crew.size() : 1); ++i)
                tag.names.push_back(nameOf(crew[i]));
            if (!all && crew.size() > 1) {
                char more[16];
                std::snprintf(more, sizeof(more), "  [+%d]", static_cast<int>(crew.size()) - 1);
                tag.names[0].text += hfe::toWideString(more);
            }
        }
        m_tags.push_back(tag);
    }
    std::stable_sort(m_tags.begin(), m_tags.end(),
                     [](const Tag& a, const Tag& b) { return a.distance > b.distance; });
}

void DemoPlayerTagsNode::drawBox(System* system, const Rect& box, const Rect* clip, const Color& color,
                                 RenderContext* context) const
{
    Quad quad(&box, clip, &color);
    drawContextTexture(context, system, 0, &quad);
}

// Its lower edge at the tag's place: what is left, then what is gone.
void DemoPlayerTagsNode::drawBar(System* system, const Tag& tag, float alpha, const Rect* clip,
                                 RenderContext* context) const
{
    const float far = clamped((tag.distance - barNearMetres) / (barFarMetres - barNearMetres), 0.0f, 1.0f);
    const float scale = 1.0f - (1.0f - barFarScale) * far;
    const float width = (tag.vehicle ? vehicleBarWidth : soldierBarWidth) * scale;
    const float height = std::max(2.5f, barHeight * scale);
    const float healthWidth = width * tag.health;
    const Rect left = { tag.x - width * 0.5f, tag.y - height, healthWidth, height, 0.0f };
    const Rect gone = { left.x + healthWidth, left.y, width - healthWidth, height, 0.0f };
    if (left.width > 0.0f)
        drawBox(system, left, clip, faded(healthColor, alpha), context);
    if (gone.width > 0.0f)
        drawBox(system, gone, clip, faded(goneColor, alpha), context);
}

// y: the letters' lower edge.
void DemoPlayerTagsNode::drawName(System* system, const Name& name, float x, float y, float alpha,
                                  const Rect* clip, RenderContext* context)
{
    float width = 0.0f;
    for (std::size_t i = 0; i < name.text.size(); ++i) {
        GlyphMetrics metrics = {};
        if (system->getGlyphMetrics(name.text[i], m_font, &metrics))
            width += metrics.leftBearing + metrics.width + metrics.rightBearing;
    }
    const float* const tint = hfe::demoBar::teamColors[name.team == 1 || name.team == 2 ? name.team : 0];
    const Color color = { tint[0], tint[1], tint[2], alpha };
    m_style.prepareFont();
    float penX = x - width * 0.5f;
    float penY = y - (nameLine + nameInk) * 0.5f;
    for (std::size_t i = 0; i < name.text.size(); ++i) {
        GlyphMetrics metrics = {};
        if (!system->getGlyphMetrics(name.text[i], m_font, &metrics))
            continue;
        penX += metrics.leftBearing;
        Rect glyph = { 0.0f, 0.0f, metrics.width, metrics.height, 0.0f };
        m_style.positionGlyph(&glyph, &metrics, &penX, &penY);
        Quad quad(&glyph, clip, &color);
        drawContextCharacter(context, system, name.text[i], m_font, static_cast<int>(i), &quad);
        penX += metrics.width + metrics.rightBearing;
    }
}

void DemoPlayerTagsNode::paintSelf(System* system, const NodeState*, const Rect*, const Rect* clip,
                                   RenderContext* context)
{
    const bool names = hfe::demoPlayerNames();
    const bool bars = hfe::demoHealthBars();
    if ((!names && !bars) || !hfe::game || !hfe::game->isPlayingDemo() || hfe::demoCinematicView()
        || !world::playerManager || !world::objectManager)
        return;
    listTags(system, names, bars);

    // The bars, then the names: one change of picture for all of them.
    for (std::size_t i = 0; i < m_tags.size(); ++i) {
        const Tag& tag = m_tags[i];
        if (bars && tag.hasHealth)
            drawBar(system, tag, tag.alpha, clip, context);
    }
    if (!names)
        return;
    for (std::size_t i = 0; i < m_tags.size(); ++i) {
        const Tag& tag = m_tags[i];
        const bool waiting = !tag.vehicle && tag.hasHealth && tag.health <= 0.0f;
        const float alpha = tag.alpha * (waiting ? waitingAlpha : 1.0f);
        const float bar = bars && tag.hasHealth ? barHeight + barToName : 0.0f;
        for (std::size_t line = 0; line < tag.names.size(); ++line)
            drawName(system, tag.names[line], tag.x, tag.y - bar - nameStep * (tag.names.size() - 1 - line), alpha,
                     clip, context);
    }
}
} }
#endif
