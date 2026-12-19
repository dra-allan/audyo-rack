// =============================================================================
// DRENCH suite expansion: parameter manifest additions (56 new parameters)
// =============================================================================
// NOT compiled. Paste the block below inside buildParameters() in
// Source/Drench/DrenchParameters.cpp, AFTER the last existing parameter and
// before the final return. Manifest order = host parameter index, so only ever
// append: the original 63 keep their indices and saved projects stay valid.
//
// Helpers (already defined in buildParameters()):
//   addFloat  (id, label, unit, min, max, default, logarithmic, decimals)
//   addBool   (id, label, default)
//   addChoice (id, label, unit, { numberChoice / textChoice ... }, defaultIndex)
//
// Counts: input 5, eq 24, comp 10, gate 7, transient 3, deEsser 7 = 56.
// Total after the suite block: 63 + 56 = 119. Target controls for tone and the
// suite dynamics/EQ modules are appended after the original Magnitude/Targets
// block in DrenchParameters.cpp, keeping every existing host index stable.
// =============================================================================

    // INPUT (channel strip front end)
    addBool  ("input.enabled",  "Input Active", true);
    addFloat ("input.gain",     "GAIN",     "dB",  -24.0f, 24.0f, 0.0f, false, 1);
    addBool  ("input.polarity", "POLARITY", false);                  // true = inverted
    addFloat ("input.pan",      "PAN",      "L/R", -100.0f, 100.0f, 0.0f, false, 0);
    addBool  ("input.mono",     "MONO",     false);

    // EQ: fixed 6 bands, HP / LOW SHELF / BELL 1 / BELL 2 / HIGH SHELF / LP.
    // All gains default to 0 dB, so an enabled band is transparent until moved.
    addBool  ("eq.enabled", "EQ Active", true);
    addFloat ("eq.outGain", "OUTPUT", "dB", -12.0f, 12.0f, 0.0f, false, 1);

    addBool  ("eq.hpOn",   "HP ON",     false);
    addFloat ("eq.hpFreq", "HP FREQ",   "Hz", 20.0f, 1000.0f, 30.0f, true, 0);
    addChoice("eq.hpSlope","HP SLOPE",  "dB/oct",
              { numberChoice (12.0, "12dB"), numberChoice (24.0, "24dB"),
                numberChoice (36.0, "36dB"), numberChoice (48.0, "48dB") }, 0);

    addBool  ("eq.lsOn",   "LS ON",     true);
    addFloat ("eq.lsFreq", "LS FREQ",   "Hz", 20.0f, 1000.0f, 100.0f, true, 0);
    addFloat ("eq.lsGain", "LS GAIN",   "dB", -18.0f, 18.0f, 0.0f, false, 1);
    addFloat ("eq.lsQ",    "LS Q",      "",   0.3f, 2.0f, 0.71f, false, 2);

    addBool  ("eq.b1On",   "BELL 1 ON",   true);
    addFloat ("eq.b1Freq", "BELL 1 FREQ", "Hz", 40.0f, 8000.0f, 400.0f, true, 0);
    addFloat ("eq.b1Gain", "BELL 1 GAIN", "dB", -18.0f, 18.0f, 0.0f, false, 1);
    addFloat ("eq.b1Q",    "BELL 1 Q",    "",   0.1f, 10.0f, 1.0f, true, 2);

    addBool  ("eq.b2On",   "BELL 2 ON",   true);
    addFloat ("eq.b2Freq", "BELL 2 FREQ", "Hz", 200.0f, 16000.0f, 3000.0f, true, 0);
    addFloat ("eq.b2Gain", "BELL 2 GAIN", "dB", -18.0f, 18.0f, 0.0f, false, 1);
    addFloat ("eq.b2Q",    "BELL 2 Q",    "",   0.1f, 10.0f, 1.0f, true, 2);

    addBool  ("eq.hsOn",   "HS ON",     true);
    addFloat ("eq.hsFreq", "HS FREQ",   "Hz", 1000.0f, 20000.0f, 8000.0f, true, 0);
    addFloat ("eq.hsGain", "HS GAIN",   "dB", -18.0f, 18.0f, 0.0f, false, 1);
    addFloat ("eq.hsQ",    "HS Q",      "",   0.3f, 2.0f, 0.71f, false, 2);

    addBool  ("eq.lpOn",   "LP ON",     false);
    addFloat ("eq.lpFreq", "LP FREQ",   "Hz", 1000.0f, 20000.0f, 18000.0f, true, 0);
    addChoice("eq.lpSlope","LP SLOPE",  "dB/oct",
              { numberChoice (12.0, "12dB"), numberChoice (24.0, "24dB"),
                numberChoice (36.0, "36dB"), numberChoice (48.0, "48dB") }, 0);

    // COMPRESSOR
    addBool  ("comp.enabled", "Comp Active", true);
    addFloat ("comp.thresh",  "THRESH",   "dB", -60.0f, 0.0f, -18.0f, false, 1);
    addFloat ("comp.ratio",   "RATIO",    ":1", 1.0f, 20.0f, 4.0f, true, 1);
    addFloat ("comp.attack",  "ATTACK",   "ms", 0.1f, 100.0f, 10.0f, true, 1);
    addFloat ("comp.release", "RELEASE",  "ms", 5.0f, 2000.0f, 120.0f, true, 0);
    addFloat ("comp.knee",    "KNEE",     "dB", 0.0f, 24.0f, 6.0f, false, 1);
    addFloat ("comp.scHpf",   "SC HPF",   "Hz", 20.0f, 500.0f, 20.0f, true, 0);   // 20 Hz = effectively off
    addFloat ("comp.mix",     "MIX",      "%",  0.0f, 100.0f, 100.0f, false, 0);  // <100 = parallel
    addChoice("comp.detect",  "DETECT",   "",
              { textChoice ("PEAK", "PEAK"), textChoice ("RMS", "RMS") }, 0);
    addFloat ("comp.makeup",  "MAKEUP",   "dB", -12.0f, 24.0f, 0.0f, false, 1);

    // GATE / EXPANDER
    addBool  ("gate.enabled", "Gate Active", true);
    addFloat ("gate.thresh",  "THRESH",  "dB", -80.0f, 0.0f, -45.0f, false, 1);
    addFloat ("gate.range",   "RANGE",   "dB", -80.0f, 0.0f, -60.0f, false, 1);   // attenuation when closed
    addFloat ("gate.attack",  "ATTACK",  "ms", 0.05f, 50.0f, 0.5f, true, 2);
    addFloat ("gate.hold",    "HOLD",    "ms", 0.0f, 500.0f, 50.0f, false, 0);
    addFloat ("gate.release", "RELEASE", "ms", 5.0f, 2000.0f, 150.0f, true, 0);
    addFloat ("gate.scHpf",   "SC HPF",  "Hz", 20.0f, 2000.0f, 20.0f, true, 0);

    // TRANSIENT SHAPER
    addBool  ("transient.enabled", "Transient Active", true);
    addFloat ("transient.attack",  "ATTACK",  "%", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("transient.sustain", "SUSTAIN", "%", -100.0f, 100.0f, 0.0f, false, 0);

    // DE-ESSER
    addBool  ("deEsser.enabled", "De-Esser Active", true);
    addFloat ("deEsser.thresh",  "THRESH",  "dB", -60.0f, 0.0f, -30.0f, false, 1);
    addFloat ("deEsser.freq",    "FREQ",    "Hz", 2000.0f, 12000.0f, 6500.0f, true, 0);
    addFloat ("deEsser.ratio",   "RATIO",   ":1", 1.0f, 10.0f, 4.0f, false, 1);
    addFloat ("deEsser.attack",  "ATTACK",  "ms", 0.1f, 20.0f, 1.0f, true, 1);
    addFloat ("deEsser.release", "RELEASE", "ms", 5.0f, 500.0f, 60.0f, true, 0);
    addFloat ("deEsser.mix",     "MIX",     "%",  0.0f, 100.0f, 100.0f, false, 0);

// =============================================================================
// moduleIds(): append, keeping indices 0..10 unchanged
// =============================================================================
//   "tone","movement","space","width","underwater","output",
//   "tapeDrive","glueComp","pump","lofiDrift","autoPan",
//   "input","eq","comp","gate","transient","deEsser"      // indices 11..16
//
// The JS module keys in the HTML MODULES table must equal these ids, because
// the bridge builds param ids as `${modId}.${key}`.
