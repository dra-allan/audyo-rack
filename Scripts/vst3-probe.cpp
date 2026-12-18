// Minimal Linux VST3 host probe for Audyo Rack.
//
// Loads the built VST3 shared object with dlopen, checks the factory and class
// registration, then drives the plugin through setupProcessing/setActive/process:
//   - empty rack pass-through
//   - each built-in module restored from an XML state chunk and checked for
//     its defining behaviour (CUT attenuation, SPACE tail, MOVE auto-pan,
//     UNDERWATER host-synced open/closed sweep)
//
// Build and run with Scripts/run-vst3-probe.sh.

#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>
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

static std::string cutXml()
{
    return "<AUDYORACK version=\"1\"><SLOT type=\"cut\" bypassed=\"0\" dryWet=\"1\">"
           "<PARAM id=\"mode\" v=\"0\" n=\"0\"/><PARAM id=\"cutoff\" v=\"100\" n=\"0.004004\"/>"
           "<PARAM id=\"resonance\" v=\"0\" n=\"0\"/><PARAM id=\"drive\" v=\"0\" n=\"0\"/></SLOT></AUDYORACK>";
}
static std::string spaceXml()
{
    return "<AUDYORACK version=\"1\"><SLOT type=\"space\" bypassed=\"0\" dryWet=\"0.4\">"
           "<PARAM id=\"size\" v=\"0.8\" n=\"0.8\"/><PARAM id=\"damp\" v=\"0.2\" n=\"0.2\"/>"
           "<PARAM id=\"width\" v=\"1\" n=\"1\"/><PARAM id=\"predelay\" v=\"5\" n=\"0.025\"/>"
           "<PARAM id=\"tone\" v=\"12000\" n=\"0.66\"/></SLOT></AUDYORACK>";
}
static std::string moveXml()
{
    return "<AUDYORACK version=\"1\"><SLOT type=\"move\" bypassed=\"0\" dryWet=\"1\">"
           "<PARAM id=\"rate\" v=\"2\" n=\"0.19\"/><PARAM id=\"depth\" v=\"1\" n=\"1\"/>"
           "<PARAM id=\"shape\" v=\"0\" n=\"0\"/><PARAM id=\"stereo\" v=\"1\" n=\"1\"/></SLOT></AUDYORACK>";
}
static std::string underwaterXml()
{
    return "<AUDYORACK version=\"1\"><SLOT type=\"underwater\" bypassed=\"0\" dryWet=\"1\">"
           "<PARAM id=\"division\" v=\"1\" n=\"0.142857\"/><PARAM id=\"shape\" v=\"2\" n=\"0.666667\"/>"
           "<PARAM id=\"cutoff\" v=\"4000\" n=\"0.495\"/><PARAM id=\"depth\" v=\"3\" n=\"1\"/>"
           "<PARAM id=\"resonance\" v=\"0\" n=\"0\"/></SLOT></AUDYORACK>";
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
        Instance inst (factory, "");
        std::vector<float> inL (1024, 0.25f), inR (1024, -0.25f), outL, outR;
        bool ok = inst.ok && inst.process (inL, inR, outL, outR);
        check (ok && std::abs (outL[0] - 0.25f) < 1e-6f && std::abs (outR[0] + 0.25f) < 1e-6f,
               "VST3 empty rack passes audio through unchanged");
    }
    {
        Instance inst (factory, cutXml());
        std::vector<float> inL (24000), inR (24000), outL, outR;
        for (int i = 0; i < 24000; ++i)
            inL[(size_t) i] = inR[(size_t) i] = 0.5f * std::sin (2.0 * 3.14159265358979 * 1000.0 * i / 48000.0);
        const double inRms = rms (inL, 12000, 24000);
        bool ok = inst.ok && inst.process (inL, inR, outL, outR);
        const double outRms = rms (outL, 18000, 24000);
        std::printf ("  cut: inRms=%.4f outRms=%.4f\n", inRms, outRms);
        check (ok && outRms < inRms * 0.1, "VST3 CUT state restores and filters 1 kHz");
    }
    {
        Instance inst (factory, spaceXml());
        std::vector<float> inL (24000, 0.0f), inR (24000, 0.0f), outL, outR;
        inL[0] = 1.0f; inR[0] = 1.0f;
        bool ok = inst.ok && inst.process (inL, inR, outL, outR);
        const double tail = rms (outL, 2000, 12000);
        std::printf ("  space: tailRms=%.6f\n", tail);
        check (ok && tail > 1e-4, "VST3 SPACE state restores and leaves a reverb tail");
    }
    {
        Instance inst (factory, moveXml());
        std::vector<float> inL (48000, 1.0f), inR (48000, 1.0f), outL, outR;
        bool ok = inst.ok && inst.process (inL, inR, outL, outR);
        double maxSumErr = 0.0, maxDiff = 0.0;
        for (int i = 4800; i < 48000; ++i)
        {
            maxSumErr = std::max (maxSumErr, std::abs ((double) outL[(size_t) i] + outR[(size_t) i] - 1.0));
            maxDiff = std::max (maxDiff, std::abs ((double) outL[(size_t) i] - outR[(size_t) i]));
        }
        std::printf ("  move: maxSumErr=%.4f maxDiff=%.4f\n", maxSumErr, maxDiff);
        check (ok && maxSumErr < 0.01 && maxDiff > 0.8, "VST3 MOVE state restores and auto-pans");
    }
    {
        std::vector<float> inL (9600), inR (9600), outL, outR;
        for (int i = 0; i < 9600; ++i)
            inL[(size_t) i] = inR[(size_t) i] = 0.4f * std::sin (2.0 * 3.14159265358979 * 4000.0 * i / 48000.0);
        const double inRms = rms (inL, 1200, 4800);
        {
            Instance inst (factory, underwaterXml());
            bool ok = inst.ok && inst.process (inL, inR, outL, outR, 0.0);
            std::printf ("  underwater closed: outRms=%.4f inRms=%.4f\n", rms (outL, 1200, 4800), inRms);
            check (ok && rms (outL, 1200, 4800) < inRms * 0.1, "VST3 UNDERWATER closed at ppq 0");
        }
        {
            Instance inst (factory, underwaterXml());
            bool ok = inst.ok && inst.process (inL, inR, outL, outR, 1.0);
            std::printf ("  underwater open: outRms=%.4f inRms=%.4f\n", rms (outL, 1200, 4800), inRms);
            check (ok && rms (outL, 1200, 4800) > inRms * 0.4, "VST3 UNDERWATER open at ppq 1 beat");
        }
    }
    factory->release();
    dlclose (handle);
    std::printf ("%s\n", failures == 0 ? "ALL VST3 PROBES PASSED" : "VST3 PROBES FAILED");
    return failures == 0 ? 0 : 1;
}
