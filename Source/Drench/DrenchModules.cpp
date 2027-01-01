#include "DrenchModules.h"

#include <algorithm>
#include <cmath>

namespace drench
{

namespace
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;
constexpr float pi = juce::MathConstants<float>::pi;

float clamp01 (float v) noexcept
{
    return juce::jlimit (0.0f, 1.0f, v);
}

float safeBpm (double bpm) noexcept
{
    return (float) (bpm > 1.0 ? bpm : 120.0);
}

float syncMultiplier (int index) noexcept
{
    switch (juce::jlimit (0, 4, index))
    {
        case 0: return 0.5f;   // 1/8
        case 1: return 0.75f;  // 1/8D
        case 2: return 1.0f;   // 1/4
        case 3: return 1.5f;   // 1/4D
        default: return 2.0f;  // 1/2
    }
}

void prepareSmoother (juce::SmoothedValue<float>& smoother, double sampleRate, float initial, float rampSeconds = 0.02f)
{
    smoother.reset (sampleRate, rampSeconds);
    smoother.setCurrentAndTargetValue (initial);
}
} // namespace

//==============================================================================
void ToneModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    lastLowCut = lastHighCut = lastTilt = -1000.0f;
    reset();
}

void ToneModule::reset()
{
    for (auto& filter : highPass)
        filter.reset();
    for (auto& filter : lowPass)
        filter.reset();
    tilt.reset();
}

void ToneModule::updateCoefficients (const ToneParams& params)
{
    if (juce::approximatelyEqual (params.lowCut, lastLowCut)
        && juce::approximatelyEqual (params.highCut, lastHighCut)
        && juce::approximatelyEqual (params.tilt, lastTilt)
        && activeSlope == params.slope)
        return;

    // A cascade of identical Q sections loses 6 or 9 dB at the cutoff.
    // Butterworth pole pairs keep the cutoff at -3 dB for every slope.
    const int stages = juce::jlimit (1, 3, params.slope / 12);
    for (int i = 0; i < stages; ++i)
    {
        const auto q = 1.0 / (2.0 * std::sin (juce::MathConstants<double>::pi
                                              * (2.0 * i + 1.0) / (4.0 * stages)));
        highPass[i].setHighPass (currentSampleRate, params.lowCut, q);
        lowPass[i].setLowPass (currentSampleRate, params.highCut, q);
    }
    if (activeSlope != params.slope)
    {
        for (int i = stages; i < 3; ++i)
        {
            highPass[i].reset();
            lowPass[i].reset();
        }
    }

    tilt.setHighShelf (currentSampleRate, 1800.0, params.tilt);

    lastLowCut = params.lowCut;
    lastHighCut = params.highCut;
    lastTilt = params.tilt;
    activeSlope = params.slope;
}

void ToneModule::process (juce::AudioBuffer<float>& buffer, const ToneParams& params)
{
    updateCoefficients (params);

    const int stages = juce::jlimit (1, 3, params.slope / 12);
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* samples = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            auto x = samples[i];
            for (int s = 0; s < stages; ++s)
                x = highPass[s].process (ch, x);
            for (int s = 0; s < stages; ++s)
                x = lowPass[s].process (ch, x);
            samples[i] = tilt.process (ch, x);
        }
    }
}

//==============================================================================
void MovementModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    const auto maxDelay = (int) (currentSampleRate * 0.06);
    for (auto& channel : delays)
        for (auto& line : channel)
            line.prepare (maxDelay);

    prepareSmoother (wetMix, currentSampleRate, 0.4f);
    reset();
}

void MovementModule::reset()
{
    for (auto& channel : delays)
        for (auto& line : channel)
            line.reset();

    phase = 0.0;
}

void MovementModule::process (juce::AudioBuffer<float>& buffer, const MovementParams& params)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    const int voiceCount = juce::jlimit (2, maxVoices, params.voices);
    const auto mix = clamp01 (params.mix * 0.01f);
    const auto rate = juce::jmax (0.01f, params.rate);
    const auto baseDelay = 0.018f * (float) currentSampleRate;
    const auto depthSamples = (0.001f + clamp01 (params.detune * 0.01f) * 0.008f) * (float) currentSampleRate;
    const auto spread = clamp01 (params.spread * 0.01f);

    wetMix.setTargetValue (mix);

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto inL = left[i];
        const auto inR = right[i];
        float wetL = 0.0f;
        float wetR = 0.0f;

        for (int v = 0; v < voiceCount; ++v)
        {
            const auto offset = (float) v / (float) voiceCount * twoPi;
            const auto lfo = 0.5f + 0.5f * std::sin ((float) phase + offset);
            const auto delaySamples = baseDelay + depthSamples * lfo;

            auto& lineL = delays[0][(size_t) v];
            auto& lineR = delays[1][(size_t) v];
            lineL.push (inL);
            lineR.push (inR);

            const auto tapL = lineL.read (delaySamples);
            const auto tapR = lineR.read (delaySamples);

            const auto pan = voiceCount > 1
                                 ? ((float) v / (float) (voiceCount - 1) * 2.0f - 1.0f) * spread
                                 : 0.0f;
            const auto angle = (pan + 1.0f) * 0.25f * pi;
            wetL += tapL * std::cos (angle);
            wetR += tapR * std::sin (angle);
        }

        wetL /= (float) voiceCount;
        wetR /= (float) voiceCount;

        const auto m = wetMix.getNextValue();
        const auto dryGain = std::cos (m * 0.5f * pi);
        const auto wetGain = std::sin (m * 0.5f * pi);
        left[i] = inL * dryGain + wetL * wetGain;
        right[i] = inR * dryGain + wetR * wetGain;

        phase += (double) rate / currentSampleRate;
        if (phase >= 1.0)
            phase -= 1.0;
    }
}

