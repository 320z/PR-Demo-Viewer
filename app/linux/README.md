# PR Demo Viewer — Linux port

Watch the [Project Reality: BF2](https://www.realitymod.com/) demos you have already
recorded — and rounds still being played on servers that broadcast them (tab **Live**) —
on Linux, without opening the game itself. This is the v1.1.0 port: same demos, live
rounds and problem-report flow as the Windows build.

The viewer window is a native Avalonia app. The game engine (`BF2.exe`) is still the
Windows build, run under Wine — it is the only Windows piece left, and it needs no
.NET in its Wine prefix.

Created by samu · Linux port by 320z (GPL-3.0). This port is GPL-3.0 too, like
the engine.

## Requirements

- 64-bit Wine and Winetricks (`wine`, `winetricks`, plus `curl` and `unzip` for setup —
  Fedora: `dnf`, Debian/Ubuntu: `apt`, Arch: `pacman`)
- Vulkan drivers are recommended: DXVK makes the DirectX 9 engine fast and correct.
  Without Vulkan, run `./setup-engine.sh` with `SKIP_DXVK=1` and Wine's own D3D9 is used.
- A Project Reality: BF2 installation (read-only; the viewer never changes it)
- If you build from source instead of using a published bundle: the .NET 8 SDK

No .NET runtime is needed for the published self-contained bundle.

## Quick start

Download and extract the release tarball (`<version>` is the release version), then:

```sh
tar -xzf PR-Demo-Viewer-Linux-<version>-linux-x64.tar.gz
cd PR-Demo-Viewer-Linux-<version>-linux-x64
./setup-engine.sh    # once: Wine prefix (d3dx9, VC++ runtime, DXVK) + engine folder
./launch.sh          # the viewer
```

Or build directly from source instead (needs the .NET 8 SDK; see
[Building from source](#building-from-source) below), copy `setup-engine.sh`,
`launch.sh` and this README next to the published binary, then run
`./setup-engine.sh` and `./launch.sh`.

Pick a demo and click **Watch**. The first time, point the viewer at your Project
Reality folder (**Settings → Choose Project Reality folder**); it is remembered in
`settings.txt` in the data dir. If the folder picker is awkward, set `PRDV_PR_FOLDER`
(see below) — `Z:\…` Wine paths in an existing `settings.txt` also work.

## Environment variables

| Variable | Default | What it is |
|---|---|---|
| `PRDV_WINEPREFIX` | `~/.local/share/PRDemoViewer/wine-engine` | Prefix the engine runs in |
| `PRDV_ENGINE_DIR` | `./engine` beside the app, else `~/.local/share/PRDemoViewer/engine` | Folder holding `BF2.exe` |
| `PRDV_DATA_DIR` | `~/.local/share/PRDemoViewer` | Settings, `keys.txt`, `durations.txt`, logs (`--data` also works) |
| `PRDV_PR_FOLDER` | — (or the folder picker) | Your Project Reality: BF2 install (Linux path) |
| `SKIP_DXVK=1` | off | `setup-engine.sh`: skip DXVK (no Vulkan) |

All of them can be preset in the environment; `launch.sh` only fills in defaults.

## Why no .NET Framework in Wine any more?

The upstream viewer is a .NET Framework 4.7.2 WPF app, so its Wine prefix needs
.NET Framework installed (about 4.6 GB on disk here, and fiddly). The Linux UI is
native Avalonia on .NET 8, so the engine prefix only carries what `BF2.exe` itself
needs — DirectX 9, the VC++ runtime and DXVK — about **1.7 GB**, and installs in
minutes. The engine is launched with the same `OPENBF2_*` variables and `Z:\` paths
the Windows build uses, so behaviour (keys, profiles, demo playback) is identical.

## Logs and problem reports

In the data dir (`PRDV_DATA_DIR`, default `~/.local/share/PRDemoViewer`):

- `engine.log` — the engine's own log (first line names viewer/PR/demo versions)
- `RendDX9Rebuilt.log`, `SwiffPlayerRebuilt.log` — engine component logs
- `settings.txt`, `keys.txt`, `durations.txt` — viewer settings, shortcuts, demo lengths
- `reports/` — one problem-report zip per demo when it closes (the last five crashes
  and the last five ordinary sessions are kept), each with its logs, the crash file if
  there is one, the graphics settings and a computer/demo summary. After a crash a
  window names the file to send. Nothing is sent anywhere.

**Settings → Open problem reports** opens the reports folder.

## Building from source

```sh
dotnet publish app/linux/PRDemoViewer.Linux.csproj -c Release -r linux-x64 --self-contained true -o <out-dir>
```

Then copy `setup-engine.sh`, `launch.sh` and this README next to the published
binary, and run `./setup-engine.sh` once, then `./launch.sh`. `Code/` is untouched
by this port; `app/src/Game.cs` includes the case-duplicate env-var fix for
running under Wine (Issue #3), and portable upstream files (`Demo.cs`,
`Durations.cs`, `Live.cs`, `Profile.cs`, `Texts.cs`, `Update.cs`) are linked
directly into the Linux project. `Reports.cs` is a native Linux port of the
upstream file (same zip layout and retention; the computer summary comes from
`/proc` and `lspci`, and the folder opens with `xdg-open`).
