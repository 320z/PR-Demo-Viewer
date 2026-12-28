#!/usr/bin/env bash
# Sets up everything the bundled Windows engine (BF2.exe) needs under Wine:
# a win64 prefix with the DirectX 9 + Visual C++ runtime DLLs (and DXVK), and the
# engine folder itself. The Avalonia UI runs natively, so no .NET Framework is
# needed in the prefix. Safe to re-run: anything already present is left alone.
# --check-only only reports what is missing (exit 0 = complete, 1 = incomplete).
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
CHECK_ONLY=0
if [ "${1:-}" = "--check-only" ]; then
    CHECK_ONLY=1
fi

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

SYSWOW64="$PRDV_WINEPREFIX/drive_c/windows/syswow64"
WINETRICKS_LOG="$PRDV_WINEPREFIX/winetricks.log"

# A DLL Wine ships itself counts as missing: only winetricks' native DLLs work for
# the engine. grep -a treats the PE as text, so this needs no binutils/strings.
is_native_dll() {
    [ -f "$1" ] || return 1
    ! LC_ALL=C grep -qaF "Wine builtin DLL" "$1"
}

has_verb() {
    [ -f "$WINETRICKS_LOG" ] && grep -qx "$1" "$WINETRICKS_LOG"
}

# The winetricks verbs still needed, one per line. A verb with its log entry and
# native DLLs in place is done, even on a second run.
missing_verbs() {
    if ! has_verb d3dx9 || ! is_native_dll "$SYSWOW64/d3dx9_24.dll" || ! is_native_dll "$SYSWOW64/d3dx9_25.dll"; then
        echo d3dx9
    fi
    if ! has_verb vcrun2022 || ! is_native_dll "$SYSWOW64/msvcp140.dll" || ! is_native_dll "$SYSWOW64/vcruntime140.dll"; then
        echo vcrun2022
    fi
    if [ "$SKIP_DXVK" != "1" ] && { ! has_verb dxvk || ! is_native_dll "$SYSWOW64/d3d9.dll"; }; then
        echo dxvk
    fi
    if ! has_verb win10; then
        grep -q '"ProductName"="Microsoft Windows 10"' "$PRDV_WINEPREFIX/system.reg" 2>/dev/null || echo win10
    fi
}

dll_status() {
    if [ ! -f "$SYSWOW64/$1" ]; then
        echo "missing (absent)"
    elif is_native_dll "$SYSWOW64/$1"; then
        echo "ok (native)"
    else
        echo "missing (Wine builtin)"
    fi
}

report_status() {
    echo "check: prefix $PRDV_WINEPREFIX"
    if [ -f "$PRDV_WINEPREFIX/system.reg" ]; then
        echo "check: prefix present"
    else
        echo "check: prefix MISSING"
    fi
    for dll in d3dx9_24.dll d3dx9_25.dll msvcp140.dll vcruntime140.dll d3d9.dll; do
        echo "check: $dll: $(dll_status "$dll")"
    done
    local missing
    missing="$(missing_verbs | tr '\n' ' ')"
    echo "check: verbs missing: ${missing:-none}"
    if [ -f "$PRDV_ENGINE_DIR/BF2.exe" ]; then
        echo "check: engine present: $PRDV_ENGINE_DIR/BF2.exe"
    else
        echo "check: engine MISSING: $PRDV_ENGINE_DIR/BF2.exe"
    fi
}

if [ ! -f "$PRDV_WINEPREFIX/system.reg" ]; then
    if [ "$CHECK_ONLY" = "1" ]; then
        report_status
        exit 1
    fi
    echo "Creating Wine prefix at $PRDV_WINEPREFIX"
    mkdir -p "$PRDV_WINEPREFIX"
    WINEARCH=win64 WINEPREFIX="$PRDV_WINEPREFIX" wineboot --init >/dev/null 2>&1
    WINEPREFIX="$PRDV_WINEPREFIX" wineserver -w
fi