//==============================================================================
void SpaceModule::prepare (double sampleRate, int maximumBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    const auto maxDelay = juce::jmax (1, (int) (currentSampleRate * 4.0));
    for (auto& line : delayLines)
        line.prepare (maxDelay);

    reverb.prepare (currentSampleRate, maximumBlockSize);
    reverbScratch.setSize (2, juce::jmax (1, maximumBlockSize), false, false, true);
    prepareSmoother (wetMix, currentSampleRate, 0.42f);
    currentVariant = -1;
    reset();
}

void SpaceModule::reset()
{
    for (auto& line : delayLines)
        line.reset();

    reverb.reset();
}

void SpaceModule::process (juce::AudioBuffer<float>& buffer, const SpaceParams& params, const TransportState& transport)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();

    if (numChannels == 0 || numSamples == 0)
        return;

    if (currentVariant != params.reverbType)
    {
        currentVariant = params.reverbType;
        reverb.setVariant (currentVariant);
    }

    const auto beatSeconds = 60.0f / safeBpm (transport.bpm);
    const auto delaySeconds = juce::jlimit (0.01f, 3.9f, beatSeconds * syncMultiplier (params.delaySync));
    const auto delaySamples = delaySeconds * (float) currentSampleRate;
    const auto feedback = juce::jlimit (0.0f, 0.85f, params.feedback * 0.01f);
    const auto mix = clamp01 (params.mix * 0.01f);
    wetMix.setTargetValue (mix);

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    // Use the second half of a preallocated scratch block for the reverb send.
    if (reverbScratch.getNumSamples() < numSamples || reverbScratch.getNumChannels() < 2)
        reverbScratch.setSize (2, numSamples, false, false, true);

    auto* sendL = reverbScratch.getWritePointer (0);
    auto* sendR = reverbScratch.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto inL = left[i];
        const auto inR = right[i];

        auto& lineL = delayLines[0];
        auto& lineR = delayLines[1];

        const auto delayedL = lineL.read (delaySamples);
        const auto delayedR = lineR.read (delaySamples);

        lineL.push (inL + delayedL * feedback);
        lineR.push (inR + delayedR * feedback);

        sendL[i] = delayedL * 0.65f + inL * 0.35f;
        sendR[i] = delayedR * 0.65f + inR * 0.35f;
    }

    reverb.process (reverbScratch, params.decay, params.preDelay,
                    params.reverbType == 3, clamp01 (params.feedback * 0.01f));

    for (int i = 0; i < numSamples; ++i)
    {
        const auto m = wetMix.getNextValue();
        const auto dryGain = 1.0f - m * 0.55f;
        const auto dryL = left[i];
        const auto dryR = right[i];
        left[i] = dryL * dryGain + (sendL[i] + reverbScratch.getReadPointer (1)[i] * 0.55f) * m;

        if (numChannels > 1)
            right[i] = dryR * dryGain + (sendR[i] + reverbScratch.getReadPointer (0)[i] * 0.55f) * m;
    }
}

void DelayModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    rate = sampleRate > 0 ? sampleRate : 48000.0;
    for (auto& line : lines) line.prepare ((int) (rate * 4.1));
    prepareSmoother (delayTime, rate, (float) (rate * 0.5));
    prepareSmoother (rightTime, rate, (float) (rate * 0.5));
    prepareSmoother (feedback, rate, 0.35f);
    prepareSmoother (wet, rate, 0.25f);
    prepareSmoother (outputGain, rate, 1.0f);
    reset();
}

void DelayModule::reset()
{
    for (auto& line : lines) line.reset();
    hpState.fill (0); lpState.fill (0); held.fill (0);
    phase = 0; holdPhase = 1;
}

