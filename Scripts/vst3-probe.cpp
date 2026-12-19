// Minimal Linux VST3 host probe for DRENCH Audyo Rack.
//
// Loads the built VST3 shared object with dlopen, checks the factory and class
// registration, restores DRENCH state chunks through the VST3 IComponent, then
// drives the plugin through setupProcessing/setActive/process to verify:
//   - bypass pass-through after reported latency
//   - TONE low-cut
//   - SPACE tail
//   - MOVEMENT stereo modulation
//   - UNDERWATER host-synced open/closed sweep
//   - OUTPUT limiter
//   - GLUE COMP gain reduction
//   - SUITE EQ and compressor
//
// Build and run with Scripts/run-vst3-probe.sh.

#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include <algorithm>
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/vsttypes.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

struct MemStream : public IBStream
{
    const std::vector<char>* data;
    int64 pos = 0;
    explicit MemStream (const std::vector<char>& d) : data (&d) {}
    tresult PLUGIN_API queryInterface (const TUID, void** obj) override { if (obj) *obj = nullptr; return kNoInterface; }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API read (void* buffer, int32 numBytes, int32* numBytesRead) override
    {
        const int avail = (int) data->size() - (int) pos;
        const int n = avail < numBytes ? (avail > 0 ? avail : 0) : (int) numBytes;
        if (n > 0) { std::memcpy (buffer, data->data() + pos, (size_t) n); pos += n; }
        if (numBytesRead) *numBytesRead = n;
        return kResultOk;
    }
    tresult PLUGIN_API write (void*, int32, int32* numBytesWritten) override { if (numBytesWritten) *numBytesWritten = 0; return kResultOk; }
    tresult PLUGIN_API seek (int64 p, int32 mode, int64* result) override
    {
        int64 np = mode == kIBSeekSet ? p : (mode == kIBSeekCur ? pos + p : (int64) data->size() + p);
        if (np < 0) np = 0;
        if (np > (int64) data->size()) np = (int64) data->size();
        pos = np;
        if (result) *result = pos;
        return kResultOk;
    }
    tresult PLUGIN_API tell (int64* p) override { if (p) *p = pos; return kResultOk; }
};

static std::string xmlEscape (const std::string& text)
{
    std::string out;
    for (char c : text)
    {
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (c == '"') out += "&quot;";
        else out.push_back (c);
    }
    return out;
}

static const char* kModuleIds[] = {
    "tone", "movement", "space", "width", "underwater", "output",
    "tapeDrive", "glueComp", "pump", "lofiDrift", "autoPan",
    "input", "eq", "comp", "gate", "transient", "deEsser",
    "rider"
};

static std::string stateXml (std::map<std::string, std::string> overrides)
{
    std::map<std::string, std::string> params;
    for (const auto* id : kModuleIds)
        params[std::string (id) + ".enabled"] = "0.0";
    params["master.bypass"] = "0.0";

    for (auto& [key, value] : overrides)
        params[key] = value;

    const std::string uiState =
        "{\"order\":[\"input\",\"gate\",\"tone\",\"eq\",\"comp\",\"deEsser\",\"transient\","
        "\"movement\",\"space\",\"width\",\"underwater\",\"output\","
        "\"tapeDrive\",\"glueComp\",\"pump\",\"lofiDrift\",\"autoPan\"],"
        "\"bpm\":120,\"presetIndex\":0,\"activeSlot\":\"A\","
        "\"snapshots\":{\"A\":null,\"B\":null},\"userPresets\":[]}";

    std::string xml = "<DRENCH_STATE version=\"2\" uiState=\"" + xmlEscape (uiState) + "\">";
    xml += "<PARAMETERS id=\"PARAMETERS\">";
    for (const auto& [key, value] : params)
        xml += "<PARAM id=\"" + xmlEscape (key) + "\" value=\"" + xmlEscape (value) + "\"/>";
    xml += "</PARAMETERS></DRENCH_STATE>";
    return xml;
}

static std::vector<char> wrapState (const std::string& xml)
{
    std::vector<char> out;
    auto push32 = [&out] (uint32_t v) { out.push_back ((char) (v & 0xff)); out.push_back ((char) ((v >> 8) & 0xff)); out.push_back ((char) ((v >> 16) & 0xff)); out.push_back ((char) ((v >> 24) & 0xff)); };
    push32 (0x21324356u);
    push32 ((uint32_t) xml.size() + 1);
    out.insert (out.end(), xml.begin(), xml.end());
    out.push_back (0);
    return out;
}

