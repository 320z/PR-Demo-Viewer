# Demo viewer

What the viewer adds to the engine: client demo playback plus seeking, a progress bar, first-person
and cinematic cameras, maps, and a few viewing aids. It is not proposed for merge into OpenBF2.

## Base

It sits on top of these OpenBF2 pull requests:

- **#62** (client demo playback: `feat/demo-playback`), unchanged;
- the three console commits from **#102** (conditions, `var`/`const`/assignment, `return` and
  `->` capture), with their original author.

One commit then adds the viewer and the engine fixes that playing demos of mod content turned up
(listed at the end). Later commits add the viewing aids and two more fixes (ragdolls in demos,
three particle properties). Comments marked
`[CHOSEN, not recovered]` are OpenBF2 additions, not recovered retail behaviour.

## Opening a demo

Build the client with its native plugins ([Client and plugins](building.md#client-and-plugins)),
then start it with a demo's `.con` file:

```powershell
BF2.exe +modPath mods/bf2 +fullscreen 0 +szx 800 +szy 600 +restart 1 +demo mods/bf2/demos/<demo>.con
```

The game's own menu path to demos works as well. The viewer needs no change to the game's files;
see [HUD content](#hud-content).

## Controls

| Input | Action |
| --- | --- |
| Space | Next player. In the free camera, it follows the player nearest the middle of the view (within 12°) in third person, flying there from the camera's place; with nobody there, the next player |
| Shift + Space | Previous player |
| Right mouse (alt fire) | Next camera: free → third person → first person → free |
| Mouse, W/A/S/D, crouch/prone | Free camera: turn, fly, down/up. Shift is slow, sprint is fast |
| Mouse, mouse wheel | Third person: angle and distance |
| W/S, A/D, crouch/prone | Third person: move the view up and down, and sideways (Shift is slow). It starts centred again when third person comes after the free camera |
| E (use) | Third person: lock the view to what it follows (see below) |
| 1-9 | Slow-motion ratios (retail) |
| Q (commo rose) | Demo controls: restart (seeks to 0:00), 0.25x, -10 s, +10 s, and the game's other actions |
| Map keys | Big map and minimap zoom, for the followed player |
| Tab | Scoreboard |

## Progress bar

The bar is drawn over the whole HUD at the bottom of the screen. In a widescreen window it runs
to the window's edges: the lanes span the whole width, the speeds and the camera row sit at the
left edge, the tickets and the view tools at the right edge, and -10 s / pause / +10 s and the
time stay in the middle. The bar is built for the window the HUD is first drawn in (up to 2.7:1).

- **Controls row:** the speeds (0.25x to 8x, kept across a pause), -10 s / pause / +10 s, the
  time, and each team's tickets beside its flag (the scoreboard's; its name when the game has no
  flag for it). A seek shows "Loading..." in place of the tickets.
- **Camera row:** the cinematic camera's smoothing (0 = off, 1 to 3; 1 at start), the roll mode
  (A and D roll the free camera; with the camera lock, whether the view tilts), the cinematic view (hides the HUD, the maps and the 3D tags,
  and keeps the sights and the bar), and the camera lock.
- **Camera lock** (the padlock, or E in third person): the view turns with what it follows, so a
  chosen angle stays on a vehicle's wheel or on a soldier's weapon. On foot it follows his aim; in a
  vehicle, the seat's turret or, for a seat without one, the vehicle. The controls are third person's.
  The roll button beside the smoothing says whether the view tilts with what it follows: it lights up
  when the lock goes on; click it off and the horizon stays level. The view then follows the heading,
  and the aim up and down on foot or at a turret, but not a vehicle's own pitch and roll.
  The framing stays when the view goes to another soldier or to the same seat of another such vehicle. With smoothing the angle trails a little and the point stays exact.
- **Field of view**, beside the camera lock: a slider from 20 to 140. Click or drag it; the
  line on it marks the original, 90, and catches the handle. It scales each view's own field of view,
  so a followed player's scope still zooms. A wide one does not shorten the distance at which players,
  vehicles and the map's objects are drawn.
- **View tools**, on the camera row under the tickets:
  - fog levels 0 to 3;
  - the followed player's line of sight;
  - the players through walls.
- **Lanes:**
  - captures;
  - vehicles lost;
  - the match's deaths;
  - the followed player's deaths and kills.

  Hovering shows the time and the events under the pointer (up to six lines). A click seeks
  there.

Seeking uses checkpoints taken every minute, so a jump costs at most a minute of replay.

## View tools

- **Fog** (`demo.setFogLevel 0..3`):
  - **0** is the map's own fog;
  - **1** and **2** push the fog and the view distance out (x1.6, x2.5);
  - **3** removes the fog at level 2's view distance. The world ends sharply at the far plane, since
    nothing is drawn past it.

  The map's values are taken again whenever the map sets its own. Levels 2 and 3 draw more and
  cost frame time.
- **Line of sight** (`demo.toggleSightLine`): from the followed player's eyes (on foot, or in a
  seat with no weapon) or from his seat's weapon, to the first thing it meets, or 500 m. It is drawn in his team's
  colour and hidden where the world is in front of it. It is not drawn in first person.
- **Players through walls** (`demo.togglePlayersThroughWalls`): every living soldier's hidden
  parts, drawn over the world in his team's colour. The visible parts stay as they are. A
  soldier the game does not draw, such as one inside a closed vehicle, is not shown.

All three, and Space's focus, act during demo playback only. The viewer publishes nothing
outside it, so a live game shows none of the overlay.

## Console commands

The `demo.*` commands added by the viewer:

| Command | Effect |
| --- | --- |
| `demo.seekDemo <seconds>` | Seek to a time |
| `demo.seekDemoRelative <seconds>` | Seek by an offset |
| `demo.seekDemoToPointer` | Seek to the time under the bar's hover line |
| `demo.setDemoSpeed <percent>` | Playback speed, kept across a pause |
| `demo.setCameraSmoothing <0..3>` | Cinematic camera smoothing |
| `demo.toggleCameraRoll` | Free camera roll mode; with the camera lock, the view's tilt |
| `demo.toggleCinematicView` | Cinematic view |
| `demo.toggleCameraLock` | Third-person view locked to the followed player's aim or vehicle |
| `demo.setFov <20..140>` | Field of view (90 = the original) |
| `demo.setFogLevel <0..3>` | Fog level |
| `demo.toggleSightLine` | Followed player's line of sight |
| `demo.togglePlayersThroughWalls` | Players through walls |

The HUD variables the bar reads are registered by `Game/HudInformationLayer.cpp` (`Demo...`).

## HUD content

A game that shipped the viewer would carry its HUD in the menu archives:

- the bar's script in `Menu_server.zip`, `HUD/HudSetup/Communication/HudElementsDemoProgress.con`;
- its textures in `Menu_client.zip`, `HUD/Texture/Ingame/DemoProgress/`;
- the demo controls' and the cinematic view's changes in the game's own HUD scripts.

Changed archives would stop the stock client, which aborts at HUD variables it does not know,
and servers that check content would refuse them. So the engine adds the same content after the
game's HUD scripts run:

- `Menu/DemoViewerHudFiles.cpp` makes the script and the textures;
- `IO/File/FileManager` serves them as built-in files, read like archive members;
- `Menu/DemoViewerHud.cpp` makes the remaining changes through the HUD builder.

If the game's own HUD has the node `DemoProgress`, none of this runs. The header of
`Menu/DemoViewerHud.cpp` says how to move the content into the archives.

## Overlay

`Game/DemoRecorder/DemoViewerOverlay.h` is the contract between the viewer and the renderer. Each
drawn frame, the viewer publishes plain data through a class-manager simple singleton:

- the line of sight's ends and colour;
- the soldiers to show and their colours.

`RendDX9/DemoViewerOverlayDraw.cpp` draws it after the world, before the first-person passes.

- **Soldiers:** a soldier's skinned meshes are noted as the world draws them
  (`SkinnedMesh::draw`), then drawn again with the overlay's own shaders. These are compiled at
  run time and use the game's two-bone skinning.
  - With a stencil buffer, one pass marks where the soldiers are seen and a second colours the
    rest of each soldier, once per pixel.
  - Without one, the colour goes wherever the depth test fails.
- **State:** everything goes through the renderer's state manager, and the pass restores what it
  changed.

## Validation

`cmake --build out/build/local-x86 --target bf2_run_checks` passes all six checks, and every
target builds, including the dedicated server. Two checks change on this branch:

- `bf2_runtime_pair` expects one more root dirty call at the start of `Object::removeChild`.
  This is a deliberate deviation: the root's collision chain is reset before a child leaves, so a
  later mass destruction (a world reset, a backward seek, the game's exit) no longer reads freed
  memory.
- `bf2_demo_playback_read` defines `g_system` as null. The demo camera reads the wall clock when
  there is a system, and the check links no `Globals.cpp`.

## Engine fixes on this branch

Found while playing demos of mod content:

- **Console:**
  - script compatibility with mod content;
  - block state reset per depth;
  - `rem` in any case;
  - recovered `hudItems.setString`/`setFloat` and `hudBuilder.setTextNodeOutLine`.
- **Registered bindings:** the missing `GeometryTemplate`, `ObjectTemplate`, `renderer.water*` and
  LOD-scale bindings, and the sprite particles' `nearCullingEnable`, `windSpeedAgeDistance` and
  `windAgingFactor` (the renderer had the values, nothing set them).
- **Ragdolls in demos:** a client ragdoll waits for the server's first ragdoll state, and a demo
  may carry none for a death, so the body stood in its last pose. During playback it now waits at
  most 0.5 s, then falls on its own; a state that comes later still takes over.
- **Networking:**
  - `BitStream::writeBits` never reads past the source field;
  - net update records carried forward in `Player`, `ScoreManager` and `SpawnGroup`;
  - the remote fire latch cleared after `stepWorld` reads it.
- **Grappling hook, rope and ladder containers:** freed ropes and climbers, climb states, rope
  link rows and climb phase.
- **Collision:** the root's collision chain reset before a child leaves it.
- **Rendering:**
  - a large-address-aware client;
  - the sky binds `FogColor`;
  - one compiled shader cache per mod;
  - dynamic shadow fixes;
  - the renderer's per-call trace only on request;
  - the window's aspect kept in demos;
  - the first-person weapon's view takes the window's aspect at start-up. It kept 4:3, so a
    widescreen window stretched the weapon and the arms sideways.
- **HUD in a widescreen window:** the HUD keeps its proportions. Retail draws its 800x600 over
  the whole window, so a widescreen window stretched every part of it sideways (the commo rose
  and the minimap became ovals). The HUD is now 600 high and as wide as the window's aspect
  makes it, never under 800: the 800x600 stays in the middle and what the HUD places past
  either side of it shows there. The pointer reaches the window's edges, and buttons out there
  take clicks.
