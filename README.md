# PR Demo Viewer

Watch the [Project Reality: BF2](https://www.realitymod.com/) demos you have already recorded, on
Windows, without opening the game itself.

- Opens any `.bf2demo` recorded by the PR client, with the list of your demos, their maps and dates.
- Seek anywhere on a progress bar that marks captures, vehicles lost, deaths and kills.
- 0.25x to 8x speed, pause, -10 s / +10 s.
- Free, third-person and first-person cameras. The third-person one can lock to a vehicle or to a
  soldier's aim, so it stays on a wheel or on a weapon as they turn.
- Field of view slider, fog levels, the followed player's line of sight, and players shown through walls.
- English, Portuguese and Spanish.

It only plays demos: the game in it cannot join or host a server.

**Unofficial.** Not affiliated with the Project Reality team or with EA. You need your own Project
Reality installation: the program reads the maps and models from there and never changes it.

## Install

1. Download `PR-Demo-Viewer-Setup.exe` (installer, no administrator needed) or `PR-Demo-Viewer.zip`
   (extract it anywhere) from the releases page.
2. Open PR Demo Viewer, pick a demo and click **Watch**.

The program is not signed, so Windows may say it protected your PC: **More info > Run anyway**.

Windows 10 or 11 is needed, with the DirectX 9 and Visual C++ (x86) components that Project Reality
itself uses. If one is missing, the program says so and offers Microsoft's page.

What it writes (its settings, the logs and a cache) goes to `%LOCALAPPDATA%\PRDemoViewer`. To remove
everything, use **Settings > Uninstall** or Windows' own list of programs.

## Controls

| Input | Action |
| --- | --- |
| Q | Progress bar's buttons and demo controls |
| Space, Shift + Space | Next and previous player; from the free camera, the player you are looking at |
| Right mouse button | Next camera: free, third person, first person |
| Mouse, W/A/S/D, crouch/prone keys | Free camera: turn, fly, down and up (Shift is slow, sprint is fast) |
| Mouse, mouse wheel | Third person: angle and distance |
| E | Third person: lock the camera to the vehicle, the turret or the soldier's aim. W/S then move it up and down, A/D sideways |
| Map and scoreboard keys | As in the game |

[docs/demo-viewer.md](docs/demo-viewer.md) describes everything the viewer adds to the engine.

## Build

Visual Studio 2022 or newer with the C++ x86 tools, CMake, Ninja, Python 3, the .NET SDK and
[Inno Setup 7](https://jrsoftware.org/isinfo.php):

```bat
app\build_engine.cmd
python app\build_app.py
```

The folder, the zip and the installer come out in `app\out`.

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
