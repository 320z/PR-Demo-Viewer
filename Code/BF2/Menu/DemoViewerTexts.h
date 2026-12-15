// [CHOSEN, not recovered] OpenBF2's demo viewer: its own texts, in the languages it has. The program
// that opens the demo picks one with OPENBF2_LANGUAGE (en, pt, es or ru); English without it. The game's
// own texts keep the game's language.
#ifndef MENU_DEMOVIEWERTEXTS_H
#define MENU_DEMOVIEWERTEXTS_H

#include "../Game/DemoProgressBarLayout.h"

namespace dice {
namespace hfe {
namespace hud {

enum DemoLanguage { DemoLanguage_English, DemoLanguage_Portuguese, DemoLanguage_Spanish,
                    DemoLanguage_Russian, demoLanguageCount };
DemoLanguage demoLanguage();
// The font has no letters for the language (DemoViewerFont.cpp): English, then.
void useEnglishDemoTexts();

// A text in every language, in the order above.
struct DemoText
{
    const wchar_t* texts[demoLanguageCount];
    const wchar_t* get() const { return texts[demoLanguage()]; }
};
// What a control is called, and what it does.
struct DemoTip { DemoText name, description; };

namespace demoTexts {

extern const DemoText distance, noLimit, team, scoreboardHelp;
// In a vehicle, then on foot.
extern const DemoTip lockParts[2][demoBar::lockPartCount];
extern const DemoTip flights[demoBar::flightCount];
extern const DemoTip back, pause, play, forward, speed, smoothing, roll, cinema, lock, lockPart, flight, fov, fog,
                     sight, walls, names, health, tagRange;
extern const DemoText smoothingOff, fogOfMap, fogNone;
// The sentence a description ends with when its control has shortcuts (DemoTipNode.cpp): "Shortcut: P."
// or "Shortcuts: P or Shift+P.", and the keys' names (Game/DemoRecorder/DemoViewerKeys.cpp).
extern const DemoText keyWord, keysWord, orWord, andWord;
extern const DemoText keySpace, keyUp, keyDown, keyLeft, keyRight, keyLeftShift, keyRightShift, keyLeftCtrl,
                      keyRightCtrl, keyLeftAlt, keyRightAlt, mouseLeft, mouseRight, mouseMiddle, mouseButton,
                      wheelUp, wheelDown;

} // namespace demoTexts
} // namespace hud
} // namespace hfe
} // namespace dice

#endif // MENU_DEMOVIEWERTEXTS_H
