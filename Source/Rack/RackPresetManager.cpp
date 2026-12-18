#include "RackPresetManager.h"

namespace audyo
{

RackPresetManager::RackPresetManager (juce::File directoryToUse)
    : directory (std::move (directoryToUse))
{
}

juce::File RackPresetManager::getDefaultDirectory()
{
    const auto envOverride = juce::SystemStats::getEnvironmentVariable ("AUDYO_RACK_PRESET_DIR", {});
    if (envOverride.isNotEmpty())
        return juce::File (envOverride);

    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Audyo Machine")
        .getChildFile ("Audyo Rack")
        .getChildFile ("Presets");
}

RackPresetManager RackPresetManager::createDefault()
{
    return RackPresetManager (getDefaultDirectory());
}

juce::Array<juce::File> RackPresetManager::listPresets() const
{
    juce::Array<juce::File> result;
    if (! directory.isDirectory())
        return result;

    for (const auto& entry : juce::RangedDirectoryIterator (directory, false, "*" + getFileExtension(),
                                                            juce::File::findFiles))
        result.add (entry.getFile());

    std::sort (result.begin(), result.end(), [] (const juce::File& a, const juce::File& b) {
        return a.getFileName().compareNatural (b.getFileName()) < 0;
    });

    return result;
}

juce::Result RackPresetManager::save (const juce::String& presetName, const juce::ValueTree& rackState) const
{
    const auto trimmed = presetName.trim();
    if (trimmed.isEmpty())
        return juce::Result::fail ("Preset name is empty");

    const auto safeName = juce::File::createLegalFileName (trimmed);
    if (safeName.isEmpty())
        return juce::Result::fail ("Preset name is not usable as a file name");

    const auto createResult = directory.createDirectory();
    if (createResult.failed())
        return createResult;

    juce::ValueTree stateToWrite = rackState.createCopy();
    if (! stateToWrite.hasType ("AUDYORACK"))
        return juce::Result::fail ("Rack state is not an AUDYORACK tree");

    stateToWrite.setProperty ("name", trimmed, nullptr);
    stateToWrite.setProperty ("presetVersion", 1, nullptr);

    auto xml = stateToWrite.createXml();
    if (xml == nullptr)
        return juce::Result::fail ("Could not serialise rack state");

    const auto file = directory.getChildFile (safeName + getFileExtension());
    if (! xml->writeTo (file))
        return juce::Result::fail ("Could not write " + file.getFullPathName());

    return juce::Result::ok();
}

juce::Result RackPresetManager::load (const juce::File& presetFile, juce::ValueTree& rackStateOut) const
{
    if (! presetFile.existsAsFile())
        return juce::Result::fail ("Preset file not found: " + presetFile.getFullPathName());

    auto xml = juce::XmlDocument::parse (presetFile);
    if (xml == nullptr)
        return juce::Result::fail ("Preset file is not valid XML");

    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid() || ! state.hasType ("AUDYORACK"))
        return juce::Result::fail ("Not an Audyo Rack preset");

    rackStateOut = std::move (state);
    return juce::Result::ok();
}

} // namespace audyo
