// [CHOSEN, not recovered] OpenBF2's demo viewer: its own keys (see the header).
//
// The file OPENBF2_KEYS names is UTF-8, one action a line; a line it does not know is skipped, and an
// action or a speed step it leaves out keeps the default (the app writes only what the player changed):
//   pause=Key25|Shift+Mouse4        the action's binds, up to two, | between them
//   pause.name=P|Shift+Mouse 4      what to call them, the same way (else the viewer names them)
//   back10=                         none
//   speedStep=0.25                  how much the faster and slower keys change the speed, in x
//   bar=Key16|Mouse4                one of the game's own keys (gameKeys), with no Shift, Ctrl, Alt or wheel
//   mouseSensitivity=0.3            the mouse's, as PR's ControlMap.mouseSensitivity
// A bind: Shift+, Ctrl+ and Alt+ before one of Key<n> (n: the key's DirectInput number), Mouse<n> (1 the
// left button, 2 the right, 3 the middle), WheelUp, WheelDown.
#include "DemoViewerKeys.h"
#include "../../Core/BuildConfig.h"

#if !DEDICATED
#include "../../Core/IBase.h"
#include "../../IO/Console/Console.h"
#include "../../IO/Input/ControlMap.h"
#include "../../IO/Input/Input.h"
#include "../../Menu/BF2HudManager.h"
#include "../../Menu/DemoViewerTexts.h"
#include "../Main/BF2ClientSeams.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#endif

