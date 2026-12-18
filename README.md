# Audyo Rack

A hardware-style effect rack by **Audyo Machine**, built with JUCE. Each vertical slot holds one of Audyo's own effect modules; modules can be added, removed, reordered, bypassed and blended dry/wet, and the whole rack is saved with the project and as reusable presets.

Formats: **VST3** and **AU** (macOS). The rack is an audio-only stereo/mono insert effect.

## Modules

| Module | Type id | What it does |
|---|---|---|
| **CUT** | `cut` | Multimode filter: LP/HP/BP at 12 or 24 dB, cutoff, resonance, pre-filter tanh drive (0–18 dB) |
| **SPACE** | `space` | Stereo reverb (Freeverb) with pre-delay (0–200 ms), tone low-pass and 35% default wet blend |
| **MOVE** | `move` | Stereo tremolo / auto-pan: rate, depth, shape (sine/triangle/square/saw), stereo phase spread |
| **UNDERWATER** | `underwater` | Host-tempo-synced low-pass sweep: note division, shape (triangle/down/up/sine), cutoff, depth in octaves, resonance |

UNDERWATER derives its sweep phase from the host PPQ position divided by the chosen note division, so every bar starts the same way; when the host reports no position it free-runs at the reported tempo (120 BPM fallback).

## Building

Requirements: CMake 3.22+, a C++20 compiler, and git. JUCE 8.0.9 is fetched automatically by CMake on the first configure.

macOS (builds VST3 + AU):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target AudyoRack_VST3 AudyoRack_AU AudyoRackTests -j
```

Linux (builds VST3 + the test runner):

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAUDYO_COPY_PLUGIN=OFF
cmake --build build --target AudyoRack_VST3 AudyoRackTests -j
```

Options:

- `AUDYO_COPY_PLUGIN` (default ON) — copy the built plugin into the system plugin folder after building.
- `AUDYO_BUILD_TESTS` (default ON) — build the console test runner `AudyoRackTests`.
- `AUDYO_LOW_MEMORY_BUILD` (default OFF) — use `-O1` instead of JUCE's default `-O3`. Useful on phones and other RAM-constrained machines; does not change behaviour.

To use a local JUCE checkout instead of downloading it, add `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE`.

## Tests

The engine and module tests are a plain console app with no audio hardware or display requirements:

```sh
./build/AudyoRackTests_artefacts/Release/AudyoRackTests
```

They cover pass-through, add/remove/reorder/bypass, dry/wet smoothing, state round-trip (ValueTree and XML), preset files, the processor state path, and each module's DSP behaviour (filter slopes, reverb tail/pre-delay/tone, auto-pan law, host-synced sweep phase).

### Linux VST3 probe

`Scripts/run-vst3-probe.sh` builds a tiny dlopen-based VST3 host against the VST3 SDK headers bundled with JUCE and runs it against the Linux build of the plugin. It checks factory/class registration, empty-rack pass-through, and state restore + processing for all four modules, including the UNDERWATER sweep driven by a real VST3 process context:

```sh
JUCE_DIR=/path/to/JUCE ./Scripts/run-vst3-probe.sh
```

If JUCE was fetched by CMake, `JUCE_DIR` defaults to `build/_deps/juce-src`.

## macOS validation with `auval`

`auval` is Apple's Audio Unit validator and only exists on macOS. After building on a Mac:

```sh
./Scripts/run-auval.sh
```

or run the steps manually:

```sh
cmake -S . -B build-macos -DCMAKE_BUILD_TYPE=Release -DAUDYO_COPY_PLUGIN=OFF
cmake --build build-macos --config Release --target AudyoRack_AU AudyoRack_VST3 AudyoRackTests -j
./build-macos/AudyoRackTests_artefacts/Release/AudyoRackTests

mkdir -p "$HOME/Library/Audio/Plug-Ins/Components" "$HOME/Library/Audio/Plug-Ins/VST3"
cp -R "build-macos/AudyoRack_artefacts/Release/AU/Audyo Rack.component" "$HOME/Library/Audio/Plug-Ins/Components/"
cp -R "build-macos/AudyoRack_artefacts/Release/VST3/Audyo Rack.vst3" "$HOME/Library/Audio/Plug-Ins/VST3/"
killall -9 AudioComponentRegistrar 2>/dev/null || true
auval -v aufx Audr Audm
```

Plugin identity: type `aufx`, subtype `Audr`, manufacturer `Audm`, bundle id `com.audyomachine.audyorack`.

Record the real `auval` output in the PR or release notes; a pass on Linux does **not** substitute for `auval`.

## Presets

Presets are XML files with the `.audyorack` extension, stored in:

```
<user Documents>/Audyo Machine/Audyo Rack/Presets
```

Set `AUDYO_RACK_PRESET_DIR` to override that folder. The rack state inside a project uses the same XML structure (`AUDYORACK` → `SLOT` → `PARAM`), with normalised parameter values stored alongside the plain values so future parameter range changes do not break older sessions. Unknown module types are skipped on restore.

## Project layout

```
Source/Rack/        Module base class and parameters, generic knob panel,
                    module registry, rack engine, preset manager
Source/Modules/     One .h/.cpp pair per module plus ModuleCatalog.cpp
Source/UI/          Look and feel, knobs, slot faceplate
Source/Plugin*.cpp  AudioProcessor and editor
Tests/EngineTests.cpp  Console test runner
Scripts/            macOS auval helper and Linux VST3 probe
```

## Adding a module

1. Subclass `audyo::Module` in `Source/Modules/`. Declare parameters in the constructor with `addParam ({ id, name, min, max, default, step, midPoint, unit, choices })`.
2. Implement `prepare()`, `reset()` and `process()`. Read parameters with `getParam(index).get()`; a generic knob panel is created automatically unless you override `createEditor()`.
3. Add the `.cpp` to `AUDYO_SOURCES` in `CMakeLists.txt`.
4. Register the type in `Source/Modules/ModuleCatalog.cpp` with `registry.registerType ({ TypeId, "DISPLAY NAME", "description", factory })`.
5. Add tests for the module in `Tests/EngineTests.cpp`.

No engine, host-state, preset or UI glue is required for a new module.
