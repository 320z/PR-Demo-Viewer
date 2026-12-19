# PR Demo Viewer

Watch the [Project Reality: BF2](https://www.realitymod.com/) demos you have already recorded, on
Windows, without opening the game itself.

![A demo in third person with the progress bar, the demo controls and the list of players open](docs/demo-viewer.jpg)

**[▶ Watch the video on YouTube](https://youtu.be/Bc-6YuuhVNE)**

- Opens any `.bf2demo` recorded by the PR client, with the list of your demos, their maps and dates.
- Seek anywhere on a progress bar that marks captures, vehicles lost, deaths and kills.
- The game's scoreboard, with both teams' squads, scores and kits: click a name to follow that player.
- The list of players in the order the camera goes through them: drag a name to change it.
- 0.25x to 8x speed, pause, -10 s / +10 s.
- Free, third-person and first-person cameras. The third-person one can lock to a vehicle, its turret or its
  muzzle, or to a soldier's head, torso or weapon, and turn with them.
- From one player to the next with a cut, a jump, straight there, or up over the map as in GTA.
- Field of view slider, fog levels, the followed player's line of sight, and players shown through walls.
- Everybody's names and health bars over the players and the vehicles, up to the distance you choose.
- The bar's buttons say what they are called under the pointer, and what they do after two seconds there.
- English, Portuguese, Spanish and Russian, in the window and on the progress bar.

It only plays demos: the game in it cannot join or host a server.

**Unofficial.** Not affiliated with the Project Reality team or with EA. You need your own Project
Reality installation: the program reads the maps and models from there and never changes it.

## Install

1. Download `PR-Demo-Viewer-Setup.exe` (installer, no administrator needed) or `PR-Demo-Viewer.zip`
   (extract it anywhere) from the
   [releases page](https://github.com/samussd/PR-Demo-Viewer/releases/latest).
2. Open PR Demo Viewer, pick a demo and click **Watch**.

The program is not signed, so Windows may say it protected your PC: **More info > Run anyway**.

Windows 10 or 11 is needed, with the DirectX 9 and Visual C++ (x86) components that Project Reality
itself uses. If one is missing, the program says so and offers Microsoft's page.

What it writes (its settings, the logs and a cache) goes to `%LOCALAPPDATA%\PRDemoViewer`. To remove
everything, use **Settings > Uninstall** or Windows' own list of programs.

### Linux (native UI + Wine engine)

A native Linux Avalonia (.NET 8) frontend is included. Only the C++ engine
(`engine/BF2.exe`) runs under Wine, with DXVK; no .NET Framework 4.7.2 is needed
in the Wine prefix (about 1.7 GB instead of about 4.6 GB). Details in
[app/linux/README.md](app/linux/README.md).

```sh
tar -xzf PR-Demo-Viewer-Linux-<version>-linux-x64.tar.gz
cd PR-Demo-Viewer-Linux-<version>-linux-x64
./setup-engine.sh
./launch.sh
```

Or build directly from source (needs the .NET 8 SDK):

```sh
dotnet publish app/linux/PRDemoViewer.Linux.csproj -c Release -r linux-x64 --self-contained true
```

Created by samu ([samussd/PR-Demo-Viewer](https://github.com/samussd/PR-Demo-Viewer),
GPL-3.0); Linux port by 320z.

### Updates

When it opens, the program asks GitHub whether there is a newer version and, if so, says it at the top
of the window. The question carries nothing about you, and nothing is downloaded until you click
**Update**. Turn it off in **Settings > Check for updates on opening**.

With the zip, extract the new version to a new folder, or delete the old files first.

### ReShade

ReShade works with the viewer. In its setup:

- **Game:** click **Browse** and paste `%LOCALAPPDATA%\Programs\PR Demo Viewer\engine\BF2.exe`
  (with the zip, `engine\BF2.exe` in the folder you extracted).
- **Rendering API:** DirectX 9.
- **Preset (optional):** a copy of your Project Reality's `ReShadePreset.ini`, for the same look as in the game.

### Reporting a problem

**Settings > Open logs folder** shows the files to send: `engine.log` and `RendDX9Rebuilt.log`, before
opening another demo, which starts them again.

## Controls

These are the default shortcuts. **Settings > Viewer shortcuts** changes them: each action has a primary
and a secondary shortcut, a key, a mouse button or a turn of the mouse wheel, with or without Shift, Ctrl
and Alt (Shift + Space and Space are two different shortcuts there). It also has shortcuts for the bar's
other buttons, sets how much each press of faster or slower changes the speed, and changes the game's
own keys a demo uses (Q, Tab, M and N: a key or a mouse button, without Shift, Ctrl or Alt) and the
mouse sensitivity, or takes these from the selected PR profile.

| Input | Action |
| --- | --- |
| Q | Progress bar's buttons, demo controls and the list of players: click a name to follow that player, drag it to change the order |
| 1, 2, 3 | Free camera, third person, first person |
| Right mouse button | Next camera: free, third person, first person |
| Space, Shift + Space | Next and previous player in that list; from the free camera, the player you are looking at |
| P | Pause and play |
| Left and right arrow keys | 10 seconds back and forward |
| - and = | Slower and faster, 0.25x a press |
| Home | Back to the start |
| Mouse, W/A/S/D, Left Ctrl/Z | Free camera: turn, fly, down and up (Shift is slow, W twice is fast) |
| Mouse, mouse wheel | Third person: angle and distance |
| W/S, A/D | Third person: move the camera up and down, and sideways |
| C | Third person: center the camera again |
| E, Shift + E | Third person: lock the camera to the vehicle, the turret or the soldier's aim, and change which of them; the roll button in the bar keeps the horizon level |
| Up and down arrow keys | Third person: nearer and farther |
| Comma and period | Field of view: narrower and wider; the key after the period puts the original back |
| F, Shift + F | Less and more fog |
| X | Players through walls |
| V | Players' names |
| H | Health bars over the players and the vehicles |
| Tab (hold) | Scoreboard: click a name to follow that player |
| M, N | Big map, minimap zoom |

[docs/demo-viewer.md](docs/demo-viewer.md) describes everything the viewer adds to the engine.

## Build

Visual Studio 2022 or newer with the C++ x86 tools, CMake, Ninja, Python 3, the .NET SDK and
[Inno Setup 7](https://jrsoftware.org/isinfo.php):

```bat
app\build_engine.cmd
python app\build_app.py
```

The folder, the zip and the installer come out in `app\out`.

To release a version:

1. Set `<Version>` in `app/src/PRDemoViewer.csproj`. If the engine's shaders changed, or how it
   compiles them, add one to `ShaderFormat` in `app/src/Game.cs`.
2. Build and test.
3. Publish a GitHub release with the tag `v` and that version (`v1.2.0`), with `PR-Demo-Viewer-Setup.exe`
   and `PR-Demo-Viewer.zip` attached under those names. The installed programs look for them there.

| Where | What |
| --- | --- |
| `app/` | The program (C#), the installer and the packaging |
| `Code/` | The engine (C++) |
| `Code/BF2/OpenPR/` | What the engine needs to play Project Reality's demos |

## Credits and licence

The engine is [OpenBF2](https://github.com/B2BF/OpenBF2), a reconstruction of the Battlefield 2
engine by B2BF and its contributors, with the changes in this repository's history. This is a
separate project and they do not support it; their introduction is in
[docs/openbf2.md](docs/openbf2.md).

[GPL-3.0](LICENSE), as OpenBF2 is. The third-party libraries in `Code/BF2/External` keep their own
licences, which the packages carry. No file of Project Reality or Battlefield 2 is distributed here.
The program's icon is based on Project Reality's.

Project Reality is made by the Project Reality team. Battlefield 2 is a trademark of Electronic Arts.