namespace dice {
namespace hfe {

#if !DEDICATED
namespace io { extern IBase* inputDeviceManager; extern IBase* controlMapManager; }   // Core/Globals.cpp

namespace {

enum BindKind { Bind_None, Bind_Key, Bind_Button, Bind_WheelUp, Bind_WheelDown };
enum { Mod_Shift = 1, Mod_Ctrl = 2, Mod_Alt = 4 };

struct Bind
{
    int kind;
    int code;           // the key's DirectInput number, or the button's from 0
    int mods;
};

const int bindsPerKey = 2;

const char* const demoKeyIds[demoKeyCount] = {
    "nextCamera", "freeCamera", "thirdPerson", "firstPerson",
    "nextPlayer", "previousPlayer", "playerInView",
    "cameraLock", "lockPart", "recenter",
    "forward", "back", "left", "right", "up", "down",
    "slow", "fast", "closer", "farther",
    "fovNarrower", "fovWider", "fovOriginal", "smoothing", "flight",
    "pause", "back10", "forward10", "restart", "faster", "slower",
    "walls", "names", "health", "sightLine", "roll", "cinema",
    "lessFog", "moreFog", "tagsNearer", "tagsFarther",
};

// PR's keys for the actions it has (mods/pr/settings/Controls.con) and the viewer's own for the rest; fast
// is also a second press of forward (demoKeyTappedTwice), as PR's sprint is.
const Bind none = { Bind_None, 0, 0 };
Bind keyBind(int code, int mods = 0) { const Bind b = { Bind_Key, code, mods }; return b; }

void setDefaults(Bind binds[demoKeyCount][bindsPerKey])
{
    for (int i = 0; i < demoKeyCount; ++i)
        binds[i][0] = binds[i][1] = none;
    const Bind rightButton = { Bind_Button, 1, 0 };
    const Bind wheelUp = { Bind_WheelUp, 0, 0 };
    const Bind wheelDown = { Bind_WheelDown, 0, 0 };
    binds[DemoKey_NextCamera][0]     = rightButton;
    binds[DemoKey_FreeCamera][0]     = keyBind(io::IDKey_1);
    binds[DemoKey_ThirdPerson][0]    = keyBind(io::IDKey_2);
    binds[DemoKey_FirstPerson][0]    = keyBind(io::IDKey_3);
    binds[DemoKey_NextPlayer][0]     = keyBind(io::IDKey_Space);
    binds[DemoKey_PreviousPlayer][0] = keyBind(io::IDKey_Space, Mod_Shift);
    binds[DemoKey_CameraLock][0]     = keyBind(io::IDKey_E);
    binds[DemoKey_LockPart][0]       = keyBind(io::IDKey_E, Mod_Shift);
    binds[DemoKey_Recenter][0]       = keyBind(io::IDKey_C);
    binds[DemoKey_Forward][0]        = keyBind(io::IDKey_W);
    binds[DemoKey_Back][0]           = keyBind(io::IDKey_S);
    binds[DemoKey_Left][0]           = keyBind(io::IDKey_A);
    binds[DemoKey_Right][0]          = keyBind(io::IDKey_D);
    binds[DemoKey_Up][0]             = keyBind(io::IDKey_Z);
    binds[DemoKey_Down][0]           = keyBind(io::IDKey_LeftCtrl);
    binds[DemoKey_Slow][0]           = keyBind(io::IDKey_LeftShift);
    binds[DemoKey_Closer][0]         = keyBind(io::IDKey_ArrowUp);
    binds[DemoKey_Closer][1]         = wheelUp;
    binds[DemoKey_Farther][0]        = keyBind(io::IDKey_ArrowDown);
    binds[DemoKey_Farther][1]        = wheelDown;
    binds[DemoKey_FovNarrower][0]    = keyBind(io::IDKey_Comma);
    binds[DemoKey_FovWider][0]       = keyBind(io::IDKey_Period);
    binds[DemoKey_FovOriginal][0]    = keyBind(io::IDKey_Slash);    // the key after the period
    binds[DemoKey_Pause][0]          = keyBind(io::IDKey_P);
    binds[DemoKey_Back10][0]         = keyBind(io::IDKey_ArrowLeft);
    binds[DemoKey_Forward10][0]      = keyBind(io::IDKey_ArrowRight);
    binds[DemoKey_Restart][0]        = keyBind(io::IDKey_Home);
    binds[DemoKey_Faster][0]         = keyBind(io::IDKey_Equals);
    binds[DemoKey_Slower][0]         = keyBind(io::IDKey_Minus);
    binds[DemoKey_Walls][0]          = keyBind(io::IDKey_X);
    binds[DemoKey_Names][0]          = keyBind(io::IDKey_V);
    binds[DemoKey_Health][0]         = keyBind(io::IDKey_H);
    binds[DemoKey_LessFog][0]        = keyBind(io::IDKey_F);
    binds[DemoKey_MoreFog][0]        = keyBind(io::IDKey_F, Mod_Shift);
}

Bind s_binds[demoKeyCount][bindsPerKey];
std::wstring s_names[demoKeyCount][bindsPerKey];      // the file's, else empty
bool s_loaded = false;
bool s_barOpen = false;
int s_speedStep = 25;                                 // percent
// The game's own keys the viewer lets the player change: triggers of PR's defaultGameControlMap. The
// threshold is PR's, for a trigger its Controls.con would not have: 0 while held, 10000 once a press.
struct GameKey
{
    const char* id;
    int trigger;
    float threshold;
};
const GameKey gameKeys[] = {
    { "bar", io::GIRadioComm, 0.0f },
    { "scoreboard", io::GIShowScoreboard, 0.0f },
    { "bigMap", io::GIMapSize, 10000.0f },
    { "mapZoom", io::GIMapZoom, 10000.0f },
};
const int gameKeyCount = sizeof(gameKeys) / sizeof(gameKeys[0]);
Bind s_gameBinds[gameKeyCount][bindsPerKey];
bool s_gameSet[gameKeyCount];                         // the file has its line
float s_mouseSensitivity = -1.0f;                     // the file's, else below 0
bool s_wasDown[demoKeyCount];
bool s_tapWasDown[demoKeyCount];
bool s_tappedTwice[demoKeyCount];
bool s_tappedOnce[demoKeyCount];
double s_lastTap[demoKeyCount];
const double doubleTapSeconds = 0.2;                  // ControlMap's own

int demoKeyFromId(const std::string& id)
{
    for (int i = 0; i < demoKeyCount; ++i)
        if (id == demoKeyIds[i])
            return i;
    return -1;
}

bool startsWith(const std::string& text, const char* start)
{
    return text.compare(0, std::strlen(start), start) == 0;
}

// One bind of the file's; false for one it cannot read.
bool parseBind(std::string text, Bind& bind)
{
    bind = none;
    for (bool more = true; more;)
    {
        more = false;
        const char* const names[3] = { "Shift+", "Ctrl+", "Alt+" };
        for (int i = 0; i < 3; ++i)
            if (startsWith(text, names[i]))
            {
                bind.mods |= 1 << i;
                text.erase(0, std::strlen(names[i]));
                more = true;
            }
    }
    if (text == "WheelUp")
        bind.kind = Bind_WheelUp;
    else if (text == "WheelDown")
        bind.kind = Bind_WheelDown;
    else if (startsWith(text, "Key") && text.size() > 3)
    {
        bind.kind = Bind_Key;
        bind.code = std::atoi(text.c_str() + 3);
        if (bind.code <= 0 || bind.code > 254)
            return false;
    }
    else if (startsWith(text, "Mouse") && text.size() > 5)
    {
        bind.kind = Bind_Button;
        bind.code = std::atoi(text.c_str() + 5) - 1;
        if (bind.code < 0 || bind.code > 7)
            return false;
    }
    else
        return false;
    return true;
}

std::vector<std::string> splitBars(const std::string& text)
{
    std::vector<std::string> parts;
    std::string::size_type from = 0;
    for (;;)
    {
        const std::string::size_type bar = text.find('|', from);
        parts.push_back(text.substr(from, bar == std::string::npos ? std::string::npos : bar - from));
        if (bar == std::string::npos)
            return parts;
        from = bar + 1;
    }
}

std::wstring fromUtf8(const std::string& text)
{
    if (text.empty())
        return std::wstring();
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), 0, 0);
    if (length <= 0)
        return std::wstring();
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &wide[0], length);
    return wide;
}

