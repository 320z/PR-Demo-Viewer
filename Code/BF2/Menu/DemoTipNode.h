// [CHOSEN, not recovered] OpenBF2's demo viewer: what the bar's controls are called, in a box over the bar
// while the pointer is on one, and what they do once it has stayed there for a while. The texts are in
// DemoViewerTexts.cpp and the controls' places in Game/DemoProgressBarLayout.h; Menu/DemoViewerHud.cpp
// makes the node, over the rest of the bar.
#ifndef MENU_DEMOTIPNODE_H
#define MENU_DEMOTIPNODE_H
#include "../External/BFMeme/Node.h"
#include "../External/BFMeme/Quad.h"
#include "../Game/DemoProgressBarLayout.h"
#include "Bf2Style.h"
#if !DEDICATED
#include <string>
#include <vector>
namespace dice { namespace meme {
class DemoTipNode : public Node {
public:
    explicit DemoTipNode(const char* name = nullptr, int font = 0);
    TypeDescriptor* getType() override;
    unsigned int getObjectSize() override;
    const char* getName() override;
    bool setName(const char*) override;
    bool slot_0x24() override;
    bool updateSelf(System*, const NodeState*, const Rect*, float) override;
    void paintSelf(System*, const NodeState*, const Rect*, const Rect*, RenderContext*) override;
    static TypeDescriptor* getClassType();

    struct Control
    {
        Control() : id(0), inList(false) {}
        int id;                                            // 0: none
        hfe::demoBar::Rect place;                          // in the HUD's 800x600
        bool inList;                                       // of a list a box opened: its tip goes beside it
        std::wstring name, description;
    };

private:
    float textWidth(System*, const std::wstring& text) const;
    std::vector<std::wstring> wrapped(System*, const std::wstring& text, float width) const;
    void drawText(System*, const std::wstring& text, float x, float y, float z, const Rect* clip, const Color&,
                  RenderContext*);

    std::string m_name;
    int m_font;
    Bf2Style m_style;
    Control m_control;                                     // the one under the pointer
    double m_since;                                        // the wall clock when it came there
    double m_updateClock;
};
} }
#endif
#endif
