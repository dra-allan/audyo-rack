#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

namespace audyo
{

/**
 * Rack presets are plain XML files with a .audyorack extension stored in a
 * shared user folder:
 *
 *   macOS:   ~/Documents/Audyo Machine/Audyo Rack/Presets
 *   Windows: %USERPROFILE%/Documents/Audyo Machine/Audyo Rack/Presets
 *   Linux:   ~/Documents/Audyo Machine/Audyo Rack/Presets
 *
 * Setting AUDYO_RACK_PRESET_DIR overrides the location (handy for tests and
 * portable installs).
 */
class RackPresetManager
{
public:
    explicit RackPresetManager (juce::File directoryToUse);

    static RackPresetManager createDefault();
    static juce::File getDefaultDirectory();
    static juce::String getFileExtension() { return ".audyorack"; }

    juce::File getDirectory() const { return directory; }

    juce::Array<juce::File> listPresets() const;

    juce::Result save (const juce::String& presetName, const juce::ValueTree& rackState) const;
    juce::Result load (const juce::File& presetFile, juce::ValueTree& rackStateOut) const;

private:
    juce::File directory;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackPresetManager)
};

} // namespace audyo
