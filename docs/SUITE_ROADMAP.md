# DRENCH suite expansion: status and handoff

Goal: make DRENCH the only plugin needed on a channel or bus (drums, kick,
snare, instruments, buses). Add six modules, then source presets and 10+ slots.

Status: all six suite modules are compiled and wired into the engine, parameter
manifest, processor state, tests, VST3 probe, and HTML rack UI. The host manifest
has 123 parameters after appending `master.magnitude` and Target controls for
Tape Drive, Glue Comp, and Space. Twelve factory presets now cover the original
creative rack plus kick, snare, bass, vocal, drum bus, and mix bus chains. The
original wiring notes below are kept as a reference checklist, not as the
current state.

Still open: a macOS AU/`auval` pass, Target/Magnitude for suite modules and
DB-30-style Focus filters/locks, then creative modules and technical polish. The
dry-path latency compensation described below is already implemented and
verified in the unit tests and VST3 probe.

## Files

- `Source/Drench/Suite/DrenchParameters.suite.inc`: 56 new host parameters
  (paste into `buildParameters()`), plus the new module IDs.
- `Source/Drench/Suite/SuiteParams.h`: param structs for the six modules.
- `Source/Drench/Suite/DrenchEq.h`: `EqModule`, wired and covered by tests/probe.
- `Source/Drench/Suite/DrenchComp.h`: `CompModule`, wired and covered by tests/probe.
- `Source/Drench/Suite/DrenchGate.h`: `GateModule`, wired and covered by tests/probe.
- `Source/Drench/Suite/DrenchTransient.h`: `TransientModule`, wired and covered by tests/probe.
- `Source/Drench/Suite/DrenchInput.h`: `InputModule`, wired and covered by tests/probe.
- `Source/Drench/Suite/DrenchDeEsser.h`: `DeEsserModule`, wired and covered by tests/probe.


Implemented afterward: Magnitude/Target (DB-30-inspired) in the engine and the
HTML UI for existing modules; see `Tests/DrenchTests.cpp`.

Suggested chain order for a channel strip: input, gate, eq, comp, de-esser,
transient, then the existing creative modules, then output last.

## Order of work

1. [done] Fix the UI echo bug: a knob drag emits a param, the host echoes it
   back via `parameterChanged`, and JS applies it mid-drag. Skip the echo for
   any param with an open gesture.
2. [done] Latency compensation. The output limiter has 1.5 ms of lookahead;
   delay the dry path by the reported latency, report it from `prepareToPlay`,
   and update bypass tests. Verified in `Tests/DrenchTests.cpp` and
   `Scripts/vst3-probe.cpp`.
3. [done] Wire in EQ and compressor, then gate, transient, input, de-esser.
4. [done] HTML module definitions for all six suite modules, twelve source
   presets, and 11 rack slots.
5. [done] Extended Target/Magnitude to tone, EQ, comp, gate, transient,
   and de-esser modules (host params, engine routing, UI target sliders, ghost
   rings, and test coverage).
6. [open] DB-30-style Focus filters (per-module frequency range control),
   parameter lock/randomize, and module reorder rules (fixed Boom/Shack ends,
   draggable middle modules).
7. [open] Creative modules (Boom/Shack low end, Saturate, More top end, master
   section) and technical polish (macOS AU/`auval`, oversampling, lookahead
   latency reporting for future modules).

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
