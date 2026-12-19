#!/usr/bin/env bash
# Builds Scripts/vst3-probe.cpp against JUCE's bundled VST3 SDK headers and
# runs it against the Linux VST3 build of DRENCH Audyo Rack.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
JUCE_DIR="${JUCE_DIR:-$ROOT/build/_deps/juce-src}"
PLUGIN="${1:-$ROOT/build/AudyoRack_artefacts/Release/VST3/DRENCH Audyo Rack.vst3/Contents/$(uname -m)-linux/DRENCH Audyo Rack.so}"

if [[ "$(uname -s)" != "Linux" ]]; then
  echo "The VST3 probe uses dlopen against the Linux .so and only runs on Linux." >&2
  exit 2
fi

SDK="$JUCE_DIR/modules/juce_audio_processors/format_types/VST3_SDK"

if [[ ! -f "$PLUGIN" ]]; then
  echo "Plugin not found: $PLUGIN" >&2
  echo "Build the AudyoRack_VST3 target first." >&2
  exit 1
fi

if [[ ! -d "$SDK" ]]; then
  echo "JUCE source not found at: $JUCE_DIR" >&2
  echo "Set JUCE_DIR to a JUCE 8.0.9 checkout if it was not fetched under build/_deps." >&2
  exit 1
fi

PROBE_BIN="$(mktemp /tmp/audyo-vst3-probe.XXXXXX)"
trap 'rm -f "$PROBE_BIN"' EXIT

g++ -std=c++17 -O0 -I"$SDK" "$ROOT/Scripts/vst3-probe.cpp" \
  "$SDK/public.sdk/source/vst/vstinitiids.cpp" \
  "$SDK/pluginterfaces/base/coreiids.cpp" \
  "$SDK/pluginterfaces/base/funknown.cpp" \
  -o "$PROBE_BIN" -ldl

"$PROBE_BIN" "$PLUGIN"
