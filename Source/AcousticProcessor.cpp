#include "AcousticModel.h"
#include "AcousticProcessor.h"
#include <cmath>
#include <algorithm>
namespace orbitalis {
namespace {
constexpr double twoPi=6.283185307179586;
    constexpr double speedOfSound = 343.0;
    constexpr double maxAudioDistance = 100.0;
    constexpr double maxDopplerAmount = 2.0;
}
void AcousticProcessor::prepare(double rate)
{
    currentSampleRate=rate;
    int size=8;
    while(size<rate*(maxDopplerAmount*maxAudioDistance/speedOfSound+0.11)+4) size*=2;
    for(auto& line:history) line.assign(static_cast<std::size_t>(size),0);
    mask=size-1;
    head=0;
    voices={};
    pole=1-std::exp(-1/(rate*0.005));
    for (size_t n=1; n<gainBlend.size(); ++n)
    {
        gainBlend[n] = float (-std::expm1 (-double(n)/(rate*0.015)));
        cutoffBlend[n] = float (-std::expm1 (-double(n)/(rate*0.020)));
    }
    maximumAirCutoff=acoustics::maximumCutoffForRate (rate);
}
float AcousticProcessor::push (float left, float right, InputMode mode) noexcept
{
    head = (head + 1) & mask;
    const auto index = static_cast<std::size_t> (head);
    const float even = mode == InputMode::sum ? 0.5f * (left + right) : left;
    const float odd = mode == InputMode::split ? right : even;
    history[0][index] = even;
    history[1][index] = odd;
    return std::max (std::abs (even), std::abs (odd));
}

float AcousticProcessor::process(int i,float distance,float dopplerAmount,float offset,float distanceGainDb,float airAmount)
{
    beginRamp (i, distance, dopplerAmount, offset, distanceGainDb, airAmount, 1);
    return read (i);
}

void AcousticProcessor::beginRamp (int i, float distance, float amount, float offset,
                                    float loss, float air, int length)
{
    auto& v = voices[(size_t) i];
    const double d = distance <= 90 ? distance : 90 + 10 * std::tanh ((distance - 90.0) / 10);
    const double target = std::clamp (amount*d/speedOfSound*currentSampleRate + offset, 0., double(mask-6));
    const float gain = acoustics::distanceGainTarget (distance, loss);
    const float cutoff = acoustics::airCutoffTarget (distance, air, maximumAirCutoff);
    const float inv = 1.f / float (length);
    const bool first = v.delay < 0;
    if (first)
    {
        v.delay = v.target = target;
        v.smoothedAirGain = gain;
        v.smoothedAirCutoff = cutoff;
    }
    v.delayStep = (target - v.target) / length;
    v.gainStep = (gain - v.smoothedAirGain) * gainBlend[(size_t)length] * inv;
    const float next = v.smoothedAirCutoff + (cutoff - v.smoothedAirCutoff) * cutoffBlend[(size_t)length];
    v.cutoffStep = (next - v.smoothedAirCutoff) * inv;
    // Move both poles to zero at bypass. No parallel dry path.
    const float coefficient = 1.f - std::min (1.f, air * 100.f)
                              * float (std::exp (-twoPi * next / currentSampleRate));
    if (first) v.coefficient = coefficient;
    v.coefficientStep = (coefficient - v.coefficient) * inv;
}

float AcousticProcessor::read (int i) noexcept
{
    auto& voice = voices[(size_t) i];
    voice.target += voice.delayStep;
    // Limit extreme automation steps so the read pointer never runs backwards.
    const double change=std::clamp(pole*(voice.target-voice.delay),-0.95,0.95);
    voice.delay+=change;
    voice.ratio=1-change;
    float processedSample = 0.0f;
    if (quality == DopplerQuality::linear)
    {
        const int start = std::max (0, int (voice.delay));
        const double x = voice.delay - start;
        const auto t0 = history[i & 1][static_cast<std::size_t> ((head - start) & mask)];
        const auto t1 = history[i & 1][static_cast<std::size_t> ((head - start - 1) & mask)];
        processedSample = static_cast<float> (t0 + x * (t1 - t0));
    }
    else if (quality == DopplerQuality::high)
    {
        // Causal six-tap Lagrange stencil (5th-order polynomial exactness).
        const int start = std::max (0, int (voice.delay) - 2);
        const double x = voice.delay - start;
        auto tap = [&](int j) { return history[i & 1][static_cast<std::size_t> ((head - start - j) & mask)]; };
        const double x0 = x, x1 = x - 1.0, x2 = x - 2.0, x3 = x - 3.0, x4 = x - 4.0, x5 = x - 5.0;
        const double w0 = -(x1 * x2 * x3 * x4 * x5) / 120.0;
        const double w1 =  (x0 * x2 * x3 * x4 * x5) / 24.0;
        const double w2 = -(x0 * x1 * x3 * x4 * x5) / 12.0;
        const double w3 =  (x0 * x1 * x2 * x4 * x5) / 12.0;
        const double w4 = -(x0 * x1 * x2 * x3 * x5) / 24.0;
        const double w5 =  (x0 * x1 * x2 * x3 * x4) / 120.0;
        processedSample = static_cast<float> (tap(0) * w0 + tap(1) * w1 + tap(2) * w2
                                            + tap(3) * w3 + tap(4) * w4 + tap(5) * w5);
    }
    else
    {
        // Causal four-tap Lagrange stencil, shifted at zero delay.
        const int start=std::max(0,int(voice.delay)-1);
        const double x=voice.delay-start;
        auto tap=[&](int j){return history[i&1][static_cast<std::size_t>((head-start-j)&mask)];};
        processedSample=float(-tap(0)*(x-1)*(x-2)*(x-3)/6+tap(1)*x*(x-2)*(x-3)/2
                           -tap(2)*x*(x-1)*(x-3)/2+tap(3)*x*(x-1)*(x-2)/6);
    }
    voice.smoothedAirGain += voice.gainStep;
    voice.smoothedAirCutoff += voice.cutoffStep;
    voice.coefficient += voice.coefficientStep;
    voice.airLowpassState1 += voice.coefficient * (processedSample - voice.airLowpassState1);
    voice.airLowpassState2 += voice.coefficient * (voice.airLowpassState1 - voice.airLowpassState2);
    return voice.airLowpassState2 * voice.smoothedAirGain;
}
}
