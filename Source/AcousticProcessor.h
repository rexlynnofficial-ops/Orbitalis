#pragma once
#include "MotionTypes.h"
#include <vector>
namespace orbitalis {
// Stable host/UI choice indices. Mono inputs always use channel one.
enum class InputMode : int { mono = 0, sum = 1, split = 2 };
enum class DopplerQuality : int { linear = 0, cubic = 1, high = 2 };

constexpr InputMode effectiveInputMode (int index, int channels) noexcept
{
    if (channels < 2) return InputMode::mono;
    if (index == 2) return InputMode::split;
    return index == 1 ? InputMode::sum : InputMode::mono;
}

class AcousticProcessor {
public:
    struct Voice {
        double delay=-1, ratio=1, target=0, delayStep=0;
        float gainStep=0, cutoffStep=0, coefficient=1, coefficientStep=0;
        float smoothedAirGain=1, smoothedAirCutoff=20000, airLowpassState1=0, airLowpassState2=0;
    };
    void prepare(double rate);
    void setInterpolationQuality (DopplerQuality q) noexcept { quality = q; }
    DopplerQuality getInterpolationQuality() const noexcept { return quality; }
    void reset(int i) { voices[static_cast<std::size_t>(i)]={}; }
    const Voice& meter(int i) const { return voices[static_cast<std::size_t>(i)]; }
    // Returns the detector peak of the routed input.
    float push (float left, float right, InputMode mode) noexcept;
    void beginRamp (int i, float distance, float amount, float offset, float loss, float air, int length);
    float read (int i) noexcept;
    float process(int i,float distance,float dopplerAmount,float offset,float distanceGainDb,float airAmount);
private:
    std::array<Voice,maxParticles> voices {};
    std::array<std::vector<float>,2> history;
    int mask=0, head=0;
    double currentSampleRate=48000, pole=0;
    std::array<float,17> gainBlend {}, cutoffBlend {};
    float maximumAirCutoff=0;
    DopplerQuality quality = DopplerQuality::cubic;
};
}