void DelayModule::process (juce::AudioBuffer<float>& buffer, const DelayParams& p, const TransportState& t)
{
    const int channels = juce::jmin (2, buffer.getNumChannels());
    if (channels == 0) return;
    const float bpm = p.timing == 1 ? juce::jlimit (30.0f, 300.0f, p.bpm) : safeBpm (t.bpm);
    const float secondsL = p.timing == 2 ? p.ms * 0.001f : 60.0f / bpm * syncMultiplier (p.sync);
    const float secondsR = p.routing == 2
        ? (p.timing == 2 ? p.rightMs * 0.001f : 60.0f / bpm * syncMultiplier (p.rightSync))
        : secondsL;
    delayTime.setTargetValue ((float) rate * juce::jlimit (0.001f, 3.9f, secondsL));
    rightTime.setTargetValue ((float) rate * juce::jlimit (0.001f, 3.9f, secondsR));
    feedback.setTargetValue (juce::jlimit (0.0f, 2.0f, (p.feedback + p.boost) * 0.01f));
    wet.setTargetValue (clamp01 (p.mix * 0.01f));
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (p.output));
    const float hpA = p.highPass > 0 ? std::exp (-2.0f * pi * juce::jmin (p.highPass, (float) rate * 0.45f) / (float) rate) : 0.0f;
    const float lpA = p.lowPass < 19999 ? std::exp (-2.0f * pi * juce::jmin (p.lowPass, (float) rate * 0.45f) / (float) rate) : 0.0f;
    const float depth = juce::jlimit (0.0f, 20.0f, p.modDepth) * 0.001f * (float) rate;
    auto* l = buffer.getWritePointer (0);
    auto* r = channels > 1 ? buffer.getWritePointer (1) : l;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float dlTime = delayTime.getNextValue(), drTime = rightTime.getNextValue();
        const float f = feedback.getNextValue(), m = wet.getNextValue(), g = outputGain.getNextValue();
        const float modulation = depth * (float) std::sin (phase);
        phase += 2.0 * juce::MathConstants<double>::pi * p.modRate / rate;
        if (phase >= 2.0 * juce::MathConstants<double>::pi) phase -= 2.0 * juce::MathConstants<double>::pi;
        float dl = lines[0].read (juce::jmax (1.0f, dlTime + modulation));
        float dr = lines[1].read (juce::jmax (1.0f, drTime - modulation));
        const float il = l[i], ir = r[i];
        const float inputL = p.routing == 1 ? (il + ir) * 0.5f : il;
        const float inputR = p.routing == 1 ? 0.0f : ir;
        float feedL = inputL + (p.routing == 1 ? dr : dl) * f * (p.reverseL ? -1.0f : 1.0f);
        float feedR = inputR + (p.routing == 1 ? dl : dr) * f * (p.reverseR ? -1.0f : 1.0f);
        float feed[2] { feedL, feedR };
        for (int ch = 0; ch < 2; ++ch)
        {
            hpState[(size_t) ch] = (1.0f - hpA) * feed[ch] + hpA * hpState[(size_t) ch];
            float v = hpA > 0 ? feed[ch] - hpState[(size_t) ch] : feed[ch];
            lpState[(size_t) ch] = (1.0f - lpA) * v + lpA * lpState[(size_t) ch];
            v = lpState[(size_t) ch];
            if (p.analog > 0 || f > 1.0f)
            {
                const float drive = 1.0f + 0.35f * (float) p.analog;
                v = std::tanh (v * drive) / drive;
            }
            feed[ch] = v;
        }
        if (p.loFi)
        {
            holdPhase += 12000.0 / rate;
            if (holdPhase >= 1.0)
            {
                holdPhase -= std::floor (holdPhase);
                for (int ch = 0; ch < 2; ++ch)
                    held[(size_t) ch] = std::round (feed[ch] * 256.0f) / 256.0f;
            }
            feed[0] = held[0]; feed[1] = held[1];
        }
        lines[0].push (feed[0]); lines[1].push (feed[1]);
        if (p.reverseL) dl = -dl;
        if (p.reverseR) dr = -dr;
        l[i] = (il * (1.0f - m) + dl * m) * g;
        if (channels > 1) r[i] = (ir * (1.0f - m) + dr * m) * g;
    }
}

void ReverbModule::prepare (double sampleRate, int maximumBlockSize)
{
    tank.prepare (sampleRate, maximumBlockSize);
    scratch.setSize (2, juce::jmax (1, maximumBlockSize), false, false, true);
    prepareSmoother (wet, sampleRate, 0.25f);
    variant = -1;
    reset();
}

void ReverbModule::reset() { tank.reset(); }

void ReverbModule::process (juce::AudioBuffer<float>& buffer, const ReverbParams& p)
{
    const int channels = juce::jmin (2, buffer.getNumChannels()), n = buffer.getNumSamples();
    if (channels == 0 || n == 0 || n > scratch.getNumSamples()) return;
    if (variant != p.type) { variant = p.type; tank.setVariant (variant); }
    scratch.copyFrom (0, 0, buffer, 0, 0, n);
    scratch.copyFrom (1, 0, buffer, channels > 1 ? 1 : 0, 0, n);
    juce::AudioBuffer<float> view (scratch.getArrayOfWritePointers(), 2, n);
    if (p.vintage)
    {
        dsp::ReverbTank::VintageSettings v;
        v.mode = p.vMode; v.color = p.color; v.size = p.size; v.attack = p.attack;
        v.early = p.early; v.late = p.late; v.modRate = p.modRate; v.modDepth = p.modDepth;
        v.bassMult = p.bassMult; v.bassFreq = p.bassFreq;
        v.highMult = p.highMult; v.highFreq = p.highFreq; v.lowCut = p.lowCut; v.highCut = p.highCut;
        tank.processVintage (view, p.vDecay, p.preDelay, v);
    }
    else
        tank.process (view, p.decay, p.preDelay, p.type == 3, clamp01 (p.damping * 0.01f));
    wet.setTargetValue (clamp01 (p.mix * 0.01f));
    for (int i = 0; i < n; ++i)
    {
        const float m = wet.getNextValue();
        for (int ch = 0; ch < channels; ++ch)
        {
            auto* out = buffer.getWritePointer (ch);
            out[i] = out[i] * (1.0f - m) + scratch.getReadPointer (ch)[i] * m;
        }
    }
}

