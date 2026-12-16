#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>

namespace orbitalis::ui
{
struct UserSettings
{
    int theme = 0;            // 0=Titanium, 1=Silver CNC, 2=Graphite, 3=Champagne
    int gridDensity = 1;      // 0=Low, 1=Medium, 2=High
    int dopplerQuality = 1;   // 0=Linear, 1=Cubic (4-tap), 2=HQ (6-tap)
    int midiChannel = 0;      // 0=Omni, 1..16 (MIDI CC Learn)
    bool showParticleLabels = false;

    // 0 means use the built-in high-contrast palette for the active theme.
    juce::uint32 primaryParticleArgb = 0;
    juce::uint32 swarmParticleArgb = 0;
    juce::uint32 bedSpeakerArgb = 0;
    juce::uint32 heightSpeakerArgb = 0;

    static juce::PropertiesFile::Options fileOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Orbitalis";
        o.folderName = "G14 Sound";
        o.filenameSuffix = "settings";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }

    static UserSettings load()
    {
        UserSettings s;
        juce::PropertiesFile props (fileOptions());
        s.theme = juce::jlimit (0, 3, props.getIntValue ("theme", 0));
        s.gridDensity = juce::jlimit (0, 2, props.getIntValue ("gridDensity", 1));
        s.dopplerQuality = juce::jlimit (0, 2, props.getIntValue ("dopplerQuality", 1));
        s.midiChannel = juce::jlimit (0, 16, props.getIntValue ("midiChannel", 0));
        s.showParticleLabels = props.getBoolValue ("showParticleLabels", false);
        s.primaryParticleArgb = static_cast<juce::uint32> (props.getValue ("primaryParticleArgb", "0").getHexValue32());
        s.swarmParticleArgb = static_cast<juce::uint32> (props.getValue ("swarmParticleArgb", "0").getHexValue32());
        s.bedSpeakerArgb = static_cast<juce::uint32> (props.getValue ("bedSpeakerArgb", "0").getHexValue32());
        s.heightSpeakerArgb = static_cast<juce::uint32> (props.getValue ("heightSpeakerArgb", "0").getHexValue32());
        return s;
    }

    void save() const
    {
        juce::PropertiesFile props (fileOptions());
        props.setValue ("theme", theme);
        props.setValue ("gridDensity", gridDensity);
        props.setValue ("dopplerQuality", dopplerQuality);
        props.setValue ("midiChannel", midiChannel);
        props.setValue ("showParticleLabels", showParticleLabels);
        props.setValue ("primaryParticleArgb", juce::String::toHexString (static_cast<int> (primaryParticleArgb)));
        props.setValue ("swarmParticleArgb", juce::String::toHexString (static_cast<int> (swarmParticleArgb)));
        props.setValue ("bedSpeakerArgb", juce::String::toHexString (static_cast<int> (bedSpeakerArgb)));
        props.setValue ("heightSpeakerArgb", juce::String::toHexString (static_cast<int> (heightSpeakerArgb)));
        props.saveIfNeeded();
    }

    void resetColours() noexcept
    {
        primaryParticleArgb = 0;
        swarmParticleArgb = 0;
        bedSpeakerArgb = 0;
        heightSpeakerArgb = 0;
    }

    juce::Colour primaryParticleColour() const noexcept
    {
        // Tonsturm SpinTracer-inspired pure solid blue so particles pop unmistakably
        // against neutral slate speakers and warm-amber force fields.
        return primaryParticleArgb != 0 ? juce::Colour (primaryParticleArgb) : juce::Colour (0xff258effu);
    }

    juce::Colour swarmParticleColour() const noexcept
    {
        // Cohesive pure blue for swarm particles.
        return swarmParticleArgb != 0 ? juce::Colour (swarmParticleArgb) : juce::Colour (0xff3b9effu);
    }

    juce::Colour bedSpeakerColour (juce::Colour fallback) const noexcept
    {
        return bedSpeakerArgb != 0 ? juce::Colour (bedSpeakerArgb) : fallback;
    }

    juce::Colour heightSpeakerColour (juce::Colour fallback) const noexcept
    {
        return heightSpeakerArgb != 0 ? juce::Colour (heightSpeakerArgb) : fallback;
    }
};
}
