#pragma once

#include "SpeakerLayouts.h"

namespace orbitalis
{
class SpatialPanner
{
public:
    using Gains = std::array<float, maxOutputChannels>;
    void configure (int formatIndex) noexcept;
    void render (float x, float y, float z, Gains& gains) const noexcept;

private:
    struct PannerSpeaker
    {
        float azimuthDegrees = 0.0f;
        int channel = 0;
    };

    struct PannerLayout
    {
        int formatIndex = orbitalis::defaultOutputFormatIndex;
        std::array<PannerSpeaker, orbitalis::maxOutputChannels> bed {};
        int bedCount = 0;
        std::array<PannerSpeaker, orbitalis::maxOutputChannels> height {};
        int heightCount = 0;
    };

    PannerLayout pannerLayout;
};
}