//==============================================================================
void WidthModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    lastMonoMaker = -1.0f;
    reset();
}

void WidthModule::reset()
{
    lowPass1.reset();
    lowPass2.reset();
    highPass1.reset();
    highPass2.reset();
}

void WidthModule::process (juce::AudioBuffer<float>& buffer, const WidthParams& params)
{
    if (! juce::approximatelyEqual (lastMonoMaker, params.monoMaker))
    {
        lastMonoMaker = params.monoMaker;
        const auto cutoff = (double) juce::jlimit (20.0f, 300.0f, params.monoMaker);
        lowPass1.setLowPass (currentSampleRate, cutoff, 0.70710678);
        lowPass2.setLowPass (currentSampleRate, cutoff, 0.70710678);
        highPass1.setHighPass (currentSampleRate, cutoff, 0.70710678);
        highPass2.setHighPass (currentSampleRate, cutoff, 0.70710678);
    }

    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels == 0)
        return;

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    const auto widthScale = juce::jlimit (0.0f, 2.0f, params.width * 0.01f);
    if (params.imager)
    {
        const float gain = juce::Decibels::decibelsToGain (params.gain);
        const float rotation = juce::jlimit (-1.0f, 1.0f, params.rotation / 45.0f);
        const float a = std::abs (rotation) * juce::MathConstants<float>::halfPi;
        const float direct = std::cos (a), cross = std::sin (a);
        const float asymmetry = juce::jlimit (-1.0f, 1.0f, params.asymmetry * 0.01f);
        for (int i = 0; i < numSamples; ++i)
        {
            float l = left[i], r = right[i];
            if (params.msInput)
            {
                const float m = l, s = r;
                l = (m + s) * juce::MathConstants<float>::sqrt2 * 0.5f;
                r = (m - s) * juce::MathConstants<float>::sqrt2 * 0.5f;
            }
            const float mid = (l + r) * 0.5f;
            const float side = (l - r) * 0.5f * widthScale;
            // Asymmetry shifts the side component toward one channel.
            const float shiftedMid = mid + asymmetry * side;
            l = shiftedMid + side;
            r = shiftedMid - side;
            if (rotation > 0.0f) { r += l * cross; l *= direct; }
            else if (rotation < 0.0f) { l += r * cross; r *= direct; }
            left[i] = l * gain;
            if (numChannels > 1) right[i] = r * gain;
        }
        return;
    }
    const auto balance = juce::jlimit (-1.0f, 1.0f, params.msBal * 0.01f);
    const auto pan = juce::jlimit (-1.0f, 1.0f, params.pan * 0.01f);
    const auto panPosition = (pan + 1.0f) * 0.5f;
    const auto panL = std::cos (panPosition * 0.5f * pi) * juce::MathConstants<float>::sqrt2;
    const auto panR = std::sin (panPosition * 0.5f * pi) * juce::MathConstants<float>::sqrt2;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto inL = left[i];
        const auto inR = right[i];

        auto lowL = lowPass1.process (0, inL);
        lowL = lowPass2.process (0, lowL);
        auto lowR = lowPass1.process (1, inR);
        lowR = lowPass2.process (1, lowR);

        auto highL = highPass1.process (0, inL);
        highL = highPass2.process (0, highL);
        auto highR = highPass1.process (1, inR);
        highR = highPass2.process (1, highR);

        const auto lowMid = (lowL + lowR) * 0.5f;
        lowL = lowMid;
        lowR = lowMid;

        const auto highMid = (highL + highR) * 0.5f;
        const auto highSide = (highL - highR) * 0.5f * widthScale;
        highL = highMid + highSide;
        highR = highMid - highSide;

        auto mid = (lowL + highL + lowR + highR) * 0.5f;
        auto side = (lowL + highL - lowR - highR) * 0.5f + (highSide * 0.0f);

        // Fold the low mono component into the M/S result.
        mid = lowMid + highMid;
        side = highSide;

        if (balance > 0.0f)
            mid *= 1.0f - balance;
        else if (balance < 0.0f)
            side *= 1.0f + balance;

        auto outL = (mid + side) * panL;
        auto outR = (mid - side) * panR;

        left[i] = outL;
        right[i] = outR;
    }
}

//==============================================================================
void UnderwaterModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    prepareSmoother (cutoff, currentSampleRate, 18000.0f);
    reset();
}

