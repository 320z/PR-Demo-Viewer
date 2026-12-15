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

The viewer reads its shortcuts from the keyboard and the mouse itself, not through the player's control
map (`Game/DemoRecorder/DemoViewerKeys.h`); the defaults are below. Each action has up to two binds, a key, a mouse button or a turn of the wheel, each with or without Shift,
Ctrl and Alt; of two binds on the same key, the one with more of its modifiers held wins, so Shift +
Space is previous player and not next player too. A file named by `OPENBF2_KEYS` sets them
(`Game/DemoRecorder/DemoViewerKeys.cpp` describes its lines; the app's **Settings > Viewer shortcuts**
writes it with only the shortcuts the player changed, so the others follow the defaults of each
version), along with how much a press of faster or slower changes the speed, and the bar's tips name
the shortcuts it chose. Nothing is read while the console or the chat is
open, nor the mouse while the bar is. With `OPENBF2_PROFILE_CONTROLS=1` the engine also takes the
controls of the Default profile, which the profile load skips as shipped (the app copies the player's
PR profile there): mouse sensitivity and the game's own keys. Without it, the same file can change four
of the game's own keys, the ones a demo uses (the bar, the scoreboard, the big map and the minimap
zoom), and the mouse sensitivity: once PR's `Settings/Controls.con` has made the control maps, the
engine puts those keys in `defaultGameControlMap`, a key or a mouse button alone since a control map
has no Shift, Ctrl or Alt, and the sensitivity in the infantry's maps, which a demo reads the mouse
through, on PR's scale (its default is 1).

| Input | Action |
| --- | --- |
| 1, 2, 3 | Free camera, third person, first person |
| Space | Next player, down the [list of players](#list-of-players). In the free camera, it follows the player you are looking at in third person, flying there from the camera's place. He need not be in the very middle of the view: the nearer he is, the further off it he may be, and a player in sight goes before one behind a wall or a hill. With nobody there, the next player |
| Shift + Space | Previous player, up the list |
| (none by default) | Follow the player in view, from any camera; following a player, it takes another |
| P | Pause and play |
| Left / right arrow | 10 seconds back / forward |
| - / = | Slower / faster, by a step the file sets (0.25x by default), from one step up to 10x |
| Home | Back to the start |
| Right mouse button | Next camera: free → third person → first person → free |
| Mouse, W/A/S/D, Left Ctrl/Z | Free camera: turn, fly, down/up. Shift is slow; W pressed twice, or the fast key, is fast |
| Mouse, mouse wheel | Third person: angle and distance |
| W/S, A/D, Left Ctrl/Z | Third person: move the view up and down, and sideways (Shift is slow). It starts centred again when third person comes after the free camera |
| C | Third person: the view centred again; locked, the lock's point goes back to where it began |
| E | Third person: lock the view to what it follows (see below) |
| Shift + E | Third person: the next part the lock can follow here, as the bar's button |
| Up / down arrow, mouse wheel | Third person: nearer / farther, steadily while held; the wheel by steps |
| Comma / period | Field of view: narrower / wider, picking up speed while held and easing to a stop when let go |
| The key after the period | Field of view: the original |
| F / Shift + F | Fog: one level less / more |
| (none by default) | Line of sight, camera tilt, cinematic view, camera smoothing, change of player, the distance of names and health bars: as the bar's buttons; fast |
| X | Players through walls |
| V | Players' names |
| H | Health bars over the players and the vehicles |
| Q (commo rose) | Demo controls: restart (seeks to 0:00), 0.25x, -10 s, +10 s, and the game's other actions; the bar's buttons and the list of players |
| M, N | Big map and minimap zoom, for the followed player |
| Tab (hold) | Scoreboard, with the pointer out: a click on a name follows that player (see below) |

## Scoreboard

The game's own, filled from the demo. Team 1 is always at the left in red and team 2 at the right in
blue, whoever is followed, and each player's kit shows for both teams. It opens on the Squads page the
first time, at the followed player, whose row is marked.

A click on a name, on any page, follows that player in the view of the moment: in first person it goes
to his first person, and the free camera goes to third person. A dead player can be chosen too; one who
has not spawned since he joined leaves the view where it is until he does. The spectator's movement keys
and Space still work while the scoreboard is open.

## List of players

With Q, at the right of the screen: every player in the order Space goes through them, from the top
down, in his team's colour. It starts in the order of the players' ids, as the game has it. Those Space
passes over, dead or not yet in the world, are dimmed, and the followed one is marked.

Drag a name, by the grip before it or anywhere on its row, up or down to change its place. Near the top or the bottom of the list the names scroll
under it, faster the nearer it is to the edge. A click on a name follows that player. The mouse wheel
and the bar at its right scroll the list too. The order lasts until another demo opens; a player who
leaves and comes back, or who is gone while a seek runs, gets his place again, and one who joins after
a change goes to the end.

## Progress bar

The bar is drawn over the whole HUD at the bottom of the screen. In a widescreen window it runs
to the window's edges: the lanes span the whole width, the speeds and the camera row sit at the
left edge, the tickets and the view tools at the right edge, and -10 s / pause / +10 s and the
time stay in the middle. The bar is built for the window the HUD is first drawn in (up to 2.7:1).

- **Controls row:** the speeds (0.25x to 8x, kept across a pause), -10 s / pause / +10 s, the
  time, and each team's tickets beside its flag (the scoreboard's; its name when the game has no
  flag for it). A seek shows "Loading..." in place of the tickets.
