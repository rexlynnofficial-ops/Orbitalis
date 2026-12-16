#include "SpatialPanner.h"

#include <algorithm>
#include <cmath>

namespace orbitalis
{
void SpatialPanner::configure (int formatIndex) noexcept
{
    pannerLayout = PannerLayout {};
    pannerLayout.formatIndex = orbitalis::clampOutputFormatIndex (formatIndex);

    const auto& info = orbitalis::getOutputFormatInfo (pannerLayout.formatIndex);

    for (int i = 0; i < info.speakerCount; ++i)
    {
        const auto& speaker = info.speakers[(std::size_t) i];

        if (speaker.isLfe)
            continue;

        PannerSpeaker entry { speaker.azimuthDegrees, speaker.channel };

        if (speaker.isHeight)
        {
            if (pannerLayout.heightCount < orbitalis::maxOutputChannels)
                pannerLayout.height[(std::size_t) pannerLayout.heightCount++] = entry;
        }
        else if (pannerLayout.bedCount < orbitalis::maxOutputChannels)
        {
            pannerLayout.bed[(std::size_t) pannerLayout.bedCount++] = entry;
        }
    }

    const auto byAzimuth = [] (const PannerSpeaker& a, const PannerSpeaker& b)
    {
        return a.azimuthDegrees < b.azimuthDegrees;
    };

    std::sort (pannerLayout.bed.begin(),
               pannerLayout.bed.begin() + pannerLayout.bedCount,
               byAzimuth);
    std::sort (pannerLayout.height.begin(),
               pannerLayout.height.begin() + pannerLayout.heightCount,
               byAzimuth);
}

void SpatialPanner::render (float x, float y, float z, Gains& gains) const noexcept
{
    constexpr float halfPi = 1.5707963267948966f;
    gains.fill (0.0f);
    const double horizontal = std::hypot (static_cast<double> (x), static_cast<double> (z));
    const float azimuth = horizontal > 0.0
        ? static_cast<float> (std::atan2 (static_cast<double> (x), static_cast<double> (z)) * (90.0 / halfPi))
        : 0.0f;
    const float elevation = y > 0.0f && pannerLayout.heightCount > 0
        ? static_cast<float> (std::atan2 (static_cast<double> (y), horizontal)) : 0.0f;
    float heightMix = std::min (1.0f, elevation / (halfPi * 0.5f));

    // Side tops reach full power at 45 degrees only on their own axis.
    if (pannerLayout.heightCount == 2 && horizontal > 0)
    {
        const float side = float(std::abs(x) / horizontal);
        heightMix = elevation / halfPi + side * side * (heightMix - elevation / halfPi);
    }
    const float bedGain = std::cos (heightMix * halfPi);
    const float heightGain = std::sin (heightMix * halfPi);

    // A ring panner works for any number of speakers around the listener. The
    // two-speaker stereo and top-side cases still behave correctly because the
    // front and rear arcs each interpolate between the same pair.
    const auto panRing = [&] (const auto* speakers, int count, float azimuthDegrees, float scale)
    {
        if (count <= 0 || scale <= 0.0f)
            return;

        if (count == 1)
        {
            gains[(std::size_t) speakers[0].channel] += scale;
            return;
        }

        float angle = std::fmod (azimuthDegrees, 360.0f);
        if (angle < 0.0f)
            angle += 360.0f;
        if (angle >= 360.0f)
            angle = 0.0f;

        for (int i = 0; i < count; ++i)
        {
            const float start = speakers[static_cast<std::size_t>(i)].azimuthDegrees;
            const float end = (i + 1 < count) ? speakers[i + 1].azimuthDegrees
                                              : speakers[0].azimuthDegrees + 360.0f;

            // Keep the wrapped comparison in double. Rounding a float just
            // below 90 to 450 would otherwise miss both adjacent sectors.
            const double wrappedAngle = static_cast<double> (angle) + 360.0;
            const bool inside = angle >= start && angle < end;
            const bool insideWrapped = end > 360.0f && wrappedAngle >= start && wrappedAngle < end;

            if (inside || insideWrapped)
            {
                const double matchedAngle = inside ? angle : wrappedAngle;
                const float position = static_cast<float> ((matchedAngle - start) / (end - start));
                const int next = (i + 1) % count;

                gains[(std::size_t) speakers[static_cast<std::size_t>(i)].channel] += scale
                    * std::cos (position * halfPi);
                gains[(std::size_t) speakers[next].channel] += scale
                    * std::sin (position * halfPi);
                return;
            }
        }
    };

    panRing (pannerLayout.bed.data(), pannerLayout.bedCount, azimuth, bedGain);
    panRing (pannerLayout.height.data(), pannerLayout.heightCount, azimuth, heightGain);

    // At the zenith all azimuths meet. Blend toward equal top gains above
    // the speaker ring, then normalise to keep the source power constant.
    if (elevation > halfPi * 0.5f)
    {
        const float blend = std::min (1.0f, elevation * (2.0f / halfPi) - 1.0f);
        const float uniform = blend / std::sqrt (static_cast<float> (pannerLayout.heightCount));
        float power = 0.0f;
        for (int i = 0; i < pannerLayout.heightCount; ++i)
        {
            auto& gain = gains[static_cast<std::size_t> (pannerLayout.height[static_cast<std::size_t>(i)].channel)];
            gain = gain * (1.0f - blend) + uniform;
            power += gain * gain;
        }
        const float scale = heightGain / std::sqrt (power);
        for (int i = 0; i < pannerLayout.heightCount; ++i)
            gains[static_cast<std::size_t> (pannerLayout.height[static_cast<std::size_t>(i)].channel)] *= scale;
    }
}
}
