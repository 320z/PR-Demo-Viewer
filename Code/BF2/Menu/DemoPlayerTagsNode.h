// [CHOSEN, not recovered] OpenBF2's demo viewer: the players' names and the health bars over the world,
// as the two view tools in the bar ask (Game/DemoRecorder/DemoViewerOverlay.h).
//
// The game's own name tags stop at 64 players, and a mod's settings say when each one shows, so a demo has
// these in their place (hideNametagsForDemo): one tag over each soldier, and one over each vehicle with the
// names of all in it, or from afar the first one's and how many more there are. A tag shows through walls,
// up to the distance from the camera that the bar's slider sets, and gets fainter towards it.
//
// Drawn before the rest of the HUD, which covers it (Menu/DemoViewerHud.cpp makes the node).
#ifndef MENU_DEMOPLAYERTAGSNODE_H
#define MENU_DEMOPLAYERTAGSNODE_H
#include "../External/BFMeme/Node.h"
#include "Bf2Style.h"
#if !DEDICATED
#include <map>
#include <string>
#include <vector>
namespace dice { namespace hfe { namespace world { class IObject; class IPlayer; } } }
namespace dice { namespace meme {
class DemoPlayerTagsNode : public Node {
public:
    // The font has its own dark outline: the names stand on any background.
    explicit DemoPlayerTagsNode(const char* name = nullptr, int font = 0);
    TypeDescriptor* getType() override;
    unsigned int getObjectSize() override;
    const char* getName() override;
    bool setName(const char*) override;
    bool slot_0x24() override;
    void paintSelf(System*, const NodeState*, const Rect*, const Rect*, RenderContext*) override;
    static TypeDescriptor* getClassType();

private:
    struct Name { std::wstring text; int team; };
    struct Tag {
        float x, y;                                        // where it stands, in the HUD
        float distance;                                    // as the view's zoom makes it
        float alpha;
        bool vehicle;
        bool hasHealth;
        float health;                                      // 0 to 1; a player at 0 waits for a medic
        std::vector<Name> names;                           // top down
    };
    void listTags(System*, bool names, bool bars);
    static Name nameOf(hfe::world::IPlayer* player);
    void listEmptyVehicles();
    bool moves(hfe::world::IObject* root);
    void drawBox(System*, const Rect& box, const Rect* clip, const Color&, RenderContext*) const;
    void drawBar(System*, const Tag&, float alpha, const Rect* clip, RenderContext*) const;
    void drawName(System*, const Name&, float x, float y, float alpha, const Rect* clip, RenderContext*);

    std::string m_name;
    int m_font;
    Bf2Style m_style;
    std::vector<Tag> m_tags;                               // this picture's, the farthest first
    std::map<unsigned int, bool> m_moves;                  // by template: it has an engine
    std::vector<unsigned int> m_emptyVehicles;             // ids, listed again twice a second
    double m_listClock;
};
} }
#endif
#endif