using FactoryFn = IPluginFactory* (PLUGIN_API*)();

struct Instance
{
    IPluginFactory* factory = nullptr;
    IComponent* component = nullptr;
    IAudioProcessor* audioProc = nullptr;
    bool ok = false;

    Instance (IPluginFactory* f, const std::string& xml) : factory (f)
    {
        if (factory->countClasses() < 1) return;
        PClassInfo ci {};
        for (int32 i = 0; i < factory->countClasses(); ++i)
        {
            if (factory->getClassInfo (i, &ci) == kResultOk && std::strcmp (ci.category, kVstAudioEffectClass) == 0) break;
            ci.category[0] = 0;
        }
        if (ci.category[0] == 0) return;
        FUnknown* unknown = nullptr;
        if (factory->createInstance (ci.cid, IComponent::iid, (void**) &unknown) != kResultOk || unknown == nullptr) return;
        component = (IComponent*) unknown;
        if (component->initialize (nullptr) != kResultOk) return;

        if (! xml.empty())
        {
            auto bytes = wrapState (xml);
            MemStream stream (bytes);
            if (component->setState (&stream) != kResultOk) { std::printf ("setState failed\n"); return; }
        }

        if (component->queryInterface (IAudioProcessor::iid, (void**) &audioProc) != kResultOk || audioProc == nullptr) return;

        ProcessSetup setup {};
        setup.processMode = kRealtime;
        setup.symbolicSampleSize = kSample32;
        setup.maxSamplesPerBlock = 512;
        setup.sampleRate = 48000.0;
        if (audioProc->setupProcessing (setup) != kResultOk) return;
        component->activateBus (kAudio, kInput, 0, true);
        component->activateBus (kAudio, kOutput, 0, true);
        if (component->setActive (true) != kResultOk) return;
        audioProc->setProcessing (true);
        ok = true;
    }

    ~Instance()
    {
        if (audioProc != nullptr) { audioProc->setProcessing (false); audioProc->release(); }
        if (component != nullptr) { component->setActive (false); component->terminate(); component->release(); }
    }

    bool process (const std::vector<float>& inL, const std::vector<float>& inR,
                  std::vector<float>& outL, std::vector<float>& outR,
                  double startPpq = 0.0, double tempo = 120.0)
    {
        const int total = (int) inL.size();
        outL.assign ((size_t) total, 0.0f);
        outR.assign ((size_t) total, 0.0f);
        float bl[512], br[512], ol[512], orr[512];
        for (int offset = 0; offset < total; offset += 512)
        {
            const int n = std::min (512, total - offset);
            for (int i = 0; i < n; ++i) { bl[i] = inL[(size_t) (offset + i)]; br[i] = inR[(size_t) (offset + i)]; }
            float* inPtrs[2] = { bl, br };
            float* outPtrs[2] = { ol, orr };
            AudioBusBuffers inBuf {}, outBuf {};
            inBuf.numChannels = 2; inBuf.channelBuffers32 = inPtrs;
            outBuf.numChannels = 2; outBuf.channelBuffers32 = outPtrs;

            ProcessContext pc {};
            pc.sampleRate = 48000.0;
            pc.tempo = tempo;
            pc.projectTimeMusic = startPpq + (double) offset * (tempo / 60.0) / 48000.0;
            pc.state = ProcessContext::kPlaying | ProcessContext::kTempoValid | ProcessContext::kProjectTimeMusicValid;

            ProcessData data {};
            data.processMode = kRealtime;
            data.symbolicSampleSize = kSample32;
            data.numSamples = n;
            data.numInputs = 1; data.numOutputs = 1;
            data.inputs = &inBuf; data.outputs = &outBuf;
            data.processContext = &pc;

            if (audioProc->process (data) != kResultOk) { std::printf ("process failed\n"); return false; }
            for (int i = 0; i < n; ++i) { outL[(size_t) (offset + i)] = ol[i]; outR[(size_t) (offset + i)] = orr[i]; }
        }
        return true;
    }
};

