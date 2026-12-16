#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "SpeakerLayouts.h"

namespace orbitalis
{
    inline juce::AudioChannelSet outputChannelSetForFormat (int formatIndex)
    {
        switch (static_cast<OutputFormat> (clampOutputFormatIndex (formatIndex)))
        {
            case OutputFormat::stereo:      return juce::AudioChannelSet::stereo();
            case OutputFormat::lcr:         return juce::AudioChannelSet::createLCR();
            case OutputFormat::quad:        return juce::AudioChannelSet::quadraphonic();
            case OutputFormat::surround51:  return juce::AudioChannelSet::create5point1();
            case OutputFormat::surround512: return juce::AudioChannelSet::create5point1point2();
            case OutputFormat::surround514: return juce::AudioChannelSet::create5point1point4();
            case OutputFormat::surround71:  return juce::AudioChannelSet::create7point1();
            case OutputFormat::surround712: return juce::AudioChannelSet::create7point1point2();
            case OutputFormat::surround714: return juce::AudioChannelSet::create7point1point4();
            case OutputFormat::surround716: return juce::AudioChannelSet::create7point1point6();
            case OutputFormat::surround91:
            case OutputFormat::surround912:
            {
                juce::AudioChannelSet set;
                set.addChannel (juce::AudioChannelSet::left);
                set.addChannel (juce::AudioChannelSet::right);
                set.addChannel (juce::AudioChannelSet::centre);
                set.addChannel (juce::AudioChannelSet::LFE);
                set.addChannel (juce::AudioChannelSet::leftSurroundSide);
                set.addChannel (juce::AudioChannelSet::rightSurroundSide);
                set.addChannel (juce::AudioChannelSet::leftSurroundRear);
                set.addChannel (juce::AudioChannelSet::rightSurroundRear);
                set.addChannel (juce::AudioChannelSet::wideLeft);
                set.addChannel (juce::AudioChannelSet::wideRight);

                if (static_cast<OutputFormat> (formatIndex) == OutputFormat::surround912)
                {
                    set.addChannel (juce::AudioChannelSet::topSideLeft);
                    set.addChannel (juce::AudioChannelSet::topSideRight);
                }

                return set;
            }
            case OutputFormat::surround914: return juce::AudioChannelSet::create9point1point4();
            case OutputFormat::surround916: return juce::AudioChannelSet::create9point1point6();
        }

        return juce::AudioChannelSet::create5point1();
    }

    inline int outputFormatIndexForChannelSet (const juce::AudioChannelSet& set)
    {
        // Bus negotiation and prepareToPlay warm this cache before processing.
        // Avoid constructing up to 14 channel sets per audio block.
        static const auto layouts = []
        {
            std::array<juce::AudioChannelSet, numOutputFormats> result {};
            for (int i = 0; i < numOutputFormats; ++i)
                result[static_cast<std::size_t> (i)] = outputChannelSetForFormat (i);
            return result;
        }();

        for (int i = 0; i < numOutputFormats; ++i)
            if (set == layouts[static_cast<std::size_t> (i)])
                return i;

        return -1;
    }

    // The host layout is compact (channels 0..N-1), so the summary is simply 1..N.
    inline juce::String formatChannelSummary (int formatIndex)
    {
        const auto& info = getOutputFormatInfo (formatIndex);
        return juce::String ("1-") + juce::String (info.speakerCount);
    }
}
