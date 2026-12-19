#!/usr/bin/env bash
# Builds DRENCH Audyo Rack for macOS, runs the tests, installs the AU and VST3
# bundles into the user plugin folders and runs Apple's auval on the AU.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build-macos"

if [[ "$(uname -s)" != "Darwin" ]]; then
  echo "This script builds the macOS AU and runs auval, so it only works on macOS." >&2
  exit 2
fi

cmake -S "$ROOT" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DAUDYO_COPY_PLUGIN=OFF
cmake --build "$BUILD" --config Release --target AudyoRack_AU AudyoRack_VST3 AudyoRackTests -j

"$BUILD/AudyoRackTests_artefacts/Release/AudyoRackTests"

COMPONENTS="$HOME/Library/Audio/Plug-Ins/Components"
VST3="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$COMPONENTS" "$VST3"
cp -R "$BUILD/AudyoRack_artefacts/Release/AU/DRENCH Audyo Rack.component" "$COMPONENTS/"
cp -R "$BUILD/AudyoRack_artefacts/Release/VST3/DRENCH Audyo Rack.vst3" "$VST3/"

# Force the audio component registrar to notice the freshly installed AU.
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 1

echo "Running auval -v aufx Audr Audm"
auval -v aufx Audr Audm
