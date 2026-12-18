#!/usr/bin/env bash
# Launches the Linux (Avalonia) viewer. Finds the binary beside this script
# (published bundle) or in the build output (repo checkout), defaults the
# PRDV_* paths, scrubs case-duplicate proxy variables, and execs it.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BIN=""
for cand in "$SCRIPT_DIR/PRDemoViewer.Linux" "$SCRIPT_DIR/bin/Release/net8.0/PRDemoViewer.Linux"; do
    if [ -x "$cand" ]; then
        BIN="$cand"
        break
    fi
done
if [ -z "$BIN" ]; then
    echo "error: PRDemoViewer.Linux not found beside launch.sh or in bin/Release/net8.0/" >&2
    echo "Build it after sourcing your .NET 8 SDK environment:" >&2
    echo "  dotnet publish -c Release -r linux-x64 --self-contained true -o . " >&2
    exit 1
fi

DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
export PRDV_WINEPREFIX="${PRDV_WINEPREFIX:-$DATA_HOME/PRDemoViewer/wine-engine}"
if [ -z "${PRDV_ENGINE_DIR:-}" ]; then
    if [ -d "$SCRIPT_DIR/engine" ]; then
        export PRDV_ENGINE_DIR="$SCRIPT_DIR/engine"
    else
        export PRDV_ENGINE_DIR="$DATA_HOME/PRDemoViewer/engine"
    fi
fi
export PRDV_DATA_DIR="${PRDV_DATA_DIR:-$DATA_HOME/PRDemoViewer}"

# Friendly preflight: the app itself still starts, but Watch will fail without these.
if [ ! -f "$PRDV_WINEPREFIX/system.reg" ]; then
    echo "warning: Wine prefix not found at $PRDV_WINEPREFIX" >&2
    echo "         Run ./setup-engine.sh first to create it." >&2
fi
if [ ! -f "$PRDV_ENGINE_DIR/BF2.exe" ]; then
    echo "warning: engine not found at $PRDV_ENGINE_DIR/BF2.exe" >&2
    echo "         Run ./setup-engine.sh first to fetch it." >&2
fi

# A Linux parent can pass both NO_PROXY and no_proxy; Windows-style case-insensitive
# environment handling (and .NET Framework in the old build) chokes on the duplicate.
unset NO_PROXY HTTP_PROXY HTTPS_PROXY FTP_PROXY ALL_PROXY

exec "$BIN" "$@"
