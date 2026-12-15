// [CHOSEN, not recovered] OpenBF2's demo viewer: its HUD content.
//
// In a game that shipped the viewer, its HUD would be game content like the rest of the HUD, in the
// menu archives:
//   - the progress bar: a script in Menu_server.zip, HUD/HudSetup/Communication/
//     HudElementsDemoProgress.con, run at the end of HudSetupMain.con, and its textures in
//     Menu_client.zip, HUD/Texture/Ingame/DemoProgress/ (DemoViewerHudFiles.cpp makes both);
//   - the demo controls (Q, HudElementsDemoRecComm.con): click areas that match the buttons'
//     drawings, since the viewer shows the pointer there, and the viewer's actions on four buttons;
//   - the list of players at the right with the demo controls: a node of OpenBF2's own
//     (DemoPlayerListNode.h), which no HUD script can make;
//   - what the bar's controls are called and do, under the pointer: another (DemoTipNode.h);
//   - the players' names and the health bars over the world: another such node (DemoPlayerTagsNode.h),
//     before all the rest of the HUD;
//   - the scoreboard (Tab, HudElementsScoreboard.con): its help line says what a click does in a demo;
//   - the cinematic view: "hudBuilder.setNodeLogicShowVariable AND DemoCinematicView 0" after the
//     show condition of each part of the game's HUD it hides, in the scripts that make those parts.
// The game's archives have none of it, and changed archives would not do: the game's own BF2.exe
// stops at the first HUD variable it does not know (the bar's are OpenBF2's), and a server that
// checks content refuses them. So OpenBF2 adds the same content to the HUD once the game's scripts
// have built it (BF2HudManager::init): the bar's files as built-in files (IO/File/FileManager.h),
// read and run like archive members, and the rest as the builder calls those script lines make.
//
// To make it game content instead: put the files demoViewerHudFiles() makes into the archives, run
// the bar's script from HudSetupMain.con as above, and write the changes below into the game's
// scripts. Once the game's HUD has the node DemoProgress, none of this runs.

#include "DemoViewerHud.h"
#if !DEDICATED

#include "DemoPlayerTagsNode.h"
#include "DemoViewerFont.h"
#include "DemoViewerHudFiles.h"
#include "Ref2System.h"
#include "../Game/DemoProgressBarLayout.h"
#include "Bf2HudBuilder.h"
#include "Bf2ButtonNode.h"
#include "Bf2TextNode.h"
#include "../External/BFMeme/Node.h"
#include "../External/BFMeme/System.h"
#include "../External/BFMeme/TypeDescriptor.h"
#include "../IO/Console/Console.h"
#include "../IO/File/File.h"
#include "../IO/File/FileManager.h"

#include <sstream>
#include <vector>

