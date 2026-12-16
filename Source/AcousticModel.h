#pragma once

#include <algorithm>

#include <cmath>

// Distance / air response shared by the DSP and the editor's response plot, so
// the curves the UI draws are the exact curves the audio thread applies.
namespace orbitalis::acoustics
{
    constexpr float minAirCutoffHz = 200.0f;
    constexpr float maxAirCutoffHz = 20000.0f;
    // Distance gain is referenced to 1 m; Air's cutoff curve is based on a 20 m
    // reference distance so that the default 3 m orbit is still fairly open.
    constexpr float airCutoffDistance = 20.0f;

    inline float maximumCutoffForRate (double rate)
    {
        return rate > 0 ? std::clamp (float (0.45 * rate), minAirCutoffHz, maxAirCutoffHz) : maxAirCutoffHz;
    }

    inline float airCutoffTarget (float distance, float airAmount, float maximumCutoff)
    {
        const float cutoff = maximumCutoff
                           * std::exp (-distance * airAmount / airCutoffDistance);
        return std::clamp (cutoff, minAirCutoffHz, maximumCutoff);
    }

    inline float distanceGainDb (float distance, float distanceGainDbPerDoubling)
    {
        return -distanceGainDbPerDoubling * std::log2 (std::max (1.0f, distance));
    }

    inline float distanceGainTarget (float distance, float distanceGainDbPerDoubling)
    {
        return std::pow (10.0f, distanceGainDb (distance, distanceGainDbPerDoubling) / 20.0f);
    }
}