void load()
{
    s_loaded = true;
    setDefaults(s_binds);
    const char* const path = std::getenv("OPENBF2_KEYS");
    std::FILE* const file = path && *path ? std::fopen(path, "rb") : 0;
    if (!file)
        return;
    char buffer[1024];
    while (std::fgets(buffer, sizeof(buffer), file))
    {
        std::string line(buffer);
        if (startsWith(line, "\xEF\xBB\xBF"))
            line.erase(0, 3);
        while (!line.empty() && (line[line.size() - 1] == '\n' || line[line.size() - 1] == '\r'))
            line.erase(line.size() - 1);
        const std::string::size_type equals = line.find('=');
        if (line.empty() || line[0] == '#' || equals == std::string::npos)
            continue;
        std::string id = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        if (id == "speedStep")
        {
            // In x, with a point or a comma; from 0.05 to 5.
            std::string number = value;
            for (std::string::size_type i = 0; i < number.size(); ++i)
                if (number[i] == ',')
                    number[i] = '.';
            const int percent = static_cast<int>(std::atof(number.c_str()) * 100.0 + 0.5);
            if (percent >= 5 && percent <= 500)
                s_speedStep = percent;
            continue;
        }
        if (id == "mouseSensitivity")
        {
            std::string number = value;
            for (std::string::size_type i = 0; i < number.size(); ++i)
                if (number[i] == ',')
                    number[i] = '.';
            const double sensitivity = std::atof(number.c_str());
            if (sensitivity >= 0.01 && sensitivity <= 10.0)
                s_mouseSensitivity = static_cast<float>(sensitivity);
            continue;
        }
        int game = -1;
        for (int i = 0; i < gameKeyCount; ++i)
            if (id == gameKeys[i].id)
                game = i;
        if (game >= 0)
        {
            // A key or a button alone: the control map has no modifiers and reads the wheel otherwise.
            const std::vector<std::string> parts = splitBars(value);
            s_gameSet[game] = true;
            for (int i = 0; i < bindsPerKey; ++i)
            {
                const std::string part = i < static_cast<int>(parts.size()) ? parts[i] : std::string();
                Bind& bind = s_gameBinds[game][i];
                if (part.empty() || !parseBind(part, bind) || bind.mods
                    || (bind.kind != Bind_Key && bind.kind != Bind_Button))
                    bind = none;
            }
            continue;
        }
        const bool names = id.size() > 5 && id.compare(id.size() - 5, 5, ".name") == 0;
        if (names)
            id.erase(id.size() - 5);
        const int action = demoKeyFromId(id);
        if (action < 0)
            continue;
        const std::vector<std::string> parts = splitBars(value);
        for (int i = 0; i < bindsPerKey; ++i)
        {
            const std::string part = i < static_cast<int>(parts.size()) ? parts[i] : std::string();
            if (names)
                s_names[action][i] = fromUtf8(part);
            else if (part.empty() || !parseBind(part, s_binds[action][i]))
                s_binds[action][i] = none;
        }
    }
    std::fclose(file);
}