void UnderwaterModule::reset()
{
    lowPass.reset();
    freePhase = 0.0;
}

void UnderwaterModule::process (juce::AudioBuffer<float>& buffer, const UnderwaterParams& params, const TransportState& transport)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels == 0)
        return;

    const auto bpm = safeBpm (transport.bpm);
    const auto bars = juce::jmax (0, params.sweepBars);
    const auto depth = clamp01 (params.depth * 0.01f);
    const auto drive = clamp01 (params.drive * 0.01f);
    const auto driveGain = 1.0f + drive * 4.0f;
    const auto driveNorm = std::tanh (driveGain);
    const auto resonance = 0.7f + clamp01 (params.resonance * 0.01f) * 10.0f;

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    float targetCutoff = 18000.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float phase = 0.0f;

        if (bars > 0)
        {
            if (transport.hostPositionValid && transport.isPlaying)
            {
                const auto beats = 4.0 * (double) bars;
                phase = (float) std::fmod (transport.ppqPosition / beats, 1.0);
                if (phase < 0.0f)
                    phase += 1.0f;
            }
            else
            {
                phase = (float) freePhase;
                freePhase += (double) (bpm / 60.0) / ((double) bars * 4.0 * currentSampleRate);
                if (freePhase >= 1.0)
                    freePhase -= 1.0;
            }
        }

        float curve;
        if (bars == 0)
            curve = 1.0f;
        else
        {
            curve = std::sin (pi * phase);
            if (params.curveLog)
                curve = std::pow (juce::jmax (0.0f, curve), 0.55f);
        }

        const auto amount = curve * depth;
        targetCutoff = 18000.0f * std::pow (180.0f / 18000.0f, amount);

        cutoff.setTargetValue (targetCutoff);
        const auto smoothCutoff = cutoff.getNextValue();

        if ((i & 15) == 0)
        {
            const auto c = juce::jlimit (180.0f, 18000.0f, smoothCutoff);
            lowPass.setLowPass (currentSampleRate, c, resonance);
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* samples = ch == 0 ? left : right;
            auto x = samples[i];

            if (drive > 0.001f)
                x = std::tanh (x * driveGain) / driveNorm;

            x = lowPass.process (ch, x);

            if (drive > 0.001f)
                x = std::tanh (x * driveGain) / driveNorm;

            samples[i] = x;
        }
    }
}

//==============================================================================
void OutputModule::prepare (double sampleRate, int maximumBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    limiter.prepare (currentSampleRate, maximumBlockSize);
    prepareSmoother (mix, currentSampleRate, 1.0f);
    prepareSmoother (trimGain, currentSampleRate, 1.0f);
    reset();
}

void OutputModule::reset()
{
    limiter.reset();
    lastGainReductionDb = 0.0f;
}

void OutputModule::process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& dryInput,
                            const OutputParams& params)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels == 0)
        return;

    mix.setTargetValue (clamp01 (params.masterMix * 0.01f));
    const auto limiterGain = params.ceiling < 0.0f ? params.ceiling - params.threshold : 0.0f;
    trimGain.setTargetValue (dsp::dbToGain (params.trim + limiterGain));

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    const auto dryChannels = dryInput.getNumChannels();
    const auto drySamples = dryInput.getNumSamples();
    const auto* dryL = dryChannels > 0 && drySamples >= numSamples ? dryInput.getReadPointer (0) : nullptr;
    const auto* dryR = dryChannels > 1 && drySamples >= numSamples ? dryInput.getReadPointer (1) : dryL;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto m = mix.getNextValue();
        const auto trim = trimGain.getNextValue();

        auto outL = left[i];
        auto outR = right[i];

        if (dryL != nullptr)
        {
            outL = dryL[i] * (1.0f - m) + outL * m;
            outR = dryR[i] * (1.0f - m) + outR * m;
        }

        outL *= trim;
        outR *= trim;

        if (numChannels == 1)
            outR = outL;

        if (params.monoCheck && numChannels > 1)
        {
            const auto mono = 0.5f * (outL + outR);
            outL = mono;
            outR = mono;
        }

        if (params.softClip)
        {
            constexpr auto clipDrive = 1.45f;
            const auto norm = std::tanh (clipDrive);
            outL = std::tanh (outL * clipDrive) / norm;
            outR = std::tanh (outR * clipDrive) / norm;
        }

        left[i] = outL;
        right[i] = outR;
    }

    lastGainReductionDb = limiter.process (buffer, params.ceiling, params.releaseMs);
}

//==============================================================================
void TapeDriveModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    currentSpeed = -1;
    lastTone = -1000.0f;
    reset();
}

void TapeDriveModule::reset()
{
    lowShelf.reset();
    highShelf.reset();
    lowPass.reset();
}

