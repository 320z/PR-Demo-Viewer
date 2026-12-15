// [CHOSEN, not recovered] OpenBF2's demo viewer: the names and descriptions of the bar's controls (see the
// header).
#include "DemoTipNode.h"
#if !DEDICATED
#include "DemoViewerTexts.h"
#include "Ref2System.h"
#include "../Core/StringUtil.h"
#include "../Core/System.h"
#include "../External/BFMeme/Effect.h"
#include "../External/BFMeme/System.h"
#include "../External/BFMeme/TypeDescriptor.h"
#include "../Game/DemoRecorder/DemoSpectatorCamera.h"
#include "../Game/DemoRecorder/DemoViewerKeys.h"   // the keys a description names
#include "../Game/HudInformationLayer.h"
#include "../Game/Main/BF2ClientSeams.h"
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <sstream>
namespace dice { namespace meme {
namespace {
using namespace hfe::demoBar;
using hfe::hud::DemoText;
using hfe::hud::DemoTip;
namespace texts = hfe::hud::demoTexts;

const double describeAfter  = 2.0;                         // seconds on the same control
// Longer without an update and the bar was closed.
const double hiddenSeconds  = 0.5;
const float gapOverBar      = 3.0f;                        // between a tip and what it stands over
const float gapToEdge       = 4.0f;
const float insetX          = 7.0f;
const float insetY          = 2.0f;
const float nameHeight      = 16.0f;
const float lineHeight      = 14.0f;
const float describedWidth  = 236.0f;                      // a description's lines are no wider

const Color backColor       = { 0.0f, 0.0f, 0.0f, 0.86f };
const Color borderColor     = { 0.827f, 0.824f, 0.702f, 0.60f };
const Color nameColor       = { 0.937f, 0.929f, 0.831f, 1.0f };
const Color describedColor  = { 0.78f, 0.775f, 0.69f, 1.0f };

typedef hfe::demoBar::Rect Place;

// The names of a key's binds, with "or" between them.
// A name that ends in a mark (the comma's, the period's, Shift+-) goes in quotes, so the sentence's own
// commas and period do not run into it: "Shortcuts: ",", "." and "/".".
std::wstring sentenceName(const std::wstring& name)
{
    if (!name.empty() && !std::iswalnum(name[name.size() - 1]))
        return L"\"" + name + L"\"";
    return name;
}

std::wstring joinedNames(const std::vector<std::wstring>& names)
{
    std::wstring text;
    for (std::size_t i = 0; i < names.size(); ++i)
        text += (i ? L" " + std::wstring(texts::orWord.get()) + L" " : std::wstring()) + sentenceName(names[i]);
    return text;
}

// The sentence a description ends with: "Shortcut: P.", "Shortcuts: P or Shift+P." or, for more than
// one action (the field of view's), "Shortcuts: A, B and C."; none without binds.
std::wstring keySentence(hfe::DemoKey first, hfe::DemoKey second = hfe::demoKeyCount,
                         hfe::DemoKey third = hfe::demoKeyCount)
{
    const hfe::DemoKey keys[3] = { first, second, third };
    std::vector<std::wstring> parts;
    std::size_t count = 0;
    for (int i = 0; i < 3; ++i)
    {
        if (keys[i] == hfe::demoKeyCount)
            continue;
        const std::vector<std::wstring> names = hfe::demoKeyNames(keys[i]);
        count += names.size();
        if (!names.empty())
            parts.push_back(joinedNames(names));
    }
    if (count == 0)
        return std::wstring();
    std::wstring text;
    for (std::size_t i = 0; i < parts.size(); ++i)
        text += (i == 0 ? std::wstring() : i + 1 == parts.size() ? L" " + std::wstring(texts::andWord.get()) + L" "
                                                                  : std::wstring(L", ")) + parts[i];
    return L" " + std::wstring(count > 1 ? texts::keysWord.get() : texts::keyWord.get()) + L": " + text + L".";
}

void replaceAll(std::wstring& text, const std::wstring& from, const std::wstring& to)
{
    for (std::size_t at = text.find(from); at != std::wstring::npos; at = text.find(from, at + to.size()))
        text.replace(at, from.size(), to);
}

// The actions a control does the same as, in the order its shortcuts are named; none: demoKeyCount.
void tipKeys(const DemoTip& tip, hfe::DemoKey keys[3])
{
    keys[0] = keys[1] = keys[2] = hfe::demoKeyCount;
    if (&tip == &texts::pause || &tip == &texts::play)
        keys[0] = hfe::DemoKey_Pause;
    else if (&tip == &texts::back)
        keys[0] = hfe::DemoKey_Back10;
    else if (&tip == &texts::forward)
        keys[0] = hfe::DemoKey_Forward10;
    else if (&tip == &texts::lock)
        keys[0] = hfe::DemoKey_CameraLock;
    else if (&tip == &texts::fov)
    {
        keys[0] = hfe::DemoKey_FovNarrower;
        keys[1] = hfe::DemoKey_FovWider;
        keys[2] = hfe::DemoKey_FovOriginal;
    }
    else if (&tip == &texts::speed)
    {
        keys[0] = hfe::DemoKey_Faster;
        keys[1] = hfe::DemoKey_Slower;
    }
    else if (&tip == &texts::smoothing)
        keys[0] = hfe::DemoKey_Smoothing;
    else if (&tip == &texts::fog)
    {
        keys[0] = hfe::DemoKey_LessFog;
        keys[1] = hfe::DemoKey_MoreFog;
    }
    else if (&tip == &texts::lockPart)
        keys[0] = hfe::DemoKey_LockPart;
    else if (&tip == &texts::flight)
        keys[0] = hfe::DemoKey_Flight;
    else if (&tip == &texts::tagRange)
    {
        keys[0] = hfe::DemoKey_TagsNearer;
        keys[1] = hfe::DemoKey_TagsFarther;
    }
    else if (&tip == &texts::roll)
        keys[0] = hfe::DemoKey_Roll;
    else if (&tip == &texts::cinema)
        keys[0] = hfe::DemoKey_Cinema;
    else if (&tip == &texts::sight)
        keys[0] = hfe::DemoKey_SightLine;
    else if (&tip == &texts::walls)
        keys[0] = hfe::DemoKey_Walls;
    else if (&tip == &texts::names)
        keys[0] = hfe::DemoKey_Names;
    else if (&tip == &texts::health)
        keys[0] = hfe::DemoKey_Health;
}

// A control's description, with the keys the player chose for it.
std::wstring describe(const DemoTip& tip)
{
    std::wstring text = tip.description.get();
    const std::wstring left = joinedNames(hfe::demoKeyNames(hfe::DemoKey_Left));
    const std::wstring right = joinedNames(hfe::demoKeyNames(hfe::DemoKey_Right));
    replaceAll(text, L"{left}", left.empty() ? L"-" : left);
    replaceAll(text, L"{right}", right.empty() ? L"-" : right);
    hfe::DemoKey keys[3];
    tipKeys(tip, keys);
    if (keys[0] != hfe::demoKeyCount)
        text += keySentence(keys[0], keys[1], keys[2]);
    return text;
}

// What a control's name ends with: its shortcuts in brackets with " / " between them, as the field of
// view's ("," / "." / ";"); nothing without any.
std::wstring nameKeys(const DemoTip& tip)
{
    hfe::DemoKey keys[3];
    tipKeys(tip, keys);
    std::wstring text;
    for (int i = 0; i < 3; ++i)
    {
        if (keys[i] == hfe::demoKeyCount)
            continue;
        const std::vector<std::wstring> names = hfe::demoKeyNames(keys[i]);
        for (std::size_t n = 0; n < names.size(); ++n)
            text += (text.empty() ? std::wstring() : std::wstring(L" / ")) + sentenceName(names[n]);
    }
    return text.empty() ? text : L" (" + text + L")";
}

bool contains(const Place& place, float x, float y)
{
    return x >= place.x && x < place.x + place.w && y >= place.y && y < place.y + place.h;
}

// The control at x, y in the HUD's 800x600, with the places the bar's script has them in
// (DemoViewerHudFiles.cpp).
DemoTipNode::Control controlAt(float x, float y, const hfe::HudInformationLayer& bar)
{
    const Layout places = layoutFor(builtExtra());
    DemoTipNode::Control found;
    int id = 0;
    const auto control = [&](const Place& place, const std::wstring& name, const DemoTip& tip, bool inList) {
        ++id;
        if (found.id || !contains(place, x, y))
            return;
        found.id = id;
        found.place = place;
        found.inList = inList;
        found.name = inList ? name : name + nameKeys(tip);   // a list's row is one choice, not the shortcut's
        found.description = describe(tip);
    };
    const auto button = [&](const Place& place, const DemoTip& tip) { control(place, tip.name.get(), tip, false); };

    // The open lists go over the rest; the box of an open list has it right above.
    for (int i = 0; i < lockPartCount; ++i) {
        const DemoTip& tip = texts::lockParts[hfe::demoLockOnFoot()][i];
        const Place row = { places.lockPartMenu.x, places.lockPartMenu.y + i * buttonH, places.lockPartMenu.w, buttonH };
        if (bar.demoLockPartMenuOpen())
            control(row, tip.name.get(), tip, true);
    }
    id = lockPartCount;
    for (int i = 0; i < flightCount; ++i) {
        const Place row = { places.flightMenu.x, places.flightMenu.y + i * buttonH, places.flightMenu.w, buttonH };
        if (bar.demoFlightMenuOpen())
            control(row, texts::flights[i].name.get(), texts::flights[i], true);
    }
    id = lockPartCount + flightCount;
    if (found.id || (bar.demoLockPartMenuOpen() && contains(places.lockPartSelect, x, y))
        || (bar.demoFlightMenuOpen() && contains(places.flightSelect, x, y)))
        return found;

    button(backButton, texts::back);
    button(pauseButton, bar.demoPlaying() ? texts::pause : texts::play);
    button(forwardButton, texts::forward);
    for (int i = 0; i < speedCount; ++i) {
        const Place place = { places.speedX0 + i * (speedW + speedGap), rowY, speedW, buttonH };
        control(place, texts::speed.name.get() + (L" " + hfe::toWideString(std::string(speedLabels[i]))), texts::speed,
                false);
    }
    for (int i = 0; i < smoothLevels; ++i) {
        const Place place = { places.smoothX0 + i * (smoothW + smoothGap), row2Y, smoothW, buttonH };
        control(place, i ? texts::smoothing.name.get() + (L" " + std::to_wstring(i)) : texts::smoothingOff.get(),
                texts::smoothing, false);
    }
    button(places.rollButton, texts::roll);
    button(places.cinemaButton, texts::cinema);
    button(places.lockButton, texts::lock);
    button(places.lockPartSelect, texts::lockPart);
    button(places.flightSelect, texts::flight);
    button(places.fovArea, texts::fov);
    for (int i = 0; i < fogLevels; ++i) {
        const Place place = { places.fogX0 + i * (smoothW + smoothGap), row2Y, smoothW, buttonH };
        control(place, i == 0 ? texts::fogOfMap.get() : i == fogLevels - 1 ? texts::fogNone.get()
                    : texts::fog.name.get() + (L" " + std::to_wstring(i)), texts::fog, false);
    }
    button(places.sightButton, texts::sight);
    button(places.wallsButton, texts::walls);
    button(places.namesButton, texts::names);
    button(places.healthButton, texts::health);
    if (bar.demoTagRangeOpen())
        button(places.tagRangeBox, texts::tagRange);
    return found;
}
}

DemoTipNode::DemoTipNode(const char* name, int font)
    : m_name(name ? name : ""), m_font(font), m_style("", font), m_since(0.0), m_updateClock(-1.0)
{
}
TypeDescriptor* DemoTipNode::getClassType()
{
    static ClassTypeDescriptor<DemoTipNode, Node> type("dice::meme::DemoTipNode");
    return &type;
}
TypeDescriptor* DemoTipNode::getType() { return getClassType(); }
unsigned int DemoTipNode::getObjectSize() { return sizeof(DemoTipNode); }
const char* DemoTipNode::getName() { return m_name.c_str(); }
bool DemoTipNode::setName(const char* name) { m_name = name ? name : ""; return true; }
bool DemoTipNode::slot_0x24() { return true; }

bool DemoTipNode::updateSelf(System* system, const NodeState*, const Rect* bounds, float)
{
    // The wall clock: the same at every playback speed and in a pause.
    const double now = hfe::g_system ? hfe::g_system->getWallClockTime() : 0.0;
    const bool opened = m_updateClock < 0.0 || now - m_updateClock > hiddenSeconds || now < m_updateClock;
    m_updateClock = now;
    const hfe::HudInformationLayer* const bar = static_cast<hfe::HudInformationLayer*>(hfe::g_hudInformationLayer);
    if (!bar || !bar->demoBarOpen()) {
        m_control = Control();
        return true;
    }
    // A press starts the wait again, and what it holds, a slider's handle, keeps its tip wherever the
    // pointer goes; a list it opens takes the box's place.
    if (static_cast<hfe::menu::Ref2System*>(system)->pointerPressed() && !opened) {
        m_since = now;
        if (!m_control.inList && (bar->demoLockPartMenuOpen() || bar->demoFlightMenuOpen()))
            m_control = Control();
        return true;
    }
    const float* const pointer = system->getPointerPosition();
    const Control control = controlAt(pointer[0] - bounds->x + tipLayer.x, pointer[1] - bounds->y + tipLayer.y, *bar);
    if (opened || control.id != m_control.id)
        m_since = now;
    m_control = control;
    return true;
}

float DemoTipNode::textWidth(System* system, const std::wstring& text) const
{
    float width = 0.0f;
    for (std::size_t i = 0; i < text.size(); ++i) {
        GlyphMetrics metrics = {};
        if (system->getGlyphMetrics(text[i], m_font, &metrics))
            width += metrics.leftBearing + metrics.width + metrics.rightBearing;
    }
    return width;
}

std::vector<std::wstring> DemoTipNode::wrapped(System* system, const std::wstring& text, float width) const
{
    std::vector<std::wstring> lines;
    std::wistringstream words(text);
    for (std::wstring word; words >> word;) {
        // "Key: P." stays together.
        std::wstring key;
        if (word[word.size() - 1] == L':' && words >> key)
            word += L" " + key;
        if (!lines.empty() && textWidth(system, lines.back() + L" " + word) <= width)
            lines.back() += L" " + word;
        else
            lines.push_back(word);
    }
    return lines;
}

void DemoTipNode::drawText(System* system, const std::wstring& text, float x, float y, float z, const Rect* clip,
                           const Color& color, RenderContext* context)
{
    m_style.prepareFont();
    float penX = x, penY = y;
    for (std::size_t i = 0; i < text.size(); ++i) {
        GlyphMetrics metrics = {};
        if (!system->getGlyphMetrics(text[i], m_font, &metrics))
            continue;
        penX += metrics.leftBearing;
        Rect glyph = { 0.0f, 0.0f, metrics.width, metrics.height, z };
        m_style.positionGlyph(&glyph, &metrics, &penX, &penY);
        Quad quad(&glyph, clip, &color);
        drawContextCharacter(context, system, text[i], m_font, static_cast<int>(i), &quad);
        penX += metrics.width + metrics.rightBearing;
    }
}

void DemoTipNode::paintSelf(System* system, const NodeState*, const Rect* bounds, const Rect* clip,
                            RenderContext* context)
{
    if (!m_control.id)
        return;
    const hfe::HudInformationLayer* const bar = static_cast<hfe::HudInformationLayer*>(hfe::g_hudInformationLayer);
    const double now = hfe::g_system ? hfe::g_system->getWallClockTime() : 0.0;
    std::vector<std::wstring> lines;
    if (now - m_since >= describeAfter)
        lines = wrapped(system, m_control.description, describedWidth);

    float width = textWidth(system, m_control.name);
    for (std::size_t i = 0; i < lines.size(); ++i)
        width = std::max(width, textWidth(system, lines[i]));
    width = std::ceil(width) + 2.0f * insetX;
    const float height = 2.0f * insetY + nameHeight + lineHeight * static_cast<float>(lines.size());

    // Over the bar, or over the strip of the names' distance where that one is; a list's, beside its row.
    const Layout places = layoutFor(builtExtra());
    const Place& place = m_control.place;
    float x, bottom;
    if (m_control.inList) {
        x = place.x + place.w + gapToEdge;
        bottom = static_cast<float>(place.y + place.h);
    } else {
        x = std::floor(place.x + (place.w - width) * 0.5f);
        x = std::max(places.left + gapToEdge, std::min(x, places.right - gapToEdge - width));
        const Place& strip = places.tagRangeBox;
        const bool overStrip = bar && bar->demoTagRangeOpen() && x + width > strip.x && x < strip.x + strip.w;
        bottom = (overStrip ? strip.y : panel.y) - gapOverBar;
    }
    const Rect box = { bounds->x - tipLayer.x + x, bounds->y - tipLayer.y + bottom - height, width, height, bounds->z };

    const auto fill = [&](float left, float top, float w, float h, const Color& color) {
        const Rect part = { box.x + left, box.y + top, w, h, box.z };
        Quad quad(&part, clip, &color);
        drawContextTexture(context, system, 0, &quad);
    };
    // The border leaves the corners out, which rounds them.
    fill(1.0f, 1.0f, width - 2.0f, height - 2.0f, backColor);
    fill(1.0f, 0.0f, width - 2.0f, 1.0f, borderColor);
    fill(1.0f, height - 1.0f, width - 2.0f, 1.0f, borderColor);
    fill(0.0f, 1.0f, 1.0f, height - 2.0f, borderColor);
    fill(width - 1.0f, 1.0f, 1.0f, height - 2.0f, borderColor);

    // The middle of the font's line is 8 below its pen.
    float top = box.y + insetY;
    drawText(system, m_control.name, box.x + insetX, top + nameHeight * 0.5f - 8.0f, box.z, clip, nameColor, context);
    top += nameHeight;
    for (std::size_t i = 0; i < lines.size(); ++i, top += lineHeight)
        drawText(system, lines[i], box.x + insetX, top + lineHeight * 0.5f - 8.0f, box.z, clip, describedColor, context);
}
} }
#endif