// The devices as the frame's input left them, when the viewer's keys may be read at all.
struct Devices
{
    const io::IKeyboardDevice* keyboard;
    const io::IAdvancedInputDevice* mouse;     // null while the bar is open
    int mods;
    float wheel;
};

bool readDevices(Devices& devices)
{
    if (!s_loaded)
        load();
    if (!io::inputDeviceManager || !io::mainConsole || io::mainConsole->getConsoleActive())
        return false;
    if (hudManager && hudManager->isChatActive())
        return false;
    const io::IInputDeviceManager* const manager = static_cast<io::IInputDeviceManager*>(io::inputDeviceManager);
    devices.keyboard = static_cast<io::IKeyboardDevice*>(manager->getInputDevice(io::IDFKeyboard));
    if (!devices.keyboard || !devices.keyboard->isActive())
        return false;
    devices.mouse = static_cast<io::IAdvancedInputDevice*>(manager->getInputDevice(io::IDFMouse));
    if (devices.mouse && (!devices.mouse->isActive() || s_barOpen))
        devices.mouse = 0;
    const io::IKeyboardDevice& k = *devices.keyboard;
    devices.mods = (k.keyDown(io::IDKey_LeftShift) || k.keyDown(io::IDKey_RightShift) ? Mod_Shift : 0)
                 | (k.keyDown(io::IDKey_LeftCtrl) || k.keyDown(io::IDKey_RightCtrl) ? Mod_Ctrl : 0)
                 | (k.keyDown(io::IDKey_LeftAlt) || k.keyDown(io::IDKey_RightAlt) ? Mod_Alt : 0);
    devices.wheel = devices.mouse ? devices.mouse->readAxis(io::IDAxis_2, true) : 0.0f;
    return true;
}

bool inputDown(const Bind& bind, const Devices& devices)
{
    switch (bind.kind)
    {
    case Bind_Key:
        return devices.keyboard->keyDown(static_cast<io::InputDeviceKeys>(bind.code));
    case Bind_Button:
        return devices.mouse && devices.mouse->buttonDown(static_cast<io::InputDeviceButtons>(1u << bind.code));
    case Bind_WheelUp:
        return devices.wheel > 0.0f;
    case Bind_WheelDown:
        return devices.wheel < 0.0f;
    default:
        return false;
    }
}

bool sameInput(const Bind& a, const Bind& b)
{
    return a.kind == b.kind && ((a.kind != Bind_Key && a.kind != Bind_Button) || a.code == b.code);
}

// Down, with its modifiers, and no bind on the same input wants more of the modifiers held now.
bool bindActive(const Bind& bind, const Devices& devices)
{
    if (bind.kind == Bind_None || (bind.mods & devices.mods) != bind.mods || !inputDown(bind, devices))
        return false;
    for (int i = 0; i < demoKeyCount; ++i)
        for (int j = 0; j < bindsPerKey; ++j)
        {
            const Bind& other = s_binds[i][j];
            if (other.kind != Bind_None && sameInput(other, bind) && other.mods != bind.mods
                && (other.mods & bind.mods) == bind.mods && (other.mods & devices.mods) == other.mods)
                return false;
        }
    return true;
}

bool anyActive(DemoKey key, bool wheels)
{
    Devices devices;
    if (static_cast<unsigned>(key) >= static_cast<unsigned>(demoKeyCount) || !readDevices(devices))
        return false;
    for (int j = 0; j < bindsPerKey; ++j)
    {
        const Bind& bind = s_binds[key][j];
        const bool wheel = bind.kind == Bind_WheelUp || bind.kind == Bind_WheelDown;
        if (wheel == wheels && bindActive(bind, devices))
            return true;
    }
    return false;
}

