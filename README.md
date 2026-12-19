# DRENCH Audyo Rack

DRENCH is the **Audyo Machine** virtual mix rack: a JUCE 8 audio effect with a browser-rendered rack UI, eleven processing modules, and a 63-parameter host layout that stays in sync with the rack.

Formats: **VST3** and **AU** (macOS). Stereo and mono insert effect.

## Modules

| Module | What it does |
|---|---|
| **TONE** | Low-cut, high-cut and tilt EQ with 12/24/36 dB slopes |
| **MOVEMENT** | Multi-voice BBD-style chorus with stereo spread |
| **SPACE** | Tempo-synced stereo delay plus FDN reverb (HALL/PLATE/ROOM/SHIMMER/SPRING) |
| **WIDTH** | Mid/side width, mono-maker, balance and pan |
| **UNDERWATER** | Host-synced low-pass sweep with resonance and drive |
| **OUTPUT** | Trim, soft-clip/limiter ceiling, wet/dry, mono check, momentary/short-term LUFS |
| **TAPE DRIVE** | Tape saturation, tone tilt and 7.5/15/30 IPS speed character |
| **GLUE COMP** | VCA/FET-style bus compressor |
| **PUMP** | Tempo-synced sidechain-style ducking |
| **LO-FI DRIFT** | Bit crush, wobble, noise and low-pass |
| **AUTO-PAN** | Tempo-synced stereo autopan with smoothness |

## UI

`Resources/DrenchVMR.final.html` is embedded into the binary as `AudyoRackAssets` and served to `juce::WebBrowserComponent` by a resource provider. On macOS (`JUCE_WEB_BROWSER=1`) the editor is the full HTML rack; JS and C++ communicate through JUCE's native integration events:

- JS → C++: `drenchReady`, `drenchParamBegin`, `drenchParam`, `drenchParamEnd`, `drenchUiState`
- C++ → JS: `DrenchBridge.setParameterById`, `setAllParameters`, `setUiState`, `setMeterData`, `setHostTransport`

On Linux/headless builds (`JUCE_WEB_BROWSER=0`) the processor still loads and processes audio, and `createEditor()` returns JUCE's generic parameter editor for tests and probes.

## Plugin state

State is saved as a `DRENCH_STATE` wrapper containing the APVTS `PARAMETERS` tree and the `uiState` JSON (rack order, snapshots, user presets). Older `AUDYORACK` V1 state is migrated on load where possible.

## Building

Requirements: CMake 3.22+, a C++20 compiler and git. JUCE 8.0.9 is fetched on first configure.

macOS (VST3 + AU + WebView editor):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target AudyoRack_VST3 AudyoRack_AU AudyoRackTests -j
```

Linux (VST3 + headless editor + tests):

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAUDYO_COPY_PLUGIN=OFF
cmake --build build --target AudyoRack_VST3 AudyoRackTests -j
```

Options:

- `AUDYO_COPY_PLUGIN` (default ON) — copy the plugin into the system plugin folder after build.
- `AUDYO_BUILD_TESTS` (default ON) — build the `AudyoRackTests` console runner.
- `AUDYO_LOW_MEMORY_BUILD` (default OFF) — use `-O1` for constrained machines.

To use a local JUCE checkout: add `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE`.

## Tests

```sh
./build/AudyoRackTests_artefacts/Release/AudyoRackTests
```

The suite covers the 63-parameter manifest/APVTS mapping, UI raw-value round trips, bypass, each DSP module's key behaviour, gain reduction/limiting, and state/order round-trip.

Linux VST3 end-to-end probe:

```sh
JUCE_DIR=/path/to/JUCE ./Scripts/run-vst3-probe.sh
```

It loads the built `.so` with `dlopen`, restores DRENCH state through `IComponent::setState`, and checks pass-through, TONE, SPACE, MOVEMENT, UNDERWATER, OUTPUT limiter and GLUE COMP through a real VST3 process context.

## macOS `auval`

`auval` only runs on macOS. After building there:

```sh
./Scripts/run-auval.sh
```

Plugin identity: type `aufx`, subtype `Audr`, manufacturer `Audm`, bundle id `com.audyomachine.audyorack`. A Linux test pass does not substitute for `auval`; record the real macOS output when validating a release.

## Layout

```
Resources/           Embedded DRENCH HTML editor
Source/Drench/       Parameter manifest, DSP primitives/modules, rack engine
Source/Plugin*.cpp   JUCE processor and WebView editor
Tests/DrenchTests.cpp  Console test runner
Scripts/             macOS auval helper and Linux VST3 probe
```