static double rms (const std::vector<float>& v, int start, int end)
{
    double s = 0.0; int n = 0;
    for (int i = start; i < end && i < (int) v.size(); ++i) { s += (double) v[(size_t) i] * v[(size_t) i]; ++n; }
    return n > 0 ? std::sqrt (s / n) : 0.0;
}

static std::vector<float> sine (int count, double frequency, float amplitude)
{
    std::vector<float> out ((size_t) count);
    for (int i = 0; i < count; ++i)
        out[(size_t) i] = amplitude * (float) std::sin (2.0 * 3.14159265358979 * frequency * i / 48000.0);
    return out;
}

int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    void* handle = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
    if (! handle) { std::printf ("dlopen failed: %s\n", dlerror()); return 1; }
    auto getFactory = (FactoryFn) dlsym (handle, "GetPluginFactory");
    if (! getFactory) { std::printf ("no GetPluginFactory\n"); return 1; }
    IPluginFactory* factory = getFactory();
    int failures = 0;
    auto check = [&failures] (bool cond, const char* what) { std::printf ("%s: %s\n", cond ? "PASS" : "FAIL", what); if (! cond) ++failures; };

    {
        Instance inst (factory, stateXml ({}));
        std::vector<float> inL (1024, 0.25f), inR (1024, -0.25f), outL, outR;
        bool ok = inst.ok && inst.process (inL, inR, outL, outR);
        const int latency = inst.audioProc != nullptr ? (int) inst.audioProc->getLatencySamples() : 0;
        std::printf ("  latency: %d samples\n", latency);
        check (latency == 72, "VST3 reports 1.5 ms limiter latency");
        check (ok && latency > 0 && latency < 1024
               && std::abs (outL[(size_t) (latency + 500)] - 0.25f) < 1e-6f
               && std::abs (outR[(size_t) (latency + 500)] + 0.25f) < 1e-6f,
               "VST3 DRENCH state restores and disabled chain passes audio after latency");
    }
    {
        Instance inst (factory, stateXml ({
            { "tone.enabled", "1.0" }, { "tone.lowCut", "500" }, { "tone.highCut", "18000" },
            { "tone.slope", "2" }, { "tone.tilt", "0" }
        }));
        auto in = sine (24000, 100.0, 0.5f);
        std::vector<float> outL, outR;
        bool ok = inst.ok && inst.process (in, in, outL, outR);
        const double inRms = rms (in, 12000, 24000);
        const double outRms = rms (outL, 18000, 24000);
        std::printf ("  tone: inRms=%.4f outRms=%.4f\n", inRms, outRms);
        check (ok && outRms < inRms * 0.10, "VST3 TONE state restores and filters 100 Hz");
    }
    {
        Instance inst (factory, stateXml ({
            { "space.enabled", "1.0" }, { "space.mix", "100" }, { "space.feedback", "60" },
            { "space.decay", "4" }, { "space.preDelay", "5" }, { "space.reverbType", "0" }
        }));
        std::vector<float> inL (24000, 0.0f), inR (24000, 0.0f), outL, outR;
        inL[0] = 1.0f; inR[0] = 1.0f;
        bool ok = inst.ok && inst.process (inL, inR, outL, outR);
        const double tail = rms (outL, 2000, 12000);
        std::printf ("  space: tailRms=%.6f\n", tail);
        check (ok && tail > 1e-4, "VST3 SPACE state restores and leaves a reverb tail");
    }
    {
        Instance inst (factory, stateXml ({
            { "movement.enabled", "1.0" }, { "movement.mix", "100" }, { "movement.rate", "2" },
            { "movement.voices", "1" }, { "movement.detune", "50" }, { "movement.spread", "100" }
        }));
        auto in = sine (48000, 440.0, 0.5f);
        std::vector<float> outL, outR;
        bool ok = inst.ok && inst.process (in, in, outL, outR);
        double maxDiff = 0.0;
        for (int i = 4800; i < 48000; ++i)
            maxDiff = std::max (maxDiff, std::abs ((double) outL[(size_t) i] - outR[(size_t) i]));
        std::printf ("  movement: maxDiff=%.4f\n", maxDiff);
        check (ok && maxDiff > 0.05, "VST3 MOVEMENT state restores and modulates stereo");
    }
    {
        auto in = sine (9600, 4000.0, 0.4f);
        std::vector<float> outL, outR;
        const double inRms = rms (in, 2400, 9600);
        {
            Instance inst (factory, stateXml ({
                { "underwater.enabled", "1.0" }, { "underwater.depth", "100" },
                { "underwater.sweep", "3" }, { "underwater.drive", "0" },
                { "underwater.resonance", "0" }, { "underwater.curve", "0" }
            }));
            bool ok = inst.ok && inst.process (in, in, outL, outR, 8.0);
            std::printf ("  underwater closed: outRms=%.4f inRms=%.4f\n", rms (outL, 2400, 9600), inRms);
            check (ok && rms (outL, 2400, 9600) < inRms * 0.5, "VST3 UNDERWATER closed at bar midpoint");
        }
        {
            Instance inst (factory, stateXml ({
                { "underwater.enabled", "1.0" }, { "underwater.depth", "100" },
                { "underwater.sweep", "3" }, { "underwater.drive", "0" },
                { "underwater.resonance", "0" }, { "underwater.curve", "0" }
            }));
            bool ok = inst.ok && inst.process (in, in, outL, outR, 0.0);
            std::printf ("  underwater open: outRms=%.4f inRms=%.4f\n", rms (outL, 2400, 9600), inRms);
            check (ok && rms (outL, 2400, 9600) > inRms * 0.8, "VST3 UNDERWATER open at bar start");
        }
    }
    {
        Instance inst (factory, stateXml ({
            { "output.enabled", "1.0" }, { "output.trim", "0" }, { "output.ceiling", "2" },
            { "output.softClip", "0" }, { "output.masterMix", "100" }, { "output.monoCheck", "0" }
        }));
        auto in = sine (24000, 1000.0, 1.8f);
        std::vector<float> outL, outR;
        bool ok = inst.ok && inst.process (in, in, outL, outR);
        float peak = 0.0f;
        for (int i = 12000; i < 24000; ++i)
            peak = std::max (peak, std::abs (outL[(size_t) i]));
        std::printf ("  output: peak=%.4f\n", peak);
        check (ok && peak < 0.95f, "VST3 OUTPUT limiter holds hot signal below ceiling");
    }
    {
        Instance inst (factory, stateXml ({
            { "eq.enabled", "1.0" }, { "eq.outGain", "0" },
            { "eq.lsOn", "1" }, { "eq.lsFreq", "200" }, { "eq.lsGain", "12" }, { "eq.lsQ", "0.71" },
            { "eq.b1On", "0" }, { "eq.b2On", "0" }, { "eq.hsOn", "0" }
        }));
        auto in = sine (24000, 50.0, 0.2f);
        std::vector<float> outL, outR;
        bool ok = inst.ok && inst.process (in, in, outL, outR);
        const double inRms = rms (in, 12000, 24000);
        const double outRms = rms (outL, 16000, 24000);
        std::printf ("  suite eq: inRms=%.4f outRms=%.4f\n", inRms, outRms);
        check (ok && outRms > inRms * 2.8 && outRms < inRms * 5.0,
               "VST3 SUITE EQ state restores and boosts low shelf");
    }
    {
        Instance inst (factory, stateXml ({
            { "comp.enabled", "1.0" }, { "comp.thresh", "-30" }, { "comp.ratio", "10" },
            { "comp.attack", "1" }, { "comp.release", "20" }, { "comp.knee", "0" },
            { "comp.scHpf", "20" }, { "comp.mix", "100" }, { "comp.detect", "0" }, { "comp.makeup", "0" }
        }));
        auto in = sine (24000, 440.0, 0.5f);
        std::vector<float> outL, outR;
        bool ok = inst.ok && inst.process (in, in, outL, outR);
        const double inRms = rms (in, 12000, 24000);
        const double outRms = rms (outL, 16000, 24000);
        std::printf ("  suite comp: inRms=%.4f outRms=%.4f\n", inRms, outRms);
        check (ok && outRms < inRms * 0.2, "VST3 SUITE COMP state restores and compresses");
    }
    {
        Instance inst (factory, stateXml ({
            { "glueComp.enabled", "1.0" }, { "glueComp.thresh", "-30" },
            { "glueComp.ratio", "2" }, { "glueComp.attack", "1" }, { "glueComp.release", "20" },
            { "glueComp.makeup", "0" }
        }));
        auto in = sine (24000, 440.0, 0.5f);
        std::vector<float> outL, outR;
        bool ok = inst.ok && inst.process (in, in, outL, outR);
        const double inRms = rms (in, 12000, 24000);
        const double outRms = rms (outL, 16000, 24000);
        std::printf ("  glue: inRms=%.4f outRms=%.4f\n", inRms, outRms);
        check (ok && outRms < inRms * 0.5, "VST3 GLUE COMP state restores and compresses");
    }
    {
        auto in = sine (4096, 440.0, 0.4f);
        const auto runTape = [&] (const char* magnitude, const char* drive)
        {
            Instance inst (factory, stateXml ({
                { "tapeDrive.enabled", "1.0" }, { "tapeDrive.drive", drive },
                { "tapeDrive.tone", "50" }, { "tapeDrive.speed", "1" }, { "tapeDrive.trim", "0" },
                { "master.magnitude", magnitude }
            }));
            std::vector<float> outL, outR;
            bool ok = inst.ok && inst.process (in, in, outL, outR);
            return std::pair<bool, std::vector<float>> { ok, outL };
        };
        auto [ok0, scaled] = runTape ("0", "100");
        auto [ok1, neutral] = runTape ("100", "0");
        auto [ok2, driven] = runTape ("100", "100");
        double diffNeutral = 0.0, diffDriven = 0.0;
        for (size_t i = 0; i < neutral.size(); ++i)
        {
            diffNeutral = std::max (diffNeutral, std::abs ((double) scaled[i] - neutral[i]));
            diffDriven = std::max (diffDriven, std::abs ((double) neutral[i] - driven[i]));
        }
        std::printf ("  magnitude: diffNeutral=%.8f diffDriven=%.8f\n", diffNeutral, diffDriven);
        check (ok0 && ok1 && ok2 && diffNeutral < 1.0e-7 && diffDriven > 0.01,
               "VST3 MAGNITUDE restores and scales Tape Drive toward neutral");
    }
    {
        std::vector<float> in (12288, 0.0f);
        for (int i = 0; i < 2048; ++i)
            in[(size_t) i] = 0.6f * (float) std::sin (2.0 * 3.14159265358979 * 440.0 * i / 48000.0);
        for (int i = 2048; i < 12288; ++i)
            in[(size_t) i] = 0.14f * (float) std::sin (2.0 * 3.14159265358979 * 440.0 * i / 48000.0);
        const auto runGlueTarget = [&] (const char* target)
        {
            Instance inst (factory, stateXml ({
                { "glueComp.enabled", "1.0" }, { "glueComp.thresh", "-30" },
                { "glueComp.ratio", "2" }, { "glueComp.attack", "1" }, { "glueComp.release", "20" },
                { "glueComp.makeup", "0" }, { "glueComp.target", target }
            }));
            std::vector<float> outL, outR;
            bool ok = inst.ok && inst.process (in, in, outL, outR);
            return std::pair<bool, std::vector<float>> { ok, outL };
        };
        auto [okT, transientOnly] = runGlueTarget ("100");
        auto [okS, sustainOnly] = runGlueTarget ("-100");
        auto [okN, neutral] = runGlueTarget ("0");
        const double tEarly = rms (transientOnly, 400, 1900), sEarly = rms (sustainOnly, 400, 1900);
        const double tTail = rms (transientOnly, 6000, 12000), sTail = rms (sustainOnly, 6000, 12000);
        std::printf ("  target: early +100=%.4f -100=%.4f tail +100=%.4f -100=%.4f\n",
                     tEarly, sEarly, tTail, sTail);
        check (okT && okS && okN && tEarly < sEarly * 0.8 && sTail < tTail * 0.8
               && sEarly > 0.1 && tTail > 0.05,
               "VST3 TARGET restores and routes transient vs sustain through Glue Comp");
    }
    factory->release();
    dlclose (handle);
    std::printf ("%s\n", failures == 0 ? "ALL VST3 PROBES PASSED" : "VST3 PROBES FAILED");
    return failures == 0 ? 0 : 1;
}