if [ "$CHECK_ONLY" = "1" ]; then
    report_status
    if [ -z "$(missing_verbs)" ] && [ -f "$PRDV_ENGINE_DIR/BF2.exe" ]; then
        exit 0
    fi
    exit 1
fi

MISSING_VERBS="$(missing_verbs | tr '\n' ' ')"
if [ -n "$MISSING_VERBS" ]; then
    echo "Installing missing Wine components: $MISSING_VERBS"
    echo "(This downloads a few hundred MB and can take a few minutes.)"
    case " $MISSING_VERBS " in
        *" dxvk "*)
            HAVE_VULKAN=0
            ls /usr/share/vulkan/icd.d/*.json >/dev/null 2>&1 && HAVE_VULKAN=1
            if [ "$HAVE_VULKAN" = "0" ] && command -v vulkaninfo >/dev/null 2>&1; then
                vulkaninfo --summary 2>/dev/null | grep -qi 'deviceName' && HAVE_VULKAN=1
            fi
            if [ "$HAVE_VULKAN" = "0" ]; then
                echo "note: no Vulkan driver (ICD) found; DXVK needs one at runtime." >&2
                echo "      Install your GPU's Vulkan driver, or re-run with SKIP_DXVK=1 to skip DXVK." >&2
            fi
            ;;
    esac
    mapfile -t WINETRICKS_ARGS < <(missing_verbs)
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
    ZIP_PATH="$TMPDIR_SETUP/PR-Demo-Viewer.zip"
    # GitHub's latest/download redirect needs no API call (no rate limit, no JSON
    # parsing); the anchored API extraction below is only the fallback.
    if ! curl -fsSL -o "$ZIP_PATH" \
        "https://github.com/samussd/PR-Demo-Viewer/releases/latest/download/PR-Demo-Viewer.zip" 2>/dev/null; then
        echo "note: direct download failed; falling back to the API asset URL" >&2
        ZIP_URL="$(curl -fsSL -H 'User-Agent: PRDemoViewer-setup' \
            https://api.github.com/repos/samussd/PR-Demo-Viewer/releases/latest \
            | grep -oE '"browser_download_url"[[:space:]]*:[[:space:]]*"[^"]*PR-Demo-Viewer\.zip"' \
            | head -n 1 | sed -E 's/.*"([^"]+)"$/\1/')"
        if [ -z "$ZIP_URL" ]; then
            echo "error: could not find the PR-Demo-Viewer.zip release asset" >&2
            exit 1
        fi
        curl -fsSL -o "$ZIP_PATH" "$ZIP_URL"
    fi
    # Validate before unzip: non-empty, PK magic, and a readable central directory.
    ZIP_MAGIC="$(head -c 2 "$ZIP_PATH" 2>/dev/null || true)"
    if [ ! -s "$ZIP_PATH" ] || [ "$ZIP_MAGIC" != "PK" ] || ! unzip -tq "$ZIP_PATH" >/dev/null 2>&1; then
        echo "error: downloaded file is not a valid zip: $ZIP_PATH ($(stat -c%s "$ZIP_PATH" 2>/dev/null || echo 0) bytes)" >&2
        echo "first bytes: $(head -c 200 "$ZIP_PATH" 2>/dev/null | LC_ALL=C tr -cd '\11\12\15\40-\176')" >&2
        exit 1
    fi
    mkdir -p "$TMPDIR_SETUP/extracted" "$PRDV_ENGINE_DIR"
    unzip -q "$ZIP_PATH" "PR Demo Viewer/engine/*" -d "$TMPDIR_SETUP/extracted"
    cp -a "$TMPDIR_SETUP/extracted/PR Demo Viewer/engine/." "$PRDV_ENGINE_DIR/"
    find "$TMPDIR_SETUP" -type f -delete
    find "$TMPDIR_SETUP" -depth -type d -exec rmdir {} + 2>/dev/null || true
fi

# Verify before declaring success (same strict check as --check-only).
FAILED=0
STILL_MISSING="$(missing_verbs | tr '\n' ' ')"
if [ -n "$STILL_MISSING" ]; then
    echo "error: still missing Wine components: $STILL_MISSING" >&2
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