void TapeDriveModule::updateTone (const TapeDriveParams& params)
{
    if (currentSpeed == params.speed && juce::approximatelyEqual (lastTone, params.tone))
        return;

    struct SpeedSettings { double bumpHz; double bumpDb; double lpfHz; };
    static constexpr SpeedSettings speeds[3] {
        { 65.0, 2.5, 11000.0 },
        { 50.0, 1.8, 15500.0 },
        { 38.0, 1.0, 19000.0 }
    };
    const auto& s = speeds[(size_t) juce::jlimit (0, 2, params.speed)];

    lowShelf.setLowShelf (currentSampleRate, s.bumpHz, s.bumpDb);
    highShelf.setHighShelf (currentSampleRate, 1200.0, (params.tone - 50.0f) * 0.08f);
    lowPass.setLowPass (currentSampleRate, s.lpfHz, 0.70710678);

    currentSpeed = params.speed;
    lastTone = params.tone;
}

void TapeDriveModule::process (juce::AudioBuffer<float>& buffer, const TapeDriveParams& params)
{
    updateTone (params);

    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    const auto drive = clamp01 (params.drive * 0.01f);
    const auto gain = 1.0f + drive * 6.0f;
    const auto bias = 0.08f * drive;
    const auto biasTanh = std::tanh (bias);
    const auto trim = dsp::dbToGain (params.trim);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* samples = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            auto x = samples[i];
            x = std::tanh (x * gain + bias) - biasTanh;
            x = lowShelf.process (ch, x);
            x = highShelf.process (ch, x);
            x = lowPass.process (ch, x);
            samples[i] = x * trim;
        }
    }
}

//==============================================================================
void GlueCompModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    reset();
}

void GlueCompModule::reset()
{
    envelopeDb = -100.0f;
    gateGain = compGain = limitGain = 1.0f;
}

void GlueCompModule::process (juce::AudioBuffer<float>& buffer, const GlueCompParams& params)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels == 0)
        return;

    if (params.voxMode)
    {
        // Vocal dynamics: soft expansion, linked soft-knee compression and a
        // zero-latency output ceiling. This is an independent approximation.
        const auto coefficient = [this] (double seconds)
        {
            return (float) std::exp (-1.0 / (seconds * currentSampleRate));
        };
        const float detectorAttack = coefficient (0.001), detectorRelease = coefficient (0.080);
        const float gateOpen = coefficient (0.002), gateClose = coefficient (0.080);
        const float compAttack = coefficient (0.003), compRelease = coefficient (0.090);
        const float limitRelease = coefficient (0.050);
        const float amount = juce::jlimit (0.0f, 1.0f, -params.threshold / 40.0f);
        const float ratio = 1.0f + 4.0f * amount;
        const float makeup = -params.threshold * 0.5f + params.outputDb;
        float* left = buffer.getWritePointer (0);
        float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;
        for (int i = 0; i < numSamples; ++i)
        {
            const float peak = juce::jmax (std::abs (left[i]), std::abs (right[i]));
            const float db = peak > 1.0e-6f ? 20.0f * std::log10 (peak) : -120.0f;
            const float dc = db > envelopeDb ? detectorAttack : detectorRelease;
            envelopeDb = db + dc * (envelopeDb - db);
            // A soft transition around the gate threshold avoids hard switching.
            const float gateReduction = params.gateDb <= -79.9f ? 0.0f
                : juce::jlimit (0.0f, 48.0f, (params.gateDb - envelopeDb + 3.0f) * 0.7f);
            const float gateTarget = dsp::dbToGain (-gateReduction);
            const float gc = gateTarget > gateGain ? gateOpen : gateClose;
            gateGain = gateTarget + gc * (gateGain - gateTarget);
            const float over = envelopeDb - params.threshold;
            constexpr float knee = 6.0f;
            const float x = juce::jlimit (0.0f, knee, over + knee * 0.5f);
            const float reduction = (1.0f - 1.0f / ratio)
                * (x * x / (2.0f * knee) + juce::jmax (0.0f, over - knee * 0.5f));
            const float compTarget = dsp::dbToGain (-reduction);
            const float cc = compTarget < compGain ? compAttack : compRelease;
            compGain = compTarget + cc * (compGain - compTarget);
            const float gain = gateGain * compGain * dsp::dbToGain (makeup);
            const float outPeak = peak * gain;
            const float limitTarget = outPeak > 1.0f ? 1.0f / outPeak : 1.0f;
            limitGain = limitTarget < limitGain ? limitTarget
                : limitTarget + limitRelease * (limitGain - limitTarget);
            left[i] *= gain * limitGain;
            if (numChannels > 1) right[i] *= gain * limitGain;
        }
        return;
    }

    const auto attackSeconds = juce::jmax (0.0001, params.attack * 0.001);
    const auto releaseSeconds = juce::jmax (0.001, params.release * 0.001);
    const auto attackCoef = std::exp (-1.0f / (float) (attackSeconds * currentSampleRate));
    const auto releaseCoef = std::exp (-1.0f / (float) (releaseSeconds * currentSampleRate));
    const auto ratio = juce::jmax (1.0f, params.ratio);
    const auto threshold = params.threshold;
    constexpr auto knee = 4.0f;

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto peak = juce::jmax (std::abs (left[i]), std::abs (right[i]));
        const auto inputDb = peak > 1.0e-6f ? 20.0f * std::log10 (peak) : -120.0f;

        if (inputDb > envelopeDb)
            envelopeDb = attackCoef * envelopeDb + (1.0f - attackCoef) * inputDb;
        else
            envelopeDb = releaseCoef * envelopeDb + (1.0f - releaseCoef) * inputDb;

        const auto over = envelopeDb - threshold;
        float reductionDb = 0.0f;

        if (over > -knee * 0.5f)
        {
            if (over < knee * 0.5f)
            {
                const auto x = over + knee * 0.5f;
                reductionDb = (1.0f - 1.0f / ratio) * x * x / (2.0f * knee);
            }
            else
            {
                reductionDb = (1.0f - 1.0f / ratio) * over;
            }
        }

        const auto gain = dsp::dbToGain (-reductionDb + params.makeup);
        left[i] *= gain;
        if (numChannels > 1)
            right[i] *= gain;
    }
}

