#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Rack/ModuleRegistry.h"

namespace audyo
{

AudyoRackAudioProcessor::AudyoRackAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    registerBuiltInModules (ModuleRegistry::getInstance());
}

AudyoRackAudioProcessor::~AudyoRackAudioProcessor() = default;

void AudyoRackAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void AudyoRackAudioProcessor::releaseResources()
{
    engine.releaseResources();
}

bool AudyoRackAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& output = layouts.getMainOutputChannelSet();
    const auto& input = layouts.getMainInputChannelSet();

    if (input != output)
        return false;

    return input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo();
}

void AudyoRackAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    ProcessContext context;
    context.sampleRate = getSampleRate();
    context.bpm = 120.0;

    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            if (const auto bpm = position->getBpm())
                if (*bpm > 0.0)
                    context.bpm = *bpm;

            if (const auto ppq = position->getPpqPosition())
            {
                context.ppqPosition = *ppq;
                context.hostPositionValid = true;
            }

            if (const auto timeSamples = position->getTimeInSamples())
                context.samplePosition = (double) *timeSamples;

            context.isPlaying = position->getIsPlaying();
        }
    }

    engine.process (buffer, context);
}

juce::AudioProcessorEditor* AudyoRackAudioProcessor::createEditor()
{
    return new AudyoRackEditor (*this);
}

void AudyoRackAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = engine.createState();

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AudyoRackAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid())
        return;

    restoreRackState (state);
}

juce::File AudyoRackAudioProcessor::getPresetDirectory() const
{
    return RackPresetManager::getDefaultDirectory();
}

juce::String AudyoRackAudioProcessor::savePreset (const juce::String& presetName)
{
    const auto result = getPresetManager().save (presetName, engine.createState());
    return result.failed() ? result.getErrorMessage() : juce::String();
}

juce::String AudyoRackAudioProcessor::loadPresetFile (const juce::File& presetFile)
{
    juce::ValueTree state;
    const auto result = getPresetManager().load (presetFile, state);
    if (result.failed())
        return result.getErrorMessage();

    if (! restoreRackState (state))
        return "Could not apply preset: no compatible modules found";

    return {};
}

bool AudyoRackAudioProcessor::restoreRackState (const juce::ValueTree& state)
{
    const auto factory = [] (const juce::String& typeId) {
        return ModuleRegistry::getInstance().create (typeId);
    };

    const bool ok = engine.restoreState (state, factory);
    if (ok)
        sendChangeMessage();

    return ok;
}

} // namespace audyo

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new audyo::AudyoRackAudioProcessor();
}
