#pragma once

#include "PluginProcessor.h"
#include <juce_core/juce_core.h>
#include <vector>

namespace orbitalis::ui
{
class PresetManager
{
public:
    struct Entry
    {
        juce::String name;
        bool isFactory = false;
        int factoryIndex = -1;
        juce::File file;
    };

    static constexpr const char* extension = ".orbpreset";

    static juce::File getUserPresetsDirectory()
    {
       #if JUCE_MAC
        auto dir = juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                       .getChildFile ("Library/Audio/Presets/G14 Sound/Orbitalis");
       #else
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("G14 Sound/Orbitalis/Presets");
       #endif
        if (! dir.exists())
            dir.createDirectory();
        return dir;
    }

    static std::vector<Entry> scanAll()
    {
        std::vector<Entry> result;
        const auto& factory = OrbitalisAudioProcessor::factoryNames();
        for (int i = 0; i < factory.size(); ++i)
            result.push_back ({ factory[i], true, i, {} });

        const auto dir = getUserPresetsDirectory();
        juce::Array<juce::File> files;
        dir.findChildFiles (files, juce::File::findFiles, false, juce::String ("*") + extension);
        files.sort();
        for (const auto& f : files)
            result.push_back ({ f.getFileNameWithoutExtension(), false, -1, f });
        return result;
    }

    static std::vector<juce::File> scanUserPresets()
    {
        std::vector<juce::File> result;
        const auto dir = getUserPresetsDirectory();
        juce::Array<juce::File> files;
        dir.findChildFiles (files, juce::File::findFiles, false, juce::String ("*") + extension);
        files.sort();
        for (const auto& f : files)
            result.push_back (f);
        return result;
    }

    static juce::File saveUserPreset (const OrbitalisAudioProcessor& processor, const juce::String& rawName)
    {
        auto clean = juce::File::createLegalFileName (rawName.trim());
        if (clean.isEmpty())
            return {};
        auto file = getUserPresetsDirectory().getChildFile (clean + extension);
        if (auto xml = processor.createStateXml())
        {
            xml->setAttribute ("presetName", clean);
            if (xml->writeTo (file))
                return file;
        }
        return {};
    }

    static bool loadUserPreset (OrbitalisAudioProcessor& processor, const juce::File& file)
    {
        if (! file.existsAsFile())
            return false;
        if (auto xml = juce::parseXML (file))
        {
            if (processor.loadStateXml (*xml))
            {
                processor.requestResetFieldState();
                return true;
            }
        }
        return false;
    }

    static bool deleteUserPreset (const juce::File& file)
    {
        return file.existsAsFile() && file.moveToTrash();
    }

    static void revealPresetsFolder()
    {
        getUserPresetsDirectory().revealToUser();
    }
};
}
