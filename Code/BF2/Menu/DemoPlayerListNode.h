// [CHOSEN, not recovered] OpenBF2's demo viewer: the list of players at the right of the screen while
// the demo controls (Q) free the pointer, in the order Space goes through them, from the top down
// (Game/DemoRecorder/DemoPlayerOrder.h).
//
// A name dragged up or down changes places as it goes. Near the list's top or bottom edge the list
// scrolls under it, the faster the nearer to the edge and faster still past it. A click on a name
// follows that player, as on the scoreboard. The mouse wheel and the bar at the right scroll too.
//
// The HUD's own list node moves by whole rows, so this one draws itself. Like the bar's, its place comes
// from Game/DemoProgressBarLayout.h; Menu/DemoViewerHud.cpp makes it.
#ifndef MENU_DEMOPLAYERLISTNODE_H
#define MENU_DEMOPLAYERLISTNODE_H
#include "../External/BFMeme/Node.h"
#include "../External/BFMeme/Quad.h"
#include "Bf2Style.h"
#if !DEDICATED
#include <map>
#include <string>
#include <vector>
namespace dice { namespace meme {
class DemoPlayerListNode : public Node {
public:
    // Its pictures: the two of the line at the top, a camera and its order, and each row's grip.
    struct Pictures { int camera, order, grip; };
    explicit DemoPlayerListNode(const char* name = nullptr, int font = 0, const Pictures& pictures = Pictures());
    TypeDescriptor* getType() override;
    unsigned int getObjectSize() override;
    const char* getName() override;
    bool setName(const char*) override;
    bool slot_0x24() override;
    bool updateSelf(System*, const NodeState*, const Rect*, float) override;
    void paintSelf(System*, const NodeState*, const Rect*, const Rect*, RenderContext*) override;
    static TypeDescriptor* getClassType();

private:
    Rect bodyOf(const Rect& bounds) const;                 // the part with the rows
    float maxScroll(const Rect& body) const;
    void thumbOf(const Rect& body, float* top, float* height) const;
    int placeOf(int playerId) const;                       // its row, or -1
    void animate(const Rect& body);
    void drag(const Rect& body, float step);
    void drawBox(System*, const Rect& box, const Rect* clip, const Color&, RenderContext*, int texture = 0) const;
    float textWidth(System*, const std::wstring& text) const;
    void drawText(System*, const std::wstring& text, float x, float y, float width, float z, const Rect* clip,
                  const Color&, RenderContext*);
    void drawRow(System*, int playerId, float y, const Rect& body, const Rect* clip, RenderContext*);

    std::string m_name;
    int m_font;
    Pictures m_pictures;
    Bf2Style m_style;
    std::vector<int> m_players;                            // the rows, top down
    std::map<int, float> m_rowY;                           // where each is drawn, in the content: a row
                                                           // that changes places slides to the new one
    double m_updateClock;                                  // the last update's wall clock, and the last
    double m_clock;                                        // picture's: the updates come with the
                                                           // simulation's ticks, the motion with each picture
    float m_pointerY;
    float m_scroll, m_scrollTarget;                        // the content's y at the body's top
    int m_followed;
    int m_hovered;
    bool m_wasPressed;
    int m_pressedPlayer;                                   // the row the button went down on, or -1
    float m_pressY;
    float m_grabY;                                         // the pointer's y in that row
    bool m_dragging;
    bool m_leftEdges;                                      // the drag was away from both edges once
    bool m_thumbHeld;
    float m_thumbGrabY;
};
} }
#endif
#endif