//==============================================================================
void PumpModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    prepareSmoother (mix, currentSampleRate, 1.0f);
    gainCoefficient = (float) std::exp (-1.0 / (0.003 * currentSampleRate));
    reset();
}

void PumpModule::reset()
{
    smoothedGain = 1.0f;
    freePhase = 0.0;
    filterIc1.fill (0.0f);
    filterIc2.fill (0.0f);
}

void PumpModule::process (juce::AudioBuffer<float>& buffer, const PumpParams& params, const TransportState& transport)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels == 0)
        return;

    const auto bpm = safeBpm (transport.bpm);
    const auto beats = juce::jmax (0.25f, params.rateBeats);
    const auto depth = clamp01 (params.depth * 0.01f);
    const auto exponent = 0.4f + clamp01 (params.shape * 0.01f) * 2.6f;
    const auto m = clamp01 (params.mix * 0.01f);
    mix.setTargetValue (m);
    gainCoefficient = (float) std::exp (-1.0 / (juce::jmax (0.5f, params.smoothMs) * 0.001 * currentSampleRate));
    const auto phaseOffset = params.phaseDegrees / 360.0f;
    const auto filterWet = clamp01 (params.filterAmount * 0.01f);
    const auto q = juce::jlimit (0.5f, 5.0f, params.resonance);
    const auto low = juce::jlimit (20.0f, (float) (currentSampleRate * 0.45), params.cutoffLow);
    const auto high = juce::jlimit (low, (float) (currentSampleRate * 0.45), params.cutoffHigh);
    float a1 = 1.0f, g = 0.0f;

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    for (int i = 0; i < numSamples; ++i)
    {
        float phase;

        if (transport.hostPositionValid && transport.isPlaying)
        {
            phase = (float) std::fmod ((transport.ppqPosition + (double) i * bpm / (60.0 * currentSampleRate)) / (double) beats, 1.0);
            if (phase < 0.0f)
                phase += 1.0f;
        }
        else
        {
            phase = (float) freePhase;
            freePhase += (double) (bpm / 60.0) / ((double) beats * currentSampleRate);
            if (freePhase >= 1.0)
                freePhase -= 1.0;
        }

        phase += phaseOffset;
        phase -= std::floor (phase);
        const auto duckEnv = std::pow (juce::jlimit (0.0f, 1.0f, phase), exponent);
        const auto gain = 1.0f - depth * (1.0f - duckEnv);
        const auto wet = mix.getNextValue();

        const auto pumpGain = 1.0f - wet + wet * gain;
        smoothedGain = pumpGain + gainCoefficient * (smoothedGain - pumpGain);
        if (params.filterEnabled && filterWet > 0.0f)
        {
            // Update the stable TPT low-pass coefficients every 16 samples.
            if ((i & 15) == 0)
            {
                const auto cutoff = low * std::pow (high / low, 1.0f - wet * (1.0f - duckEnv));
                g = std::tan (juce::MathConstants<float>::pi * cutoff / (float) currentSampleRate);
                a1 = 1.0f / (1.0f + g * (g + 1.0f / q));
            }
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& sample = ch == 0 ? left[i] : right[i];
                const auto v1 = a1 * (filterIc1[(size_t) ch] + g * (sample - filterIc2[(size_t) ch]));
                const auto v2 = filterIc2[(size_t) ch] + g * v1;
                filterIc1[(size_t) ch] = 2.0f * v1 - filterIc1[(size_t) ch];
                filterIc2[(size_t) ch] = 2.0f * v2 - filterIc2[(size_t) ch];
                sample += (v2 - sample) * filterWet * wet;
            }
        }
        else if ((i & 15) == 0)
        {
            filterIc1.fill (0.0f);
            filterIc2.fill (0.0f);
        }
        left[i] *= smoothedGain;
        if (numChannels > 1)
            right[i] *= smoothedGain;
    }
}

//==============================================================================
void LofiDriftModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    const auto maxDelay = (int) (currentSampleRate * 0.02);
    for (auto& line : delayLines)
        line.prepare (maxDelay);

    noiseFilterL.setTime (currentSampleRate, 0.2);
    noiseFilterR.setTime (currentSampleRate, 0.2);
    lastLowPass = -1.0f;
    reset();
}

