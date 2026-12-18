#!/usr/bin/env bash
# Sets up everything the bundled Windows engine (BF2.exe) needs under Wine:
# a win64 prefix with the DirectX 9 + Visual C++ runtime DLLs (and DXVK), and the
# engine folder itself. The Avalonia UI runs natively, so no .NET Framework is
# needed in the prefix. Safe to re-run: anything already present is left alone.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
export PRDV_WINEPREFIX="${PRDV_WINEPREFIX:-$DATA_HOME/PRDemoViewer/wine-engine}"
if [ -z "${PRDV_ENGINE_DIR:-}" ]; then
    if [ -d "$SCRIPT_DIR/engine" ]; then
        PRDV_ENGINE_DIR="$SCRIPT_DIR/engine"
    else
        PRDV_ENGINE_DIR="$DATA_HOME/PRDemoViewer/engine"
    fi
fi
export PRDV_ENGINE_DIR
SKIP_DXVK="${SKIP_DXVK:-0}"

missing_tools=""
for tool in wine winetricks curl unzip; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        missing_tools="$missing_tools $tool"
    fi
done
if [ -n "$missing_tools" ]; then
    echo "error: missing required tool(s):$missing_tools" >&2
    echo "Please install them with your distro's package manager, for example:" >&2
    echo "  Fedora:        sudo dnf install wine winetricks curl unzip" >&2
    echo "  Debian/Ubuntu: sudo apt install wine winetricks curl unzip" >&2
    echo "  Arch:          sudo pacman -S wine winetricks curl unzip" >&2
    exit 1
fi

REQUIRED_DLLS="d3dx9_24.dll d3dx9_25.dll msvcp140.dll vcruntime140.dll"
SYSWOW64="$PRDV_WINEPREFIX/drive_c/windows/syswow64"

missing_dlls() {
    local dll
    for dll in $REQUIRED_DLLS; do
        [ -f "$SYSWOW64/$dll" ] || echo "$dll"
    done
}

if [ ! -f "$PRDV_WINEPREFIX/system.reg" ]; then
    echo "Creating Wine prefix at $PRDV_WINEPREFIX"
    mkdir -p "$PRDV_WINEPREFIX"
    WINEARCH=win64 WINEPREFIX="$PRDV_WINEPREFIX" wineboot --init >/dev/null 2>&1
    WINEPREFIX="$PRDV_WINEPREFIX" wineserver -w
fi

MISSING="$(missing_dlls)"
if [ -n "$MISSING" ]; then
    echo "Installing missing Wine components ($MISSING) with winetricks..."
    echo "(This downloads a few hundred MB and can take a few minutes.)"
    if [ "$SKIP_DXVK" != "1" ]; then
        HAVE_VULKAN=0
        ls /usr/share/vulkan/icd.d/*.json >/dev/null 2>&1 && HAVE_VULKAN=1
        if [ "$HAVE_VULKAN" = "0" ] && command -v vulkaninfo >/dev/null 2>&1; then
            vulkaninfo --summary 2>/dev/null | grep -qi 'deviceName' && HAVE_VULKAN=1
        fi
        if [ "$HAVE_VULKAN" = "0" ]; then
            echo "note: no Vulkan driver (ICD) found; DXVK needs one at runtime." >&2
            echo "      Install your GPU's Vulkan driver, or re-run with SKIP_DXVK=1 to skip DXVK." >&2
        fi
    fi
    WINETRICKS_ARGS=(d3dx9 vcrun2022)
    [ "$SKIP_DXVK" = "1" ] || WINETRICKS_ARGS+=(dxvk)
    WINETRICKS_ARGS+=(win10)
    WINEARCH=win64 WINEPREFIX="$PRDV_WINEPREFIX" winetricks -q "${WINETRICKS_ARGS[@]}"
    if [ "$SKIP_DXVK" = "1" ]; then
        echo "(SKIP_DXVK=1: dxvk not installed)"
    fi
    WINEPREFIX="$PRDV_WINEPREFIX" wineserver -w
else
    echo "Wine components already present in $SYSWOW64"
fi

if [ ! -f "$PRDV_ENGINE_DIR/BF2.exe" ]; then
    echo "Fetching the viewer engine into $PRDV_ENGINE_DIR"
    TMPDIR_SETUP="$(mktemp -d "${TMPDIR:-/tmp}/prdv-setup.XXXXXX")"
    ZIP_URL="$(curl -fsSL -H 'User-Agent: PRDemoViewer-setup' \
        https://api.github.com/repos/samussd/PR-Demo-Viewer/releases/latest \
        | grep 'browser_download_url' | grep 'PR-Demo-Viewer\.zip' | head -n 1 | cut -d'"' -f4)"
    if [ -z "$ZIP_URL" ]; then
        echo "error: could not find the PR-Demo-Viewer.zip release asset" >&2
        exit 1
    fi
    curl -fsSL -o "$TMPDIR_SETUP/PR-Demo-Viewer.zip" "$ZIP_URL"
    mkdir -p "$TMPDIR_SETUP/extracted" "$PRDV_ENGINE_DIR"
    unzip -q "$TMPDIR_SETUP/PR-Demo-Viewer.zip" "PR Demo Viewer/engine/*" -d "$TMPDIR_SETUP/extracted"
    cp -a "$TMPDIR_SETUP/extracted/PR Demo Viewer/engine/." "$PRDV_ENGINE_DIR/"
    find "$TMPDIR_SETUP" -type f -delete
    find "$TMPDIR_SETUP" -depth -type d -exec rmdir {} + 2>/dev/null || true
fi

# Verify before declaring success.
FAILED=0
MISSING="$(missing_dlls)"
if [ -n "$MISSING" ]; then
    echo "error: still missing in $SYSWOW64: $MISSING" >&2
    FAILED=1
fi
if [ ! -f "$PRDV_ENGINE_DIR/BF2.exe" ]; then
    echo "error: $PRDV_ENGINE_DIR/BF2.exe not found" >&2
    FAILED=1
fi
if [ "$FAILED" != "0" ]; then
    exit 1
fi

echo "ok: Wine prefix   $PRDV_WINEPREFIX"
echo "ok: syswow64 DLLs d3dx9_24.dll d3dx9_25.dll msvcp140.dll vcruntime140.dll"
echo "ok: engine        $PRDV_ENGINE_DIR/BF2.exe"
echo "Setup complete. Launch with ./launch.sh"
