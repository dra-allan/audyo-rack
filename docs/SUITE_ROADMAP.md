# DRENCH suite expansion: handoff

Goal: make DRENCH the only plugin needed on a channel or bus (drums, kick,
snare, instruments, buses). Add six modules, then source presets and 10+ slots.

Nothing in `Source/Drench/Suite/` is compiled yet. All files are inert until
wired in.

## Files

- `Source/Drench/Suite/DrenchParameters.suite.inc`: 56 new host parameters
  (paste into `buildParameters()`), plus the new module IDs.
- `Source/Drench/Suite/SuiteParams.h`: param structs for the six modules.
- `Source/Drench/Suite/DrenchEq.h`: `EqModule`, written, untested.
- `Source/Drench/Suite/DrenchComp.h`: `CompModule`, written, untested.
- `Source/Drench/Suite/DrenchGate.h`: `GateModule`, written, untested.
- `Source/Drench/Suite/DrenchTransient.h`: `TransientModule`, written, untested.
- `Source/Drench/Suite/DrenchInput.h`: `InputModule`, written, untested.
- `Source/Drench/Suite/DrenchDeEsser.h`: `DeEsserModule`, written, untested.

Still to write: the HTML module definitions for all six modules.

Suggested chain order for a channel strip: input, gate, eq, comp, de-esser,
transient, then the existing creative modules, then output last.

## Order of work

1. Fix the UI echo bug: a knob drag emits a param, the host echoes it back via
   `parameterChanged`, and JS applies it mid-drag. Skip the echo for any param
   with an open gesture.
2. Latency compensation. The output limiter has 1.5 ms of lookahead and
   `setLatencySamples` is never called, so the dry path used by master mix and
   master bypass is misaligned. Delay the dry path by the reported latency,
   report it from `prepareToPlay`, and update the bypass tests in
   `Tests/DrenchTests.cpp` and `Scripts/vst3-probe.cpp`, which currently assert
   output equals input. Do this before any lookahead gate or compressor.
3. Wire in EQ and compressor, then gate, transient, input, de-esser.
4. Source presets (kick, snare, bass, vocal, drum bus, mix bus), then 10+ slots.

## Wiring checklist (per module)

- Append the parameters to `buildParameters()`. Append only: manifest order is
  the host parameter index, so never reorder the existing 63.
- Add the id to `moduleIds()` after the existing 11 (indices 11..16).
- Add the struct to `DrenchParamState`, fill it in `buildParameterState()`.
- Engine: add the member, `prepare`/`reset` calls, and a `case` in
  `processModule`.
- Bump the hardcoded `63` in `PluginProcessor.h` (`parameterPointers`) and
  `rawValueFor`, and `std::array<int, 11>` in `DrenchEngine.h` and `setOrder()`.
  Derive both from the manifest instead of hardcoding.
- HTML: the `MODULES` keys must equal the module ids, because the bridge builds
  param ids as `${modId}.${key}`.
- Tests: add a case per module to `Tests/DrenchTests.cpp`, and a mono case.

## Rules learned the hard way

- Mono buffers: never alias `right = left` and then write both channels. That
  applied gain twice in four modules (fixed in 4863db8). Loop over channels.
- No allocation, locks or string work on the audio thread. Cache parameter
  indices instead of looking them up by id each block.
- A disabled module must cost nothing; the engine already skips it.
- `ScopedNoDenormals` is already set in `processBlock`.
- The Mac `JUCE_WEB_BROWSER=1` build and `auval` have never been run.