void LofiDriftModule::reset()
{
    for (auto& line : delayLines)
        line.reset();

    lowPass.reset();
    noiseFilterL.reset();
    noiseFilterR.reset();
    phase = 0.0;
}

void LofiDriftModule::process (juce::AudioBuffer<float>& buffer, const LofiDriftParams& params)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels == 0)
        return;

    if (! juce::approximatelyEqual (lastLowPass, params.lowPass))
    {
        lastLowPass = params.lowPass;
        lowPass.setLowPass (currentSampleRate, params.lowPass, 0.70710678);
    }

    const auto wobble = clamp01 (params.wobble * 0.01f);
    const auto noiseAmount = clamp01 (params.noise * 0.01f);
    const auto noiseDb = -60.0f + noiseAmount * 32.0f;
    const auto noiseGain = dsp::dbToGain (noiseDb);
    const auto bits = juce::jlimit (4.0f, 16.0f, params.bitCrush);
    const auto step = std::pow (2.0f, bits - 1.0f);

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto inL = left[i];
        const auto inR = right[i];

        float wobbleL = inL;
        float wobbleR = inR;

        if (wobble > 0.001f)
        {
            const auto lfo = 0.5f * std::sin ((float) phase * twoPi * 0.4f)
                           + 0.5f * std::sin ((float) phase * twoPi * 3.7f);
            const auto delaySamples = (0.010f + lfo * wobble * 0.0035f) * (float) currentSampleRate;
            auto& lineL = delayLines[0];
            auto& lineR = delayLines[1];
            lineL.push (inL);
            lineR.push (inR);
            wobbleL = lineL.read (delaySamples);
            wobbleR = lineR.read (delaySamples);
        }

        auto noiseL = noiseFilterL.lowPass (random.nextFloat() * 2.0f - 1.0f) * noiseGain;
        auto noiseR = noiseFilterR.lowPass (random.nextFloat() * 2.0f - 1.0f) * noiseGain;
        wobbleL += noiseL;
        wobbleR += noiseR;

        auto crushedL = std::round (wobbleL * step) / step;
        auto crushedR = std::round (wobbleR * step) / step;

        left[i] = lowPass.process (0, crushedL);
        right[i] = lowPass.process (1, crushedR);

        phase += 1.0 / currentSampleRate;
        if (phase >= 1.0)
            phase -= 1.0;
    }
}

//==============================================================================
void AutoPanModule::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    prepareSmoother (leftGain, currentSampleRate, 0.70710678f);
    prepareSmoother (rightGain, currentSampleRate, 0.70710678f);
    reset();
}

void AutoPanModule::reset()
{
    freePhase = 0.0;
}

void AutoPanModule::process (juce::AudioBuffer<float>& buffer, const AutoPanParams& params, const TransportState& transport)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels == 0)
        return;

    const auto bpm = safeBpm (transport.bpm);
    const auto beats = juce::jmax (0.125f, params.rateBeats);
    const auto depth = clamp01 (params.depth * 0.01f);
    const auto smooth = clamp01 (params.smooth * 0.01f);
    const auto phaseOffset = params.phaseDegrees / 360.0f;

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    for (int i = 0; i < numSamples; ++i)
    {
        float phase;

        if (transport.hostPositionValid && transport.isPlaying)
        {
            phase = (float) std::fmod ((((transport.ppqPosition + (double) i * bpm / (60.0 * currentSampleRate)) / (double) beats) + phaseOffset), 1.0);
            if (phase < 0.0f)
                phase += 1.0f;
        }
        else
        {
            phase = (float) std::fmod (freePhase + phaseOffset, 1.0);
            freePhase += (double) (bpm / 60.0) / ((double) beats * currentSampleRate);
            if (freePhase >= 1.0)
                freePhase -= 1.0;
        }

        const auto sine = std::sin (phase * twoPi);
        const auto square = sine >= 0.0f ? 1.0f : -1.0f;
        const float triangle = 1.0f - 4.0f * std::abs (phase - 0.5f);
        const float saw = 2.0f * phase - 1.0f;
        const float wave = params.wave == 1 ? sine : params.wave == 2 ? triangle
                         : params.wave == 3 ? saw : params.wave == 4 ? square
                         : square * (1.0f - smooth) + sine * smooth;
        const auto pan = wave * depth;
        const auto panPosition = (pan + 1.0f) * 0.5f;
        const auto newLeft = std::cos (panPosition * 0.5f * pi) * juce::MathConstants<float>::sqrt2;
        const auto newRight = std::sin (panPosition * 0.5f * pi) * juce::MathConstants<float>::sqrt2;

        leftGain.setTargetValue (newLeft);
        rightGain.setTargetValue (newRight);

        const auto gL = leftGain.getNextValue();
        const auto gR = rightGain.getNextValue();
        // Panning a mono signal is meaningless; leave it untouched instead of applying gL * gR.
        if (numChannels > 1)
        {
            left[i] *= gL;
            right[i] *= gR;
        }
    }
}

} // namespace drench
