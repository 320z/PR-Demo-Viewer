// [CHOSEN, not recovered] OpenPR: what the OpenBF2 client needs to play Project Reality demos.
//
// Written from the analysis of PR 1.9's client extension, rhooks.dll, with the permission of Project
// Reality Management. Not part of OpenBF2, and not made by the Project Reality team.
//
// What it provides, all inert unless the running mod is PR (isActive):
//   - the HUD variables rhooks.dll registers in C++ (tutorial, FCS, bleed, kits, network...),
//     with rhooks' types and default values;
//   - the console commands PR's HUD scripts use: hudItems.add{Bool,Char,Wchar,Int,Float}HudItem,
//     hudItems.setInt, hudItems.setWstring, hudItems.setWstringFromWcharPtr and
//     adminNotifications.remove;
//   - PR's server-to-client message channel: data block type 14 whose payload starts with 0x01
//     (id byte, then fields split by 0x01), sent by PR's server scripts through
//     host.sgl_sendTextMessage;
//   - the timed "...Showvar" flags and the eight-entry admin warning history those messages drive.
#ifndef OPENPR_OPENPR_H
#define OPENPR_OPENPR_H
#include "../Core/BuildConfig.h"
#if !DEDICATED

namespace dice { namespace meme { class System; } }

namespace dice { namespace hfe { namespace openpr {

// True when GSModDirectory names PR (mods/pr or mods/pr_edit). OPENPR=1 forces it on, OPENPR=0 off.
bool isActive();

// Registers rhooks' C++ HUD variables. BF2HudManager::init calls it before HudSetupMain.con runs,
// the stage rhooks reaches by running its init in place of BF2Engine::initEngine's first call.
void registerHudVariables();

// Per-frame work: expires the timed Showvar flags and sets WeaponZoom. Called beside
// HudInformationLayer::update.
void update();

// Handles a completed data block if it is a PR message; returns true when it consumed it.
// GameClient::handleDataBlock calls it before its demo-playback early return, so demos apply
// the messages they carry.
bool handleDataBlock(unsigned int type, const unsigned char* bytes, unsigned int size);

// True while a PR demo plays. The object cache then stays off, whatever GSUseObjectCache says:
// the cache is filled at level load with each side's own counts, and a PR server adds to its
// counts at run time (object spawner templates its Python creates: 145 LaserTarget_dummy against
// the client's 1). Every cached id past that template then differs between the demo and the
// client, and a server id that lands on a client-cached object of another template is fatal in the
// engine ("Networkable already added"). With the cache off the client takes the server's ids.
// ObjectManager::createObject and GameLogic::createPreStoredObjects ask it.
bool demoWithoutObjectCache();

// rhooks' strategicObject.iconsize for a StrategicObject component template (19 when unset):
// Bf2MenuMapNode sizes the map's strategic-object icons with it, as PR does.
float strategicIconSize(const void* strategicComponentTemplate);

// PR's HUD hangs what belongs at the screen's sides on four transform nodes made at 0,0
// (generalhudsettings.con, "Hud that gets aligned to the sides"): IngameHudLeft, IngameHudLeftTop,
// IngameHudRight and IngameHudRightTop. In PR they stand at the window's edges when the HUD is
// wider than its 800 (Ref2System::prepareRenderView widens it to the window's aspect): this moves
// them out by half the extra width, left or right. Ref2System::prepareRenderView calls it each frame.
void alignHudSides(meme::System& hud, float hudWidth);

} } }

#endif
#endif