// The keys' names on the keyboard, by DirectInput number, where they are letters or digits.
std::wstring plainKeyName(int code)
{
    static const char* const rows[] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM" };
    static const int starts[] = { io::IDKey_1, io::IDKey_Q, io::IDKey_A, io::IDKey_Z };
    for (int r = 0; r < 4; ++r)
    {
        const int length = static_cast<int>(std::strlen(rows[r]));
        if (code >= starts[r] && code < starts[r] + length)
            return std::wstring(1, static_cast<wchar_t>(rows[r][code - starts[r]]));
    }
    if (code >= io::IDKey_F1 && code <= io::IDKey_F10)
        return L"F" + std::to_wstring(code - io::IDKey_F1 + 1);
    if (code == io::IDKey_F11 || code == io::IDKey_F12)
        return code == io::IDKey_F11 ? L"F11" : L"F12";
    switch (code)                                     // as on an American keyboard
    {
    case io::IDKey_Minus:  return L"-";
    case io::IDKey_Equals: return L"=";
    case io::IDKey_Comma:  return L",";
    case io::IDKey_Period: return L".";
    case io::IDKey_Slash:  return L"/";
    case io::IDKey_Home:   return L"Home";
    default:               return std::wstring();
    }
}

std::wstring bindName(const Bind& bind)
{
    namespace texts = hud::demoTexts;
    std::wstring name;
    if (bind.mods & Mod_Shift) name += L"Shift+";
    if (bind.mods & Mod_Ctrl)  name += L"Ctrl+";
    if (bind.mods & Mod_Alt)   name += L"Alt+";
    switch (bind.kind)
    {
    case Bind_WheelUp:   return name + texts::wheelUp.get();
    case Bind_WheelDown: return name + texts::wheelDown.get();
    case Bind_Button:
        if (bind.code == 0) return name + texts::mouseLeft.get();
        if (bind.code == 1) return name + texts::mouseRight.get();
        if (bind.code == 2) return name + texts::mouseMiddle.get();
        return name + texts::mouseButton.get() + L" " + std::to_wstring(bind.code + 1);
    case Bind_Key:
        break;
    default:
        return std::wstring();
    }
    switch (bind.code)
    {
    case io::IDKey_Space:      return name + texts::keySpace.get();
    case io::IDKey_ArrowUp:    return name + texts::keyUp.get();
    case io::IDKey_ArrowDown:  return name + texts::keyDown.get();
    case io::IDKey_ArrowLeft:  return name + texts::keyLeft.get();
    case io::IDKey_ArrowRight: return name + texts::keyRight.get();
    case io::IDKey_LeftShift:  return name + texts::keyLeftShift.get();
    case io::IDKey_RightShift: return name + texts::keyRightShift.get();
    case io::IDKey_LeftCtrl:   return name + texts::keyLeftCtrl.get();
    case io::IDKey_RightCtrl:  return name + texts::keyRightCtrl.get();
    case io::IDKey_LeftAlt:    return name + texts::keyLeftAlt.get();
    case io::IDKey_RightAlt:   return name + texts::keyRightAlt.get();
    default:
        break;
    }
    std::wstring plain = plainKeyName(bind.code);
    if (plain.empty() && io::inputDeviceManager)
    {
        // Windows' own name for it, in Windows' language.
        const io::IInputDeviceManager* const manager = static_cast<io::IInputDeviceManager*>(io::inputDeviceManager);
        const io::IKeyboardDevice* const keyboard =
            static_cast<io::IKeyboardDevice*>(manager->getInputDevice(io::IDFKeyboard));
        if (keyboard)
            plain = keyboard->getKeyName(static_cast<io::InputDeviceKeys>(bind.code));
    }
    return name + (plain.empty() ? L"#" + std::to_wstring(bind.code) : plain);
}

} // namespace

bool demoKeyHeld(DemoKey key)
{
    return anyActive(key, false);
}

bool demoKeyTurned(DemoKey key)
{
    return anyActive(key, true);
}