- **Camera row:** the cinematic camera's smoothing (0 = off, 1 to 3; 1 at start), the roll mode
  (A and D roll the free camera; with the camera lock, whether the view tilts), the cinematic view (hides the HUD and the maps,
  and keeps the sights, the bar, and the names and health bars while these are on), the camera lock and the part it holds to, and the flight between players.
- **Camera lock** (the padlock, or E in third person): the view turns with what it follows, so a
  chosen angle stays on a vehicle's wheel or on a soldier's weapon. On foot it follows his aim; in a
  vehicle, the seat's turret or, for a seat without one, the vehicle. The controls are third person's.
  The roll button beside the smoothing says whether the view tilts with what it follows: it lights up
  when the lock goes on; click it off and the horizon stays level. The view then follows the heading,
  and the aim up and down on foot or at a turret, but not a vehicle's own pitch and roll.
  The framing stays when the view goes to another soldier or to the same seat of another such vehicle. With smoothing the angle trails a little and the point stays exact.
- **What the lock holds to**, the box after the padlock, with one choice for players in a vehicle and one for
  players on foot:
  - in a vehicle: **Auto** (the seat's turret or, for a seat without one, the vehicle), **Vehicle**, **Turret**
    and **Muzzle**. A driver's or a passenger's view holds to the main gun's turret and muzzle, a gunner's to
    those of the weapon in use. One the vehicle does not have is dimmed, and the lock does as Auto does;
  - on foot: **Auto** (the aim, from the soldier's eyes), **Head**, **Torso** and **Weapon**. With the
    first three the view turns with his aim, and his steps do not shake it. With **Weapon** it holds to the weapon
    in his hands, place and direction, so it swings with it as he runs, reloads or fires; smoothing softens the turns.

  Choosing a part turns the lock on and takes the view to it; W/S and A/D move on from there.
- **Flight between players**, the box after that one: how the view gets to the player it changes to,
  with Space, the scoreboard or the list of players. A click opens the choices:
  - OFF, a cut, as at the start;
  - the arc, a jump over what stands between the two, in at most 1.8 s;
  - the straight arrow, straight there in the same time, above the ground but through buildings;
  - GTA, in the manner of that game's character switch: up until the view looks straight down on the
    player, higher in jumps, across the map and down again onto the next one. It takes from 2.4 s for
    players side by side to 5.2 s across a big map. The farther apart they are the higher it goes, and
    no higher than the map's view distance and fog leave to see. Another Space on the way goes on from
    up there.

  A flight into first person shows the world from outside until it arrives. Space from the free camera
  to the player in view always flies straight.
- **Field of view**, beside the flight's box: a slider from 5 to 160. Click or drag it; the
  line on it marks the original, 90, and catches the handle. The left and right arrow keys move it too, with
  the bar closed as well; let go near 90, it comes to rest on it, and below 45 they move it
  slower the narrower it gets. Below 20 the mouse turns the free camera slower too. It scales each view's own
  field of view, so a followed player's scope still zooms. A wide one does not shorten the distance at which players,
  vehicles and the map's objects are drawn.
- **View tools**, on the camera row under the tickets:
  - fog levels 0 to 3;
  - the followed player's line of sight;
  - the players through walls;
  - the players' names;
  - the health bars. With the names or the bars on, a slider over these buttons sets how far from the
    camera they show.
- **Lanes:**
  - captures;
  - vehicles lost;
  - the players shot down in the match;
  - the followed player's deaths: a red line where he was shot down, a red X where he was dead for good
    (nobody revived him in time, or he was killed outright). An X with no line before it is a
    suicide or a change of team;
  - the followed player's kills.

  Hovering shows the time and the events under the pointer (up to six lines). A click seeks
  there.

- **Names and descriptions:** with the pointer on a control, a box over the bar has its name and, in
  brackets, its shortcuts. After two seconds there it also says what the control does and which keys do
  the same. A row of an open list has
  its box beside it.

Seeking uses checkpoints taken every minute, so a jump costs at most a minute of replay.

## Language

`OPENBF2_LANGUAGE` picks the language of the viewer's own texts: `en`, `pt`, `es` or `ru`, and English
without it. PR Demo Viewer sets it to the language of its window when it opens a demo. Everything else on
screen is the game's, in the game's language. The texts are in `Menu/DemoViewerTexts.cpp`, one column per
language.

The bar keeps the game's font. The English one has no accented letters and no Cyrillic, so
`Menu/DemoViewerFont.cpp` reads it from the installation when the HUD is made and adds them in memory: its
own letters with the accent drawn on them, and the Cyrillic ones from the game's Russian font at the same
size. If it cannot read a font, the bar's texts are in English.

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
- **Names** (`demo.togglePlayerNames`), on when a demo opens: every player's, in his team's colour, through
  walls too. A vehicle has the names of all in it, in the order of its seats, with the camera within 25 m of
  it. Farther away it has the first one's and how many more there are, as `[+2]`. The game's own name tags
  are off while a demo plays.
- **Health bars** (`demo.toggleHealthBars`): what is left of each soldier and vehicle in green, the rest in
  grey. A soldier waiting for a medic has a bar all grey. An empty vehicle has a bar up to 300 m away, and a
  wreck has none.
- **Their distance** (`demo.setTagRange`): the names and the bars show up to 150 m from the camera.
  The slider goes from 10 m to 1000 m, and its right end, All, is the whole map. They get fainter towards
  the end of it. The field of view does not change the distance.

In first person, the followed player and his vehicle have neither. The cinematic view keeps both as they
are: turn them off for a picture with nothing over the world.

All of these, Space's focus and the flight between players act during demo playback only. The viewer publishes nothing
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
| `demo.setLockPart <0..3>` | What the lock holds to: 0 Auto; 1 to 3 the vehicle, its turret and its muzzle, or on foot the head, the torso and the weapon |
| `demo.setPlayerFlight <0..3>` | From player to player: a cut, a jump, straight, up over the map |
| `demo.togglePlayerFlightMenu` | Opens and closes the bar's list of those |
| `demo.followPlayer <id>` | Follow a player, as a click on the scoreboard does |
| `demo.setFov <5..160>` | Field of view (90 = the original) |
| `demo.setFogLevel <0..3>` | Fog level |
| `demo.toggleSightLine` | Followed player's line of sight |
| `demo.togglePlayersThroughWalls` | Players through walls |
| `demo.togglePlayerNames` | Players' names |
| `demo.toggleHealthBars` | Health bars over the players and the vehicles |
| `demo.setTagRange <metres>` | How far from the camera both show; 0 = no limit |

The HUD variables the bar reads are registered by `Game/HudInformationLayer.cpp` (`Demo...`).

## HUD content

A game that shipped the viewer would carry its HUD in the menu archives:

- the bar's script in `Menu_server.zip`, `HUD/HudSetup/Communication/HudElementsDemoProgress.con`;
- its textures in `Menu_client.zip`, `HUD/Texture/Ingame/DemoProgress/`;
- the changes for the demo controls, the scoreboard and the cinematic view in the game's own HUD scripts.

The list of players and the names of the bar's controls are the parts no script can make: HUD nodes of the
engine's own (`Menu/DemoPlayerListNode.cpp`, `Menu/DemoTipNode.cpp`).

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

The names and the health bars are not part of it: `Menu/DemoPlayerTagsNode.h` draws them in the HUD, under
the rest of it.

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
  - a vehicle's gears kept within 1 to 5, as the game does: the count sets the size of the gear in the
    recorded state;
  - a recorded state that does not match its length is skipped, with a line in the log, instead of
    ending the game;
  - the recorded aim: the server cuts its angles to their step instead of rounding them, which puts every
    soldier's aim 0.09 degrees to the left on average and a turret's 0.04. During playback they are read
    as the middle of the step.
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
  - the ground where two levels of detail meet: the middle level began to turn into the coarsest one
    too close to the camera for the size of the ground's cells, which left thin gaps in the ground on
    large maps.
- **Aiming in first person:** the recording only says that the player aims, and the viewer switched to
  the scope and its zoom at once, so the weapon disappeared while it was being raised. The weapon now goes
  up to the eye first, and the scope and the zoom come after the weapon's own delay.
- **Smoke after a seek back:** a destroyed effect leaves its particles that are still alive to play on
  alone until they die, and smoke lives for tens of seconds, so the smoke of later in the demo hung in
  the air after a seek back. Each world reset of a demo (restart, rewind, checkpoint) now clears the
  particles no effect holds any more.
- **HUD in a widescreen window:** the HUD keeps its proportions. Retail draws its 800x600 over
  the whole window, so a widescreen window stretched every part of it sideways (the commo rose
  and the minimap became ovals). The HUD is now 600 high and as wide as the window's aspect
  makes it, never under 800: the 800x600 stays in the middle and what the HUD places past
  either side of it shows there. The pointer reaches the window's edges, and buttons out there
  take clicks.
