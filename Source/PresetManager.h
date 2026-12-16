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

    //==========================================================================
    // Standalone UFI Force Field Presets (~/Library/Audio/Presets/G14 Sound/Orbitalis/Field Presets)
    //==========================================================================
    static constexpr const char* fieldExtension = ".orbfield";

    static juce::File getFieldPresetsDirectory()
    {
        auto dir = getUserPresetsDirectory().getChildFile ("Field Presets");
        if (! dir.exists())
            dir.createDirectory();
        return dir;
    }

    static std::vector<juce::File> scanUserFieldPresets()
    {
        std::vector<juce::File> result;
        const auto dir = getFieldPresetsDirectory();
        juce::Array<juce::File> files;
        dir.findChildFiles (files, juce::File::findFiles, false, juce::String ("*") + fieldExtension);
        files.sort();
        for (const auto& f : files)
            result.push_back (f);
        return result;
    }

    static juce::File saveUserFieldPreset (const orbitalis::MotionStack& stack, const juce::String& rawName)
    {
        auto clean = juce::File::createLegalFileName (rawName.trim());
        if (clean.isEmpty())
            return {};

        auto xml = std::make_unique<juce::XmlElement> ("OrbitalisFieldPreset");
        xml->setAttribute ("version", 1);
        xml->setAttribute ("name", clean);
        xml->setAttribute ("nextId", stack.nextId);

        for (int i = 0; i < stack.count; ++i)
        {
            const auto& m = stack.modifiers[(size_t) i];
            auto* el = xml->createNewChildElement ("Modifier");
            el->setAttribute ("id", m.id);
            el->setAttribute ("enabled", m.enabled);
            el->setAttribute ("type", static_cast<int> (m.type));
            el->setAttribute ("energy", m.energyAmount);

            switch (m.type)
            {
                case orbitalis::ModifierType::wind:
                    el->setAttribute ("vx", m.velocityX);
                    el->setAttribute ("vy", m.velocityY);
                    el->setAttribute ("vz", m.velocityZ);
                    el->setAttribute ("ax", m.accelerationX);
                    el->setAttribute ("ay", m.accelerationY);
                    el->setAttribute ("az", m.accelerationZ);
                    break;
                case orbitalis::ModifierType::vortex:
                    el->setAttribute ("centerX", m.vortexCenterX);
                    el->setAttribute ("centerZ", m.vortexCenterZ);
                    el->setAttribute ("radius", m.vortexRadius);
                    el->setAttribute ("spin", m.vortexSpin);
                    el->setAttribute ("grip", m.vortexGrip);
                    el->setAttribute ("pull", m.vortexPull);
                    break;
                case orbitalis::ModifierType::tether:
                    el->setAttribute ("anchorX", m.tetherAnchorX);
                    el->setAttribute ("anchorY", m.tetherAnchorY);
                    el->setAttribute ("anchorZ", m.tetherAnchorZ);
                    el->setAttribute ("stiffness", m.tetherStiffness);
                    el->setAttribute ("damping", m.tetherDamping);
                    break;
                case orbitalis::ModifierType::turbulence:
                    el->setAttribute ("amount", m.turbulenceAmount);
                    el->setAttribute ("rate", m.turbulenceRate);
                    break;
                case orbitalis::ModifierType::random:
                    el->setAttribute ("amount", m.randomAmount);
                    el->setAttribute ("rate", m.randomRate);
                    break;
            }
        }

        auto file = getFieldPresetsDirectory().getChildFile (clean + fieldExtension);
        return xml->writeTo (file) ? file : juce::File();
    }

    static bool loadUserFieldPreset (const juce::File& file, orbitalis::MotionStack& outStack)
    {
        if (! file.existsAsFile())
            return false;
        auto xml = juce::parseXML (file);
        if (xml == nullptr || ! xml->hasTagName ("OrbitalisFieldPreset"))
            return false;

        orbitalis::MotionStack stack;
        stack.nextId = juce::jmax (1, xml->getIntAttribute ("nextId", 1));

        for (int i = 0; i < xml->getNumChildElements() && stack.count < orbitalis::maxModifiers; ++i)
        {
            auto* el = xml->getChildElement (i);
            if (el == nullptr || ! el->hasTagName ("Modifier"))
                continue;

            orbitalis::MotionModifier m;
            m.id = juce::jmax (1, el->getIntAttribute ("id", stack.nextId++));
            m.enabled = el->getBoolAttribute ("enabled", true);
            const int t = juce::jlimit (0, 4, el->getIntAttribute ("type", 0));
            m.type = static_cast<orbitalis::ModifierType> (t);
            m.energyAmount = static_cast<float> (el->getDoubleAttribute ("energy", 0.0));

            switch (m.type)
            {
                case orbitalis::ModifierType::wind:
                    m.velocityX = static_cast<float> (el->getDoubleAttribute ("vx", 0.0));
                    m.velocityY = static_cast<float> (el->getDoubleAttribute ("vy", 0.0));
                    m.velocityZ = static_cast<float> (el->getDoubleAttribute ("vz", 0.0));
                    m.accelerationX = static_cast<float> (el->getDoubleAttribute ("ax", 0.0));
                    m.accelerationY = static_cast<float> (el->getDoubleAttribute ("ay", 0.0));
                    m.accelerationZ = static_cast<float> (el->getDoubleAttribute ("az", 0.0));
                    break;
                case orbitalis::ModifierType::vortex:
                    m.vortexCenterX = static_cast<float> (el->getDoubleAttribute ("centerX", 0.0));
                    m.vortexCenterZ = static_cast<float> (el->getDoubleAttribute ("centerZ", 0.0));
                    m.vortexRadius = static_cast<float> (el->getDoubleAttribute ("radius", 10.0));
                    m.vortexSpin = static_cast<float> (el->getDoubleAttribute ("spin", 0.5));
                    m.vortexGrip = static_cast<float> (el->getDoubleAttribute ("grip", 2.0));
                    m.vortexPull = static_cast<float> (el->getDoubleAttribute ("pull", 0.0));
                    break;
                case orbitalis::ModifierType::tether:
                    m.tetherAnchorX = static_cast<float> (el->getDoubleAttribute ("anchorX", 0.0));
                    m.tetherAnchorY = static_cast<float> (el->getDoubleAttribute ("anchorY", 0.0));
                    m.tetherAnchorZ = static_cast<float> (el->getDoubleAttribute ("anchorZ", 0.0));
                    m.tetherStiffness = static_cast<float> (el->getDoubleAttribute ("stiffness", 5.0));
                    m.tetherDamping = static_cast<float> (el->getDoubleAttribute ("damping", 5.0));
                    break;
                case orbitalis::ModifierType::turbulence:
                    m.turbulenceAmount = static_cast<float> (el->getDoubleAttribute ("amount", 0.5));
                    m.turbulenceRate = static_cast<float> (el->getDoubleAttribute ("rate", 0.5));
                    break;
                case orbitalis::ModifierType::random:
                    m.randomAmount = static_cast<float> (el->getDoubleAttribute ("amount", 0.5));
                    m.randomRate = static_cast<float> (el->getDoubleAttribute ("rate", 0.5));
                    break;
            }

            stack.modifiers[(size_t) stack.count++] = m;
            stack.nextId = juce::jmax (stack.nextId, m.id + 1);
        }

        outStack = stack;
        return true;
    }

    static bool deleteUserFieldPreset (const juce::File& file)
    {
        return file.existsAsFile() && file.moveToTrash();
    }

    static void revealFieldPresetsFolder()
    {
        getFieldPresetsDirectory().revealToUser();
    }
};
}