bool demoKeyPressed(DemoKey key)
{
    if (static_cast<unsigned>(key) >= static_cast<unsigned>(demoKeyCount))
        return false;
    const bool down = anyActive(key, false) || anyActive(key, true);
    const bool pressed = down && !s_wasDown[key];
    s_wasDown[key] = down;
    return pressed;
}

bool demoKeyTappedTwice(DemoKey key, double now)
{
    if (static_cast<unsigned>(key) >= static_cast<unsigned>(demoKeyCount))
        return false;
    const bool down = anyActive(key, false);
    if (down && !s_tapWasDown[key])
    {
        s_tappedTwice[key] = s_tappedOnce[key] && now - s_lastTap[key] <= doubleTapSeconds;
        s_tappedOnce[key] = true;
        s_lastTap[key] = now;
    }
    if (!down)
        s_tappedTwice[key] = false;
    s_tapWasDown[key] = down;
    return s_tappedTwice[key];
}

void setDemoKeysBarOpen(bool open)
{
    s_barOpen = open;
}

int demoKeySpeedStep()
{
    if (!s_loaded)
        load();
    return s_speedStep;
}

bool applyDemoGameControls()
{
    if (!s_loaded)
        load();
    io::IControlMapManager* const manager =
        static_cast<io::IControlMapManager*>(static_cast<void*>(io::controlMapManager));
    if (!manager)
        return false;
    int changed = 0;
    io::IControlMap* const gameMap = manager->getControlMap(std::string("defaultGameControlMap"));
    for (int i = 0; gameMap && i < gameKeyCount; ++i)
    {
        if (!s_gameSet[i])
            continue;
        // The first input the file gives is the primary: the map reads an alternate only beside one.
        Bind binds[bindsPerKey] = { none, none };
        int count = 0;
        for (int j = 0; j < bindsPerKey; ++j)
            if (s_gameBinds[i][j].kind != Bind_None)
                binds[count++] = s_gameBinds[i][j];
        for (int j = 0; j < bindsPerKey; ++j)
        {
            const Bind& bind = binds[j];
            const bool button = bind.kind == Bind_Button;
            static_cast<io::ControlMap*>(gameMap)->replaceTriggerInput(
                gameKeys[i].trigger, j == 1, bind.kind == Bind_None ? 0 : button ? 2 : 3,
                button ? io::IDFMouse : io::IDFKeyboard, button ? static_cast<int>(1u << bind.code) : bind.code,
                gameKeys[i].threshold);
        }
        ++changed;
    }
    if (s_mouseSensitivity > 0.0f)
    {
        const char* const maps[2] = { "InfantryPlayerInputControlMap", "defaultPlayerInputControlMap" };
        for (int i = 0; i < 2; ++i)
            if (io::IControlMap* const map = manager->getControlMap(std::string(maps[i])))
                map->setMouseSensitivity(s_mouseSensitivity);
        ++changed;
    }
    if (changed)
    {
        std::fprintf(stderr, "[DEMO] game keys and mouse sensitivity from the viewer's file: %d changed\n", changed);
        std::fflush(stderr);
    }
    return changed > 0;
}

std::vector<std::wstring> demoKeyNames(DemoKey key)
{
    std::vector<std::wstring> names;
    if (static_cast<unsigned>(key) >= static_cast<unsigned>(demoKeyCount))
        return names;
    if (!s_loaded)
        load();
    for (int j = 0; j < bindsPerKey; ++j)
        if (s_binds[key][j].kind != Bind_None)
            names.push_back(s_names[key][j].empty() ? bindName(s_binds[key][j]) : s_names[key][j]);
    return names;
}

#else

bool demoKeyHeld(DemoKey) { return false; }
bool demoKeyTurned(DemoKey) { return false; }
bool demoKeyPressed(DemoKey) { return false; }
bool demoKeyTappedTwice(DemoKey, double) { return false; }
std::vector<std::wstring> demoKeyNames(DemoKey) { return std::vector<std::wstring>(); }
void setDemoKeysBarOpen(bool) {}
int demoKeySpeedStep() { return 25; }
bool applyDemoGameControls() { return false; }

#endif

} // namespace hfe
} // namespace dice
