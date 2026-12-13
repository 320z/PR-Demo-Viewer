// [CHOSEN, not recovered] OpenPR HUD support: PR's extra HUD variables, the hudItems commands
// PR's HUD scripts use, and PR's server-to-client message channel (see OpenPR.h). The variables'
// names, types and defaults are the ones PR's client extension, rhooks.dll, registers.
//
//   hudItems.add*   one argument, registers a new variable.
//   hudItems.set*   setInt, setWstring (bytes widened one by one); setWstringFromWcharPtr takes a
//                   raw pointer and is not supported here.
//   timed Showvar   sets the flag and clears it after the given seconds.
//   WeaponZoom      follows the zoom step of the shown player's weapon.
//
// The other values rhooks computes on the client (FCS, bleed, ability bar, network loss...) come
// from the local player's own input or simulation, which a demo does not carry. They are only
// registered here, with rhooks' defaults.
#include "OpenPR.h"
#if !DEDICATED

#include "../Core/ConsoleObjectMacro.h"
#include "../Core/SettingsRepostitory.h"
#include "../Core/System.h"
#include "../Game/HudInformationLayer.h"
#include "../Game/Main/BF2ClientSeams.h"   // g_hudInformationLayer
#include "../Core/Ids.h"                   // template class ids - the rhooks template extensions
#include "../Game/Objects/IObjectTemplate.h"
#include "../Scene/Object/ObjectTemplateUtil.h"  // getActiveTemplate / getActiveTemplateComponent
#include "../Game/Objects/StrategicObjectCompTemplate.h"
#include "../Game/Objects/IObject.h"
#include "../Game/Objects/IPlayer.h"
#include "../Game/Objects/IWeaponObject.h"
#include "../Menu/BF2HudManager.h"              // hudViewPlayer
#include "../Menu/Bf2TransformNode.h"            // alignHudSides
#include "../External/BFMeme/System.h"
#include "../External/BFMeme/TypeDescriptor.h"
#include "../Game/IGame.h"                      // game->isPlayingDemo
#include "../Scene/Object/ObjectTypes/Game/IPlayerControlObject.h"
#include "../Scene/Object/PlayerManager.h"

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dice { namespace hfe { namespace openpr {

namespace {

// Joins the game console list, which ModuleBF2::init registers (see GameConsole.cpp).
const char* const kListTag = "hfe.game";

enum class VarType { Bool, Int, Float, String, WideString };

// One registered variable. std::map nodes never move, so the HUD keeps pointers into them.
struct Variable {
    VarType        type = VarType::Bool;
    bool           b = false;
    int            i = 0;
    float          f = 0.0f;
    const char*    s = nullptr;
    const wchar_t* w = nullptr;
};

std::map<std::string, Variable>& variables()
{
    static std::map<std::string, Variable> storage;
    return storage;
}

HudInformationLayer* layer()
{
    return static_cast<HudInformationLayer*>(g_hudInformationLayer);
}

bool traceOn()
{
    static int armed = -1;
    if (armed < 0)
        armed = std::getenv("OPENPR_TRACE") ? 1 : 0;
    return armed == 1;
}

void trace(const char* format, ...)
{
    if (!traceOn())
        return;
    std::va_list args;
    va_start(args, format);
    std::fputs("[OPENPR] ", stderr);
    std::vfprintf(stderr, format, args);
    std::fputc('\n', stderr);
    std::fflush(stderr);
    va_end(args);
}

// HudInformationLayer::updateString/updateWideString free the old value unless it is the
// layer's own empty string, so a starting value must be a heap copy, never a literal.
const char* heapString(const char* value)
{
    const std::size_t size = std::strlen(value) + 1;
    char* copy = static_cast<char*>(::operator new(size));
    std::memcpy(copy, value, size);
    return copy;
}

const wchar_t* heapWideString(const wchar_t* value)
{
    const std::size_t size = (std::wcslen(value) + 1) * sizeof(wchar_t);
    wchar_t* copy = static_cast<wchar_t*>(::operator new(size));
    std::memcpy(copy, value, size);
    return copy;
}

// rhooks widens each byte on its own, so non-ASCII UTF-8 shows byte by byte.
std::wstring widen(const std::string& text)
{
    std::wstring wide;
    wide.reserve(text.size());
    for (unsigned char c : text) {
        if (c == 0)
            break;
        wide.push_back(static_cast<wchar_t>(c));
    }
    return wide;
}

bool registeredAnyType(HudInformationLayer* hud, const std::string& name)
{
    return hud->getBoolByName(name) || hud->getIntByName(name) || hud->getFloatByName(name)
        || hud->getStringByName(name) || hud->getWideStringByName(name);
}

// Registers name with the HUD unless any variable of that name exists (re-registering is a
// diagnostic error in the layer). Returns false only when there is no HUD layer yet.
bool addVariable(const std::string& name, VarType type, bool b = false, int i = 0, float f = 0.0f)
{
    HudInformationLayer* const hud = layer();
    if (!hud)
        return false;
    if (name.empty() || registeredAnyType(hud, name))
        return true;
    Variable& v = variables()[name];
    v.type = type;
    v.b = b;
    v.i = i;
    v.f = f;
    switch (type) {
    case VarType::Bool:       hud->registerBool(name, &v.b); break;
    case VarType::Int:        hud->registerInt(name, &v.i); break;
    case VarType::Float:      hud->registerFloat(name, &v.f); break;
    case VarType::String:     v.s = heapString("");    hud->registerString(name, &v.s); break;
    case VarType::WideString: v.w = heapWideString(L""); hud->registerWideString(name, &v.w); break;
    }
    return true;
}

bool setBool(const std::string& name, bool value)
{
    bool* const target = layer() ? layer()->getBoolByName(name) : nullptr;
    if (target)
        *target = value;
    return target != nullptr;
}

bool setInt(const std::string& name, int value)
{
    int* const target = layer() ? layer()->getIntByName(name) : nullptr;
    if (target)
        *target = value;
    return target != nullptr;
}

bool setFloat(const std::string& name, float value)
{
    float* const target = layer() ? layer()->getFloatByName(name) : nullptr;
    if (target)
        *target = value;
    return target != nullptr;
}

bool setWide(const std::string& name, const std::string& value)
{
    const wchar_t** const target = layer() ? layer()->getWideStringByName(name) : nullptr;
    if (!target)
        return false;
    const std::wstring wide = widen(value);
    layer()->updateWideString(target, wide.c_str());
    return true;
}

// ---- timed Showvar flags --------------------------------------------------
// [CHOSEN] rhooks times them with the wall clock. A demo can run fast, slow, paused or be
// rewound, so OpenPR counts game ticks (30 per second) instead; a rewind past the start
// clears the flag.
struct TimedFlag { unsigned int start; unsigned int end; };

std::map<std::string, TimedFlag>& timedFlags()
{
    static std::map<std::string, TimedFlag> flags;
    return flags;
}

unsigned int nowTick()
{
    return static_cast<unsigned int>(WorldPref::getTickCount());
}

void showFor(const std::string& name, float seconds)
{
    if (!setBool(name, true))
        return;
    const unsigned int start = nowTick();
    const float ticks = seconds > 0.0f ? seconds * 30.0f : 0.0f;
    timedFlags()[name] = TimedFlag{start, start + static_cast<unsigned int>(ticks + 0.5f)};
}

// ---- admin warning history ---------------------------------
const int kAdminWarningSlots = 8;
int g_adminWarnings = 0;

std::string indexed(const char* stem, int index)
{
    return std::string(stem) + std::to_string(index);
}

void removeAdminWarning(int index)
{
    if (index < 0 || index >= g_adminWarnings)
        return;
    HudInformationLayer* const hud = layer();
    for (int slot = index; slot + 1 < g_adminWarnings; ++slot) {
        const wchar_t** const next = hud ? hud->getWideStringByName(indexed("PythonAdminWarningText", slot + 1)) : nullptr;
        const wchar_t** const here = hud ? hud->getWideStringByName(indexed("PythonAdminWarningText", slot)) : nullptr;
        if (next && here && *next) {
            const std::wstring copy(*next);
            hud->updateWideString(here, copy.c_str());
        }
    }
    setWide(indexed("PythonAdminWarningText", g_adminWarnings - 1), std::string());
    setBool(indexed("PythonAdminWarning", g_adminWarnings - 1), false);
    --g_adminWarnings;
}

void addAdminWarning(const std::string& text, bool display)
{
    if (g_adminWarnings == kAdminWarningSlots)
        removeAdminWarning(0);
    setWide(indexed("PythonAdminWarningText", g_adminWarnings), text);
    setBool(indexed("PythonAdminWarning", g_adminWarnings), true);
    if (display) {
        setWide("PythonAdminWarning", text);
        showFor("PythonAdminWarningShowvar", 1.0f);    // rhooks' constant 1.0
    }
    ++g_adminWarnings;
}

// ---- PR message dispatch --------------------------------------------------
enum MessageId : unsigned char {
    kSetWideString         = 16,   // sendHudVarWriteEventWstring
    kSetInt                = 18,   // sendHudVarWriteEventInt
    kSetFloat              = 19,   // sendHudVarWriteEventFloat
    kSetBool               = 20,   // sendHudVarWriteEventBool ("1" or "0")
    kSetWideWithShowvar    = 32,   // sendHudVarWriteEventWstringWithShowvar
    kSetWideTimedShowvar   = 48,   // HudVarWriteEventWstringWithTimedShowvar (text, seconds)
    kAdminWarningDisplay   = 64,   // sendRhooksAdminWarnEvent, display and history
    kAdminWarningHistory   = 65,   // sendRhooksAdminWarnEvent, history only
};

void dispatch(unsigned char id, const std::vector<std::string>& fields)
{
    if (fields.empty())
        return;
    if (fields.size() == 1) {
        if (id == kAdminWarningDisplay)
            addAdminWarning(fields[0], true);
        else if (id == kAdminWarningHistory)
            addAdminWarning(fields[0], false);
        return;
    }
    // rhooks only lets the server write variables whose name starts with "Python".
    if (fields[0].compare(0, 6, "Python") != 0)
        return;
    const std::string& name = fields[0];
    const std::string& value = fields[1];
    if (fields.size() == 2) {
        switch (id) {
        case kSetWideString:      setWide(name, value); break;
        case kSetInt:             setInt(name, static_cast<int>(std::strtol(value.c_str(), nullptr, 10))); break;
        case kSetFloat:           setFloat(name, std::strtof(value.c_str(), nullptr)); break;
        case kSetBool:            setBool(name, !value.empty() && value[0] == '1'); break;
        case kSetWideWithShowvar: setWide(name, value); setBool(name + "Showvar", !value.empty()); break;
        default: break;
        }
        return;
    }
    if (fields.size() == 3 && id == kSetWideTimedShowvar) {
        setWide(name, value);
        if (value.empty())
            setBool(name + "Showvar", false);
        else
            showFor(name + "Showvar", std::strtof(fields[2].c_str(), nullptr));
    }
}

// ---- console commands ---------------------------------------------------------------------
bool consoleActive()
{
    return isActive() && layer() != nullptr;
}

void addBoolHudItem(const std::string& name)  { addVariable(name, VarType::Bool); }
void addCharHudItem(const std::string& name)  { addVariable(name, VarType::String); }
void addWcharHudItem(const std::string& name) { addVariable(name, VarType::WideString); }
void addIntHudItem(const std::string& name)   { addVariable(name, VarType::Int); }
void addFloatHudItem(const std::string& name) { addVariable(name, VarType::Float); }
void setIntHudItem(const std::string& name, int value) { setInt(name, value); }
void setWstringHudItem(const std::string& name, const std::string& value) { setWide(name, value); }
// The original reads a wchar_t* out of the caller's process memory; there is no such pointer here.
void setWstringFromWcharPtr(const std::string& name, const std::string&) { trace("setWstringFromWcharPtr %s ignored", name.c_str()); }
void removeAdminNotification(int index) { removeAdminWarning(index); }

} // namespace

bool isActive()
{
    static int forced = -2;
    if (forced == -2) {
        const char* const env = std::getenv("OPENPR");
        forced = env ? (std::atoi(env) != 0 ? 1 : 0) : -1;
    }
    if (forced >= 0)
        return forced == 1;
    if (!settings)
        return false;
    // The mod directory is fixed for the whole run once set, so the answer is kept then.
    static int known = -1;
    if (known >= 0)
        return known == 1;
    std::string mod = settings->stringGet(std::string("GSModDirectory"), std::string());
    if (mod.empty())
        return false;
    for (char& c : mod)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    while (!mod.empty() && (mod.back() == '/' || mod.back() == '\\'))
        mod.pop_back();
    const std::size_t slash = mod.find_last_of("/\\");
    const std::string last = slash == std::string::npos ? mod : mod.substr(slash + 1);
    known = last == "pr" || last == "pr_edit" ? 1 : 0;
    return known == 1;
}

bool demoWithoutObjectCache()
{
    return game && game->isPlayingDemo() && isActive();
}

void registerHudVariables()
{
    static bool done = false;
    if (done || !isActive() || !layer())
        return;
    done = true;

    static const char* const bools[] = {
        "CrouchToggleSetting", "CrouchToggleStatus", "ReloadBlocked", "StandBlocked",
        "HardwareMouseEnabled", "HasLaserRangefinder", "HasManualRangefinder",
        "FcsRangefinderActive", "FcsRangefinderReady", "HasRangeFinderRollCompensation",
        "HasRangeFinderHeightCompensation", "HasRangeFinderParallaxCompensation",
        "HasRangeFinderVelocityCompensation", "FcsMarkerShow", "FcsGunReady", "AbilityBarFull",
        "TisActive", "Never", "CloseToSupply", "SpawnReady", "PrBlackScreen", "PrBlackScreenFast",
        "isAssetSL", "isAssetLocked", "BleedShow", "BleedTunnelBlink", "BleedGreyoutShow",
        "BleedPainShow", "tutorial_enabled", "tutorial_subtitles_enabled",
        "tutorial_objectives_enabled", "tutorial_image_enabled", "tutorial_menu_secondary_enabled",
        "fcs_coax_enabled", "PrimaryDelayToUseShow", "SecondaryDelayToUseShow",
    };
    static const char* const ints[] = {
        "WeaponZoom", "serverToClientIcon", "clientToServerIcon", "ManualRangefinderType",
        "fcs_type", "FcsSightXPos", "FcsSightYPos", "fcs_sight_x_pos_max", "fcs_sight_y_pos_max",
        "fcs_yawBundle", "fcs_pitchBundle", "fcs_impact_area", "fcs_hud_transform", "MissileMode",
        "MumbleTotp", "SpawnBlock", "tutorial_image_size", "tutorial_image_x", "tutorial_image_y",
    };
    static const char* const floats[] = {
        "fcs_yawTarget", "fcs_pitchTarget", "fcs_impact_x", "fcs_impact_y", "fcs_impact_z",
        "fcs_hud_roll", "BleedTunnelAlpha", "BleedTunnelAlphaMin", "BleedTunnelAlphaMax",
        "BleedTunnelBlinkSeconds", "BleedTunnelNoBlinkSeconds", "BleedPainSecondsHpMin",
        "BleedPainSecondsHpMax", "BleedPainSecondsMin", "BleedPainSecondsMax", "BleedPainAlpha",
        "BleedPainAlphaHpMin", "BleedPainAlphaHpMax", "BleedPainAlphaMin", "BleedPainAlphaMax",
        "BleedGreyoutAlpha", "BleedGreyoutAlphaMin", "BleedGreyoutAlphaMax", "PrimaryWeaponR",
        "PrimaryWeaponG", "PrimaryWeaponB", "PrimaryWeaponA", "SecondaryWeaponR",
        "SecondaryWeaponG", "SecondaryWeaponB", "SecondaryWeaponA", "PrimaryDelayToUseTime",
        "SecondaryDelayToUseTime",
    };
    static const char* const wides[] = {
        "clientToServerLoss", "serverToClientLoss", "FcsDistanceString", "SupplyAmountString",
        "tutorial_subtitles", "tutorial_objectives_title", "tutorial_objectives",
    };
    static const char* const strings[] = { "tutorial_image" };

    for (const char* name : bools)   addVariable(name, VarType::Bool);
    for (const char* name : ints)    addVariable(name, VarType::Int);
    for (const char* name : floats)  addVariable(name, VarType::Float);
    for (const char* name : wides)   addVariable(name, VarType::WideString);
    for (const char* name : strings) addVariable(name, VarType::String);
    addVariable("Always", VarType::Bool, true);          // rhooks stores 1

    // Ten main and ten secondary tutorial menu buttons.
    for (int n = 0; n <= 9; ++n) {
        addVariable(indexed("tutorial_menu_button_main_", n), VarType::WideString);
        addVariable(indexed("tutorial_menu_button_secondary_", n), VarType::WideString);
    }
    // Team{1,2}Kit{0..6} + HasAlt / StdSelected (bool), StdPath / AltPath (string),
    // and {Std,Alt}AbilityIcon{0..5} + Show (bool) / Path (string), e.g.
    // Team1Kit0StdAbilityIcon0Path (PR's Customization/kits/team1_0.con).
    for (int team = 1; team <= 2; ++team) {
        for (int kit = 0; kit <= 6; ++kit) {
            const std::string stem = "Team" + std::to_string(team) + "Kit" + std::to_string(kit);
            addVariable(stem + "HasAlt", VarType::Bool);
            addVariable(stem + "StdSelected", VarType::Bool);
            addVariable(stem + "StdPath", VarType::String);
            addVariable(stem + "AltPath", VarType::String);
            for (const char* variant : {"Std", "Alt"}) {
                for (int icon = 0; icon <= 5; ++icon) {
                    const std::string ability = stem + variant + "AbilityIcon" + std::to_string(icon);
                    addVariable(ability + "Show", VarType::Bool);
                    addVariable(ability + "Path", VarType::String);
                }
            }
        }
    }
    trace("registered %u HUD variables", static_cast<unsigned int>(variables().size()));
}

namespace {
// rhooks keeps, for each of the local player's zoom components, the zoom step changeZoom
// last set (a reset sets 0), and WeaponZoom is the highest of them. PR's gunner HUDs pick their
// sight overlay with it (EQUAL WeaponZoom n). [CHOSEN] OpenPR reads the same steps each frame
// from the active weapons of the player the HUD shows - the local player, or in a demo the
// player seen in first person. The zoom step is networked, so a demo carries it.
int viewedWeaponZoom()
{
    world::IPlayer* const player = world::playerManager ? hud::hudViewPlayer() : 0;
    if (!player || !player->getIsAlive())
        return 0;
    world::IPlayerControlObject* control = 0;
    for (world::IObject* object = player->getVehicle(); object && !control; object = object->getParent())
        control = static_cast<world::IPlayerControlObject*>(
            object->queryInterface(world::IID_IPlayerControlObject));
    if (!control)
        return 0;
    int zoom = 0;
    for (int slot = 0; slot < 2; ++slot) {
        world::IObject* const weapon = control->getActiveWeapon(slot);
        world::IWeaponObject* const firearm = weapon
            ? static_cast<world::IWeaponObject*>(weapon->queryInterface(world::IID_IWeaponObject)) : 0;
        if (firearm && firearm->getZoom() > zoom)
            zoom = firearm->getZoom();
    }
    return zoom;
}
} // namespace

void update()
{
    if (!isActive() || !layer())
        return;
    setInt("WeaponZoom", viewedWeaponZoom());
    if (timedFlags().empty())
        return;
    const unsigned int now = nowTick();
    for (auto it = timedFlags().begin(); it != timedFlags().end();) {
        if (now >= it->second.end || now < it->second.start) {
            setBool(it->first, false);
            it = timedFlags().erase(it);
        } else {
            ++it;
        }
    }
}

void alignHudSides(meme::System& hud, float hudWidth)
{
    if (!isActive())
        return;
    const float shift = 0.5f * (hudWidth - 800.0f);
    static const char* const names[] = { "IngameHudLeft", "IngameHudLeftTop", "IngameHudRight",
                                         "IngameHudRightTop" };
    for (int i = 0; i < 4; ++i) {
        meme::Object* const object = hud.findNamedObject(names[i]);
        if (!object)
            continue;
        meme::TypeDescriptor* type = object->getType();
        while (type && type != meme::Bf2TransformNode::getClassType())
            type = type->getBaseType();
        if (!type)
            continue;
        meme::Bf2TransformNode* const node = static_cast<meme::Bf2TransformNode*>(object);
        node->setPositionForHud(i < 2 ? -shift : shift, node->getPosition().y);
    }
}

bool handleDataBlock(unsigned int type, const unsigned char* bytes, unsigned int size)
{
    // Type 14, 3..256 bytes, first byte 0x01. Bigger ones are dropped.
    if (type != 14 || !bytes || size < 3 || bytes[0] != 1 || !isActive())
        return false;
    if (size > 256)
        return true;
    const unsigned char id = bytes[1];
    std::vector<std::string> fields;
    std::string field;
    for (unsigned int at = 2; at < size; ++at) {
        if (bytes[at] == 1) {
            fields.push_back(field);
            field.clear();
        } else {
            field.push_back(static_cast<char>(bytes[at]));
        }
    }
    fields.push_back(field);
    // A text message may carry its terminating zero; drop it from the last field.
    while (!fields.back().empty() && fields.back().back() == '\0')
        fields.back().pop_back();
    if (traceOn()) {
        std::string shown;
        for (const std::string& f : fields)
            shown += (shown.empty() ? "" : " | ") + f;
        trace("message %u (%u fields, tick %u): %s", static_cast<unsigned int>(id),
              static_cast<unsigned int>(fields.size()), nowTick(), shown.c_str());
    }
    dispatch(id, fields);
    return true;
}

// ---- console bindings ---------------------------------------------------------------------
BF2_CONSOLE_OBJECT("hudItems", 2, 0)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(addBoolHudItem, addBoolHudItem, consoleActive(), std::string, kListTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(addCharHudItem, addCharHudItem, consoleActive(), std::string, kListTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(addWcharHudItem, addWcharHudItem, consoleActive(), std::string, kListTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(addIntHudItem, addIntHudItem, consoleActive(), std::string, kListTag)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(addFloatHudItem, addFloatHudItem, consoleActive(), std::string, kListTag)
BF2_CONSOLE_METHOD_2_STATIC_ACTIVE(setInt, setIntHudItem, consoleActive(), std::string, int, kListTag)
BF2_CONSOLE_METHOD_2_STATIC_ACTIVE(setWstring, setWstringHudItem, consoleActive(), std::string, std::string, kListTag)
BF2_CONSOLE_METHOD_2_STATIC_ACTIVE(setWstringFromWcharPtr, setWstringFromWcharPtr, consoleActive(), std::string, std::string, kListTag)

BF2_CONSOLE_OBJECT("adminNotifications", 2, 0)
BF2_CONSOLE_METHOD_1_STATIC_ACTIVE(remove, removeAdminNotification, consoleActive(), int, kListTag)

// ---- rhooks' template extensions -----------------------------------------------------------
// rhooks.dll grows three template classes and stores these values in the new bytes; its console
// handlers only store and print them. OpenPR keeps them beside the templates instead of growing the
// engine's classes. Only strategicObject.iconsize has an effect here (the map's strategic-object
// icon size). rhooks reads the others only for the local player's
// own input (coax toggle, prone-only reload, camera stabilisation) or the local listener (audio
// obstruction when man down or dead), none of which a demo has; they are kept so PR's scripts
// load as written.
namespace {
struct FireArmExtension { unsigned char isCoax, hasIronFcs, proneOnlyReload; };
std::map<const void*, FireArmExtension>& fireArmExtensions()
{
    static std::map<const void*, FireArmExtension> table;
    return table;
}
std::map<const void*, unsigned char>& cameraFocus()
{
    static std::map<const void*, unsigned char> table;
    return table;
}
std::map<const void*, float>& strategicIconSizes()
{
    static std::map<const void*, float> table;
    return table;
}
float s_mandownListenerObstruction = 0.0f;
float s_deadListenerObstruction = 0.0f;

// rhooks tests the exact class (the template's vtable), not the is-a chain.
const void* activeTemplateOfClass(unsigned int classId)
{
    world::IObjectTemplate* const t = world::getActiveTemplate(classId);
    return t && t->getClassID() == classId ? t : 0;
}
const void* activeFireArm() { return activeTemplateOfClass(world::CID_GenericFireArmTemplate); }
const void* activeCamera()  { return activeTemplateOfClass(world::CID_CameraTemplate); }
// Keyed by the StrategicObjectCompTemplate itself - the pointer StrategicObjectComp keeps.
const void* activeStrategicComponent()
{
    return static_cast<const world::StrategicObjectCompTemplate*>(
        world::getActiveTemplateComponent(world::IID_IStrategicObjectCompTemplate));
}

bool getIsCoax() { return fireArmExtensions()[activeFireArm()].isCoax != 0; }
void setIsCoax(bool v) { fireArmExtensions()[activeFireArm()].isCoax = v ? 1 : 0; }
bool getHasIronFcs() { return fireArmExtensions()[activeFireArm()].hasIronFcs != 0; }
void setHasIronFcs(bool v) { fireArmExtensions()[activeFireArm()].hasIronFcs = v ? 1 : 0; }
bool getProneOnlyReload() { return fireArmExtensions()[activeFireArm()].proneOnlyReload != 0; }
void setProneOnlyReload(bool v) { fireArmExtensions()[activeFireArm()].proneOnlyReload = v ? 1 : 0; }
bool getHasFocus() { return cameraFocus()[activeCamera()] != 0; }
void setHasFocus(bool v) { cameraFocus()[activeCamera()] = v ? 1 : 0; }
float getStrategicIconSize() { return strategicIconSize(activeStrategicComponent()); }
void setStrategicIconSize(float v) { strategicIconSizes()[activeStrategicComponent()] = v; }
float getMandownListenerObstruction() { return s_mandownListenerObstruction; }
void setMandownListenerObstruction(float v) { s_mandownListenerObstruction = v; }
float getDeadListenerObstruction() { return s_deadListenerObstruction; }
void setDeadListenerObstruction(float v) { s_deadListenerObstruction = v; }
} // namespace

// The icon size starts at 19, the size the map uses without PR.
float strategicIconSize(const void* strategicComponentTemplate)
{
    std::map<const void*, float>::const_iterator it =
        strategicIconSizes().find(strategicComponentTemplate);
    return it != strategicIconSizes().end() ? it->second : 19.0f;
}

BF2_CONSOLE_OBJECT("ObjectTemplate", 2, 0)
BF2_CONSOLE_PROPERTY_FN(isCoax, bool, consoleActive() && activeFireArm() != 0,
                        getIsCoax(), setIsCoax, kListTag)
BF2_CONSOLE_PROPERTY_FN(hasIronFcs, bool, consoleActive() && activeFireArm() != 0,
                        getHasIronFcs(), setHasIronFcs, kListTag)
BF2_CONSOLE_PROPERTY_FN(proneOnlyReload, bool, consoleActive() && activeFireArm() != 0,
                        getProneOnlyReload(), setProneOnlyReload, kListTag)
BF2_CONSOLE_PROPERTY_FN(hasFocus, bool, consoleActive() && activeCamera() != 0,
                        getHasFocus(), setHasFocus, kListTag)
BF2_CONSOLE_PROPERTY_FN_NAMED("StrategicObject.iconsize", float,
                              consoleActive() && activeStrategicComponent() != 0,
                              getStrategicIconSize(), setStrategicIconSize, kListTag)

BF2_CONSOLE_OBJECT("pr", 2, 0)
BF2_CONSOLE_PROPERTY_FN(mandownListenerObstruction, float, consoleActive(),
                        getMandownListenerObstruction(), setMandownListenerObstruction, kListTag)
BF2_CONSOLE_PROPERTY_FN(deadListenerObstruction, float, consoleActive(),
                        getDeadListenerObstruction(), setDeadListenerObstruction, kListTag)

} } }

#endif