namespace dice {
namespace hfe {
namespace hud {

namespace {

// The object called name when it is a T, or derives from one; null otherwise.
template<class T> T* objectNamed(meme::System& system, const std::string& name)
{
    meme::Object* const object = system.findNamedObject(name.c_str());
    if (!object)
        return 0;
    for (meme::TypeDescriptor* type = object->getType(); type; type = type->getBaseType())
        if (type == T::getClassType())
            return static_cast<T*>(object);
    return 0;
}

std::string lowerCase(std::string text)
{
    for (std::string::size_type i = 0; i < text.size(); ++i)
        if (text[i] >= 'A' && text[i] <= 'Z')
            text[i] = static_cast<char>(text[i] - 'A' + 'a');
    return text;
}

void runScript(const std::string& path)
{
    io::mainConsole->run(path, "", "", "", "", "", "", "", "", io::Console::ignoredString_);
}

// ---- the demo controls (Q) ----

// Each button's click area, relative to the button: its drawing, with the overlaps with the centre
// circle trimmed. The game's areas reach far past the drawings, which a pointer shows.
struct RoseArea { const char* button; int x, y, w, h; };
const RoseArea roseAreas[] = {
    { "DemoRecMiddle", 16, 16, 76, 76 },
    { "DemoRecUp", 0, 0, 228, 23 },
    { "DemoRecUpRight", 30, 0, 160, 26 },
    { "DemoRecRight", 6, 0, 192, 26 },
    { "DemoRecDownRight", 30, 0, 160, 26 },
    { "DemoRecDown", 0, 3, 228, 23 },
    { "DemoRecDownLeft", 0, 0, 160, 26 },
    { "DemoRecLeft", 0, 0, 192, 26 },
    { "DemoRecUpLeft", 0, 0, 160, 26 },
};
// Restart seeks to 0:00 instead (demo.restartDemo rebuilds the camera and drops the view under the
// ground); left and right step 10 s back and forward, so the slowest speed (0.1x, up left) gives
// way to 0.25x, the left button's. The other buttons keep the game's actions. An unknown
// localization key shows as itself, so the new labels are plain text.
struct RoseAction { const char* button; const char* command; const char* label; };
const RoseAction roseActions[] = {
    { "DemoRecUp", "demo.seekDemo 0", "HUD_HUD_DEMO_RESTART" },
    { "DemoRecUpLeft", "game.simulationRate 25", "HUD_HUD_DEMO_SLOW_2" },
    { "DemoRecLeft", "demo.seekDemoRelative -10", "-10s" },
    { "DemoRecRight", "demo.seekDemoRelative 10", "+10s" },
};
const char roseParent[] = "DemoRecRose";

// All of it or nothing: demo controls with other buttons (another mod's HUD) stay as they are.
void changeDemoControls(Bf2HudBuilder& builder, meme::System& system)
{
    for (const RoseArea& area : roseAreas)
        if (!objectNamed<meme::Bf2ButtonNode>(system, std::string(area.button) + "ButtonNode"))
            return;
    for (const RoseAction& action : roseActions)
        if (!objectNamed<meme::Bf2TextNode>(system, std::string(action.button) + "LabelTextNode"))
            return;
    for (const RoseArea& area : roseAreas) {
        builder.setActiveObject(roseParent, std::string(area.button) + "ButtonNode");
        builder.setButtonNodeMouseArea(area.x, area.y, area.w, area.h);
    }
    for (const RoseAction& action : roseActions) {
        // The click's actions (index 0) are the game's command, then the press sound. Both go, and
        // the viewer's command comes back with the sound after it.
        const std::string button = std::string(action.button) + "ButtonNode";
        objectNamed<meme::Bf2ButtonNode>(system, button)->setActionForHud(0, 0);
        builder.setActiveObject(roseParent, button);
        builder.setButtonNodeConCmd(action.command, 0);
        builder.setButtonNodeConCmd("sound.playSound rosePress", 0);
        builder.setActiveObject(roseParent, std::string(action.button) + "LabelTextNode");
        builder.setTextNodeString(action.label);
    }
}

// ---- the scoreboard (Tab) ----

// In a demo the pointer is out with the scoreboard and a click on a player's row follows him
// (HudScoreboard::clickForDemo), so the game's line about the right mouse button gives way to that.
const char scoreboardParent[] = "Scoreboard";
const char scoreboardHelp[] = "ActivateMouseHelpText";

void changeScoreboard(Bf2HudBuilder& builder, meme::System& system)
{
    // AND joins the line's own condition, as in hideInCinematicView below.
    if (!system.findNamedObject(scoreboardParent)
        || !objectNamed<meme::Bf2TextNode>(system, std::string(scoreboardHelp) + "TextNode")
        || !system.findNamedObject((std::string(scoreboardHelp) + "CullNode").c_str()))
        return;
    builder.setActiveObject(scoreboardParent, scoreboardHelp);
    builder.setNodeLogicShowVariable("AND", "DemoShow", 0);
    builder.createTextNode(scoreboardParent, "DemoScoreboardHelpText", 10, 542, 780, 18);
    builder.setTextNodeStyle(demoViewerFontName(), 0);
    builder.setTextNodeStringVariable("DemoScoreboardHelpString");
    builder.setNodeColor(0.784f, 0.784f, 0.784f, 1.0f);
    builder.setNodeShowVariable("DemoShow");
    // The Manage page has the packet loss there.
    builder.setNodeLogicShowVariable("AND", "ToggleManage", 0);
}

// ---- the cinematic view ----

// The view hides the parts of the game's HUD hung on these parents (IngameHud, the HUD's corner
// areas and its top layer), apart from those shown by one of the keep variables: the weapon and
// vehicle sights (GuiIndex), the blinding flash, the scoreboard and levels list (Tab), setup, and
// every Demo... variable, the demo's own. The top layer itself (TopLayerHud) stays: the bar hangs
// on it, and the view keeps the bar. So do the names and the health bars over the world, which have their
// own switches.
// OpenPR: Project Reality has no IngameHud; its in-game HUD hangs on IngameHudCenter and
// IngameHudCenterTop.
const char* const cinematicParents[] = { "ingamehud", "ingamehudcenter", "ingamehudcentertop",
                                         "bottomleftstatic", "bottomleftanimate",
                                         "bottomrightstatic", "bottomrightanimate", "toplayerhud" };
const char* const cinematicKeep[] = { "guiindex", "blindinglightdamageshow", "scoreboardshow",
                                      "levelslistshow", "setupshow", "referencecrossshow" };

bool hiddenParent(const std::string& parent)
{
    for (const char* name : cinematicParents)
        if (lowerCase(parent) == name)
            return true;
    return false;
}

bool keepVariable(const std::string& variable)
{
    const std::string name = lowerCase(variable);
    if (name.compare(0, 4, "demo") == 0)
        return true;
    for (const char* keep : cinematicKeep)
        if (name == keep)
            return true;
    return false;
}

struct ScriptNode
{
    std::string parent;
    std::string name;
    bool hasCondition;    // a show variable, or an EQUAL or NOT; AND and OR only join one
    bool keep;
};

// Reads a HUD script the way the console runs it - through its run lines, without rem lines and
// beginRem...endRem blocks - and adds the nodes the cinematic view hides to out: those hung on a
// hidden parent with a show condition of their own, in which no keep variable takes part. A node's
// lines end at the next node, run line or setActiveObject.
void listCinematicNodes(const std::string& path, int depth, std::vector<ScriptNode>& out)
{
    if (depth > 16)
        return;
    io::File file;
    if (!file.open(path, io::IFileSystem::FILEMODE_READ, static_cast<io::IFileSystem::FileAccess>(0), 0))
        return;
    const int size = file.getSize();
    if (size <= 0)
        return;
    std::string text(static_cast<std::string::size_type>(size), '\0');
    text.resize(file.read(&text[0], static_cast<unsigned int>(size)));
    file.close();
    const std::string folder = path.substr(0, path.find_last_of('/') + 1);

    ScriptNode node;
    bool open = false;
    const auto close = [&]() {
        if (open && node.hasCondition && !node.keep && hiddenParent(node.parent))
            out.push_back(node);
        open = false;
    };
    bool commentBlock = false;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream words(line);
        std::vector<std::string> word;
        for (std::string w; words >> w;)
            word.push_back(w);
        if (word.empty())
            continue;
        const std::string verb = lowerCase(word[0]);
        if (verb == "beginrem" || verb == "endrem") {
            commentBlock = verb == "beginrem";
            continue;
        }
        if (commentBlock || verb == "rem")
            continue;
        if (verb == "run" && word.size() >= 2) {
            close();
            std::string script = word[1];
            if (script.size() >= 2 && script[0] == '"' && script[script.size() - 1] == '"')
                script = script.substr(1, script.size() - 2);
            for (std::string::size_type i = 0; i < script.size(); ++i)
                if (script[i] == '\\')
                    script[i] = '/';
            if (script.find('.') == std::string::npos)
                script += ".con";
            listCinematicNodes(script[0] == '/' ? script.substr(1) : folder + script, depth + 1, out);
        } else if (verb.compare(0, 17, "hudbuilder.create") == 0 && verb.size() > 21
                   && verb.compare(verb.size() - 4, 4, "node") == 0 && word.size() >= 3) {
            close();
            node.parent = word[1];
            node.name = word[2];
            node.hasCondition = false;
            node.keep = false;
            open = true;
        } else if (open && verb == "hudbuilder.setactiveobject") {
            close();
        } else if (open && verb == "hudbuilder.setnodeshowvariable" && word.size() >= 2) {
            node.hasCondition = true;
            node.keep = node.keep || keepVariable(word[1]);
        } else if (open && verb == "hudbuilder.setnodelogicshowvariable" && word.size() >= 3) {
            const std::string operation = lowerCase(word[1]);
            if (operation == "equal" || operation == "not")
                node.hasCondition = true;
            node.keep = node.keep || keepVariable(word[2]);
        }
    }
    close();
}

// OpenPR: Project Reality's own message nodes, hung outside the parents above (on Chat and
// GlobalHud): its chat and its admin and game warnings.
struct ExtraNode { const char* parent; const char* name; };
const ExtraNode cinematicExtraNodes[] = {
    { "Chat", "IngameChat" },
    { "GlobalHud", "AdminWarningDisplayLong" },
    { "GlobalHud", "AdminWarningDisplayShort" },
    { "GlobalHud", "GameWarning" },
    { "GlobalHud", "GameWarningCA" },
};

void hideInCinematicView(Bf2HudBuilder& builder, meme::System& system, const std::string& hudScript)
{
    std::vector<ScriptNode> nodes;
    listCinematicNodes(hudScript, 0, nodes);
    // These get a NOT of their own, as OpenPR's menu script gave them: it wraps the node in a cull
    // node of its own whatever its conditions are.
    for (const ExtraNode& extra : cinematicExtraNodes) {
        if (!system.findNamedObject(extra.name))
            continue;
        builder.setActiveObject(extra.parent, extra.name);
        builder.setNodeLogicShowVariable("NOT", "DemoCinematicView", 1);
    }
    for (const ScriptNode& node : nodes) {
        // AND joins the node's condition, which lives in <node>CullNode; without one the builder
        // would stop the game, so a node the scripts did not make as read is left alone.
        if (!system.findNamedObject(node.name.c_str())
            || !system.findNamedObject((node.name + "CullNode").c_str()))
            continue;
        builder.setActiveObject(node.parent, node.name);
        builder.setNodeLogicShowVariable("AND", "DemoCinematicView", 0);
    }
}

// ---- the names and health bars over the world ----

// First among what the HUD's root draws: everything else of the HUD goes over them.
void addPlayerTags(meme::System& system)
{
    meme::Node* const root = system.getRootNode();
    if (!root)
        return;
    meme::DemoPlayerTagsNode* const tags = new meme::DemoPlayerTagsNode(
        "DemoPlayerTags", system.loadFont("Fonts/ingameChatFontLocalOutline_8.dif"));
    const int place = root->getChildCount() > 1 ? 1 : 0;
    tags->setChild(0, root->getChild(place));
    root->setChild(place, tags);
    system.registerObject(tags, nullptr);
}

} // anonymous namespace

void addDemoViewerHudContent(Bf2HudBuilder& builder, menu::Ref2System& system, const std::string& hudScript)
{
    // The game's content has the viewer's HUD, or no place for the bar.
    if (system.findNamedObject("DemoProgress") || !system.findNamedObject(demoProgressParentNode))
        return;
    // How far past 0 and 800 the window shows, either side (DemoProgressBarLayout.h, layoutFor).
    demoBar::setBuiltExtra(static_cast<int>((system.getWidthForWindow() - 800.0f) * 0.5f));
    const std::vector<DemoViewerHudFile> files = demoViewerHudFiles();
    for (const DemoViewerHudFile& file : files)
        io::addBuiltInFile(file.name, file.data);
    runScript(demoProgressScriptName);
    if (!system.findNamedObject("DemoProgress"))
        return;
    changeDemoControls(builder, system);
    // The parts of the bar that HUD script has no words for.
    const demoBar::Rect list = demoBar::layoutFor(demoBar::builtExtra()).playerList;
    builder.createDemoPlayerListNode("DemoProgressControls", "DemoPlayerList", list.x, list.y, list.w, list.h);
    builder.createDemoTipNode("DemoProgressTips", "DemoTip", demoBar::tipLayer.x, demoBar::tipLayer.y,
                              demoBar::tipLayer.w, demoBar::tipLayer.h);
    addPlayerTags(system);
    changeScoreboard(builder, system);
    hideInCinematicView(builder, system, hudScript);
}

} // namespace hud
} // namespace hfe
} // namespace dice

#endif // !DEDICATED
