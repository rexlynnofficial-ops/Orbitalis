#include "MotionEngine.h"
#include <cmath>
#include <algorithm>
namespace orbitalis {
namespace {
    constexpr float energyDetectorAttackSeconds = 0.001f;
    constexpr float energyDetectorReleaseSeconds = 0.03f;
    constexpr float energyTriggerTailReleases = 7.0f;

constexpr double twoPi=6.283185307179586;
template<class T> T limit(T lo,T hi,T x) { return std::clamp(x,lo,hi); }
    std::uint32_t nextRandom (std::uint32_t& state)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    float randomSigned (std::uint32_t& state)
    {
        const auto value = nextRandom (state) >> 8;
        return static_cast<float> (value) * (2.0f / 16777215.0f) - 1.0f;
    }

    std::uint32_t seedForId (int id, int voice = 0)
    {
        auto seed = static_cast<std::uint32_t> (id) * 2654435761u + 0x9E3779B9u;

        if (voice > 0)
        {
            seed ^= static_cast<std::uint32_t> (voice) * 0x85EBCA6Bu + 0xC2B2AE35u;
            seed ^= seed >> 16;
            seed *= 0x7FEB352Du;
            seed ^= seed >> 15;
        }

        return seed == 0 ? 1u : seed;
    }

    // Deterministic per-voice spread point inside the unit ball.
    std::array<float, 3> spreadPointForVoice (int voice)
    {
        auto state = seedForId (0x51A7, voice + 1);

        for (int attempt = 0; attempt < 8; ++attempt)
        {
            const float x = randomSigned (state);
            const float y = randomSigned (state);
            const float z = randomSigned (state);
            const float lengthSquared = x * x + y * y + z * z;

            if (lengthSquared <= 1.0f)
                return { x, y, z };
        }

        return { 0.0f, 0.0f, 0.0f };
    }

    float spreadUnitForVoice (int voice, int salt)
    {
        auto state = seedForId (salt, voice + 1);
        return randomSigned (state) * 0.5f + 0.5f;
    }


}
void MotionEngine::setControls (const Controls& controls, bool initialise) noexcept
{
    targetControls = controls;
    if (initialise)
    {
        currentControls = controls;
        rangeMix = controls.range > 0 ? 1.f : 0.f;
        speedMix = controls.speed > 0 ? 1.f : 0.f;
    }
}

void MotionEngine::setMotionTriggerMode (MotionTriggerMode mode) noexcept
{
    if (triggerMode == mode)
        return;
    triggerMode = mode;
    if (triggerMode == MotionTriggerMode::free)
    {
        motionActive = true;
        motionTailElapsed = 0.0f;
    }
    else
    {
        motionActive = false;
        levelTriggerArmed = true;
        motionTailElapsed = 0.0f;
        resetMotionToStart();
    }
}

void MotionEngine::resetMotionToStart() noexcept
{
    orbitPhase = 0.0;
    resetFieldState();
}

void MotionEngine::handleMidiNote (bool isNoteOn, int activeNoteCount) noexcept
{
    midiGateOpen = activeNoteCount > 0;
    if (isNoteOn)
    {
        // Fire the global energy trigger envelope so energy-linked forces respond to MIDI too.
        energyTriggerActive = true;
        energyTriggerElapsed = 0.0f;

        if (triggerMode == MotionTriggerMode::midi || triggerMode == MotionTriggerMode::levelAndMidi)
        {
            resetMotionToStart();
            motionActive = true;
            motionTailElapsed = 0.0f;
        }
    }
}

void MotionEngine::prepare(double rate)
{
    inputLevelEnvelope = 0.0f;
    energyEnvelope = 0.0f;
    energyTriggerElapsed = 0.0f;
    energyTriggerActive = false;
    energyArmed = true;
    levelTriggerArmed = true;
    midiGateOpen = false;
    motionTailElapsed = 0.0f;
    motionActive = (triggerMode == MotionTriggerMode::free);

    currentSampleRate=rate;
    setStep (1);
    orbitPhase=0;
    active=0;
    frames={};
    voices={};
    for (int i = 0; i < modifierRuntimeCount; ++i)
        resetModifierRuntimeState (modifierRuntime[(size_t) i]);

}
void MotionEngine::resetFieldState() noexcept
{
    for(auto& v:voices) { v.fieldPosition={}; v.fieldVelocity={}; v.ready=false; }
}
MotionEngine::ModifierRuntime* MotionEngine::findModifierRuntime (int id,
                                                                                        orbitalis::ModifierType type)
{
    for (int i = 0; i < modifierRuntimeCount; ++i)
    {
        auto& runtime = modifierRuntime[(size_t) i];

        if (runtime.id == id && runtime.type == type)
            return &runtime;
    }

    return nullptr;
}

void MotionEngine::resetNoiseState (NoiseState& noise, int id, int voice)
{
    noise.from.fill (0.0f);
    noise.phase = 0.0f;
    noise.rng = seedForId (id, voice);

    for (int axis = 0; axis < 3; ++axis)
        noise.to[(size_t) axis] = randomSigned (noise.rng);
}

MotionEngine::NoiseSample MotionEngine::advanceNoise (NoiseState& noise, float rate, double dt)
{
    NoiseSample result;

    const float safeRate = limit (0.0f, 10000.0f, rate);
    const float phase = limit (0.0f, 1.0f, noise.phase);
    const float smooth = phase * phase * (3.0f - 2.0f * phase);
    const float derivative = 6.0f * phase * (1.0f - phase);

    for (int axis = 0; axis < 3; ++axis)
    {
        const auto index = static_cast<size_t> (axis);
        const float delta = noise.to[index] - noise.from[index];
        result.value[index] = noise.from[index] + delta * smooth;
        result.velocity[index] = delta * derivative * safeRate;
    }

    noise.phase += safeRate * static_cast<float> (dt);

    while (noise.phase >= 1.0f)
    {
        noise.from = noise.to;

        for (int axis = 0; axis < 3; ++axis)
            noise.to[(size_t) axis] = randomSigned (noise.rng);

        noise.phase -= 1.0f;
    }

    return result;
}

void MotionEngine::resetModifierRuntimeState (ModifierRuntime& runtime)
{
    runtime.current = runtime.target;

    if (runtime.type == orbitalis::ModifierType::random
        || runtime.type == orbitalis::ModifierType::turbulence)
    {
        for (int voice = 0; voice < orbitalis::maxParticles; ++voice)
            resetNoiseState (runtime.noise[(size_t) voice], runtime.id, voice);
    }
}

void MotionEngine::resetVoiceState (VoiceState& voice, int index)
{
    voice.fieldPosition.fill (0.0);
    voice.fieldVelocity.fill (0.0);
    voice.spreadOffset.fill (0.0f);
    voice.phaseOffsetRadians = 0.0;
    voice.timeOffsetSamples = 0.0f;
    voice.levelGain = 1.0f;

    voice.ready=voice.offsetsReady=false;
    (void) index;
}


void MotionEngine::updateVoiceOffsets(int count,float spread,float orbitSpread,float timeSpreadMs,float levelSpreadDb,bool split)
{
    for(int i=active;i<count;++i) resetVoiceState(voices[static_cast<std::size_t>(i)],i);
    active=count;
    for (int voice = 0; voice < count; ++voice)
    {
        auto& state = targets[(size_t) voice];

        if (count <= 1)
        {
            state.spreadOffset.fill (0.0f);
            state.phaseOffsetRadians = 0.0;
            state.timeOffsetSamples = 0.0f;
            state.levelGain = 1.0f;
            continue;
        }

        const auto point = spreadPointForVoice (voice);
        state.spreadOffset = { point[0] * spread, point[1] * spread, point[2] * spread };
        if(split) state.spreadOffset[0] += voice%2 ? 0.2f : -0.2f;
        state.phaseOffsetRadians = static_cast<double> (orbitSpread)
                                 * twoPi * static_cast<double> (voice)
                                 / static_cast<double> (count);
        state.timeOffsetSamples = spreadUnitForVoice (voice, 0x71AE)
                                * timeSpreadMs * 0.001f * static_cast<float> (currentSampleRate);
        // Static split taps use whole samples so differing interpolation phases
        // cannot colour the L/R groups differently. Motion and ramps stay fractional.
        if (split) state.timeOffsetSamples = std::round (state.timeOffsetSamples);
        state.levelGain = std::pow (10.0f,
                                    (spreadUnitForVoice (voice, 0x1E7E) * 2.0f - 1.0f)
                                        * levelSpreadDb * 0.5f / 20.0f);
    }
}

void MotionEngine::applyModifierStackSnapshot (const orbitalis::MotionStack& stack)
{
    std::array<ModifierRuntime, orbitalis::maxModifiers> next {};
    const int count = limit (0, orbitalis::maxModifiers, stack.count);
    int nextCount = 0;
    int fieldCount = 0;

    for (int i = 0; i < count; ++i)
    {
        const auto& source = stack.modifiers[(size_t) i];
        ModifierRuntime runtime;
        runtime.id = source.id;
        runtime.type = source.type;
        runtime.target = source;

        if (auto* existing = findModifierRuntime (source.id, source.type))
        {
            runtime.current = existing->current;
            runtime.noise = existing->noise;
        }
        else
        {
            runtime.current = source;
            resetModifierRuntimeState (runtime);
        }

        if (source.enabled && orbitalis::isFieldType (source.type))
            ++fieldCount;

        next[(size_t) nextCount++] = runtime;
    }

    modifierRuntime = next;
    modifierRuntimeCount = nextCount;

    // A shared field state only has meaning while at least one field is present.
    // Removing the last field returns each particle to its base path; removing one
    // of several fields keeps the existing inertia of the shared state.

    if(fieldCount==0) resetFieldState();
}
void MotionEngine::configureEnergy(int mode,float threshold,float attack,float release)
{
    energyMode=mode;
    energyThresholdDb=threshold;
    energyAttackSeconds=attack;
    energyReleaseSeconds=release;
    energyAttackCoefficient = 1.0f - std::exp (
        -1.0f / (energyAttackSeconds * static_cast<float> (currentSampleRate)));
    energyReleaseCoefficient = 1.0f - std::exp (
        -1.0f / (energyReleaseSeconds * static_cast<float> (currentSampleRate)));
    detectorAttackCoefficient = 1.0f - std::exp (
        -1.0f / (energyDetectorAttackSeconds * static_cast<float> (currentSampleRate)));
    detectorReleaseCoefficient = 1.0f - std::exp (
        -1.0f / (energyDetectorReleaseSeconds * static_cast<float> (currentSampleRate)));
    energyThresholdLinear = std::pow (10.0f, energyThresholdDb / 20.0f);
    followRangeDb = std::max (1.0f, -energyThresholdDb);

}

std::array<float,2> MotionEngine::detect(float absInput, bool meter)
{
    inputLevelEnvelope += (absInput - inputLevelEnvelope)
                        * (absInput > inputLevelEnvelope ? detectorAttackCoefficient
                                                         : detectorReleaseCoefficient);
    const float inputLevelDb = meter || energyMode != 0 ? 20.0f * std::log10 (std::max (1.0e-6f, inputLevelEnvelope)) : -120.f;

    if (energyMode == 0)
    {
        const bool above = inputLevelEnvelope >= energyThresholdLinear;

        if (above)
        {
            if (energyArmed)
            {
                energyTriggerActive = true;
                energyTriggerElapsed = 0.0f;
                energyArmed = false;
            }
        }
        else
        {
            energyArmed = true;
        }

        float envelope = 0.0f;

        if (energyTriggerActive)
        {
            if (energyTriggerElapsed < energyAttackSeconds)
            {
                const float x = energyTriggerElapsed / energyAttackSeconds;
                envelope = x * x * (3.0f - 2.0f * x);
            }
            else
            {
                envelope = std::exp (-(energyTriggerElapsed - energyAttackSeconds)
                                     / energyReleaseSeconds);
            }

            energyTriggerElapsed += static_cast<float> (1.0 / currentSampleRate);

            if (energyTriggerElapsed
                > energyAttackSeconds + energyReleaseSeconds * energyTriggerTailReleases)
            {
                energyTriggerActive = false;
                envelope = 0.0f;
            }
        }

        energyEnvelope = envelope;
    }
    else
    {
        float mapped = 0.0f;

        if (inputLevelDb > energyThresholdDb)
            mapped = limit (0.0f, 1.0f,
                                   (inputLevelDb - energyThresholdDb) / followRangeDb);

        const float coefficient = mapped > energyEnvelope ? energyAttackCoefficient
                                                           : energyReleaseCoefficient;
        energyEnvelope += (mapped - energyEnvelope) * coefficient;
        energyTriggerActive = false;
        energyTriggerElapsed = 0.0f;
        energyArmed = true;
    }

    // Motion Trigger state machine (Level / MIDI / Level+MIDI)
    const bool usesLevel = (triggerMode == MotionTriggerMode::level || triggerMode == MotionTriggerMode::levelAndMidi);
    const bool usesMidi  = (triggerMode == MotionTriggerMode::midi  || triggerMode == MotionTriggerMode::levelAndMidi);

    if (triggerMode == MotionTriggerMode::free)
    {
        motionActive = true;
    }
    else
    {
        const bool levelAbove = inputLevelEnvelope >= energyThresholdLinear;
        if (usesLevel)
        {
            if (levelAbove)
            {
                if (levelTriggerArmed)
                {
                    resetMotionToStart();
                    motionActive = true;
                    motionTailElapsed = 0.0f;
                    levelTriggerArmed = false;
                }
            }
            else
            {
                levelTriggerArmed = true;
            }
        }

        const bool gateHeld = (usesLevel && levelAbove) || (usesMidi && midiGateOpen);
        if (motionActive)
        {
            if (gateHeld)
            {
                motionTailElapsed = 0.0f;
            }
            else
            {
                motionTailElapsed += static_cast<float> (1.0 / currentSampleRate);
                const float tailLimit = std::max (0.02f, energyReleaseSeconds);
                if (motionTailElapsed >= tailLimit)
                {
                    motionActive = false;
                    motionTailElapsed = 0.0f;
                    resetMotionToStart();
                }
            }
        }
    }

    return {inputLevelDb,energyEnvelope};
}

void MotionEngine::finishBlock()
{
    for (int modifierIndex = 0; modifierIndex < modifierRuntimeCount; ++modifierIndex)
        modifierRuntime[(size_t) modifierIndex].current = modifierRuntime[(size_t) modifierIndex].target;

}
MotionEngine::Frame MotionEngine::tick(int voiceIndex,MotionParameters params,float ramp,float energyValue,bool frozen)
{
    auto& voice=voices[static_cast<std::size_t>(voiceIndex)];
    auto& state=frames[static_cast<std::size_t>(voiceIndex)];
    if(frozen && voice.ready) { state.velocity={}; return state; }
    const auto& t=targets[static_cast<std::size_t>(voiceIndex)];
    const float k=voice.offsetsReady?smoothing:1.f;
    voice.offsetsReady=true;
    for(int j=0;j<3;++j) voice.spreadOffset[static_cast<std::size_t>(j)]+=k*(t.spreadOffset[static_cast<std::size_t>(j)]-voice.spreadOffset[static_cast<std::size_t>(j)]);
    voice.phaseOffsetRadians+=k*(t.phaseOffsetRadians-voice.phaseOffsetRadians);
    voice.timeOffsetSamples+=k*(t.timeOffsetSamples-voice.timeOffsetSamples);
    voice.levelGain+=k*(t.levelGain-voice.levelGain);
    voice.ready=true;
    const auto [centerX,centerY,centerZ,radius,orbitRate,azimuthOffset]=params;
    const double omega=twoPi*orbitRate, dt=frozen?0:stepSeconds;
    const auto lerpParameter = [ramp] (float from, float to) noexcept
    {
        return from + (to - from) * ramp;
    };
    // Advance shared controls once per sample, independent of the voice count.
    auto& c = currentControls;
    if (voiceIndex == 0)
    {
        const auto smooth = [this] (float& value, float target)
        {
            value += smoothing * (target - value);
        };
        // Zero is a bypass state, not a limit of zero. Crossfade the effect
        // of switching the limit rather than sweeping it down through zero.
        if (targetControls.range > 0)
            c.range = c.range <= 0 ? targetControls.range : c.range + smoothing * (targetControls.range - c.range);
        smooth (rangeMix, targetControls.range > 0 ? 1.f : 0.f);
        smooth (c.focus, targetControls.focus);
        smooth (c.drag, targetControls.drag);
        if (targetControls.speed > 0)
            c.speed = c.speed <= 0 ? targetControls.speed : c.speed + smoothing * (targetControls.speed - c.speed);
        smooth (speedMix, targetControls.speed > 0 ? 1.f : 0.f);
        c.direction += smoothing * std::remainder (targetControls.direction - c.direction, 360.f);
        axisX = std::sin (c.direction * twoPi / 360);
        axisZ = std::cos (c.direction * twoPi / 360);
        for (size_t i = 0; i < c.strength.size(); ++i)
            smooth (c.strength[i], targetControls.strength[i]);
        c.useForceAxisOverrides = targetControls.useForceAxisOverrides;
        if (c.useForceAxisOverrides)
        {
            for (size_t s = 0; s < automatedForceSlots; ++s)
                for (size_t a = 0; a < 3; ++a)
                    smooth (c.forceAxes[s][a], targetControls.forceAxes[s][a]);
        }
    }
    const bool parked = ! motionActive && ! frozen;
    const double angle = orbitPhase
                       + azimuthOffset * (twoPi / 360.0)
                       + voice.phaseOffsetRadians;
    const double sinAngle = std::sin (angle);
    const double cosAngle = std::cos (angle);

    const std::array<double, 3> basePosition {
        static_cast<double> (centerX) + static_cast<double> (radius) * sinAngle
            + static_cast<double> (voice.spreadOffset[0]),
        static_cast<double> (centerY) + static_cast<double> (voice.spreadOffset[1]),
        static_cast<double> (centerZ) + static_cast<double> (radius) * cosAngle
            + static_cast<double> (voice.spreadOffset[2])
    };
    const std::array<double, 3> baseVelocity {
        parked ? 0.0 : static_cast<double> (radius) * cosAngle * omega,
        0.0,
        parked ? 0.0 : -static_cast<double> (radius) * sinAngle * omega
    };

    if (parked)
    {
        for (size_t index = 0; index < 3; ++index)
        {
            state.position[index] = static_cast<float> (basePosition[index]);
            state.velocity[index] = 0.0f;
        }
        state.levelGain = voice.levelGain;
        state.timeOffsetSamples = voice.timeOffsetSamples;
        return state;
    }

    std::array<double, 3> randomPosition {};
    std::array<double, 3> randomVelocity {};

    // Listener-centred field. Zero range means unlimited. Use the pre-noise
    // position so random offsets do not modulate their own depth.
    float weight = 1;
    if (c.range > 0 || c.focus > 0)
    {
        const double x = basePosition[0] + voice.fieldPosition[0];
        const double y = basePosition[1] + voice.fieldPosition[1];
        const double z = basePosition[2] + voice.fieldPosition[2];
        const double d = std::sqrt (x*x + y*y + z*z);
        if (c.range > 0)
        {
            const double edge = std::clamp ((c.range - d) / (0.25 * c.range), 0., 1.);
            weight = 1.f + rangeMix * (float (edge*edge*(3-2*edge)) - 1.f);
        }
        if (d > 1.e-6 && c.focus > 0)
            weight *= float (1 - 0.5 * c.focus * (1 - (x*axisX + z*axisZ)/d));
    }

    // Random modifiers are evaluated first because the fields act on the
    // particle's actual position, including its current random offset.
    for (int modifierIndex = 0; modifierIndex < modifierRuntimeCount; ++modifierIndex)
    {
        auto& runtime = modifierRuntime[(size_t) modifierIndex];
        if (!runtime.target.enabled) continue;

        if (runtime.type != orbitalis::ModifierType::random)
            continue;

        const float fieldEnergy = lerpParameter (runtime.current.energyAmount,
                                                 runtime.target.energyAmount);
        const float energyGain = weight * c.strength[(size_t) modifierIndex]
                               * ((1.0f - fieldEnergy) + fieldEnergy * energyValue);
        const float amount = lerpParameter (runtime.current.randomAmount,
                                            runtime.target.randomAmount) * energyGain;
        const float rate = lerpParameter (runtime.current.randomRate, runtime.target.randomRate);
        const auto noise = advanceNoise (runtime.noise[(size_t) voiceIndex], rate, dt);

        for (int axis = 0; axis < 3; ++axis)
        {
            const auto index = static_cast<size_t> (axis);
            randomPosition[index] += static_cast<double> (amount) * noise.value[index];
            randomVelocity[index] += static_cast<double> (amount) * noise.velocity[index];
        }
    }

    const std::array<double, 3> fieldEvaluationPosition {
        basePosition[0] + voice.fieldPosition[0] + randomPosition[0],
        basePosition[1] + voice.fieldPosition[1] + randomPosition[1],
        basePosition[2] + voice.fieldPosition[2] + randomPosition[2]
    };

    std::array<double, 3> fieldAcceleration {};
    std::array<double, 3> fieldDrift {};

    // Wind's constant drift is gathered first so the tether and vortex fields
    // see the same relative/total velocity regardless of the list order.
    for (int modifierIndex = 0; modifierIndex < modifierRuntimeCount; ++modifierIndex)
    {
        auto& runtime = modifierRuntime[(size_t) modifierIndex];
        if (!runtime.target.enabled) continue;

        if (runtime.type != orbitalis::ModifierType::wind)
            continue;

        const float fieldEnergy = lerpParameter (runtime.current.energyAmount,
                                                 runtime.target.energyAmount);
        const float energyGain = weight * c.strength[(size_t) modifierIndex]
                               * ((1.0f - fieldEnergy) + fieldEnergy * energyValue);

        const bool useAxis = c.useForceAxisOverrides && modifierIndex < automatedForceSlots;
        const float vx = useAxis ? c.forceAxes[(size_t) modifierIndex][0]
                                 : lerpParameter (runtime.current.velocityX, runtime.target.velocityX);
        const float vy = useAxis ? c.forceAxes[(size_t) modifierIndex][1]
                                 : lerpParameter (runtime.current.velocityY, runtime.target.velocityY);
        const float vz = useAxis ? c.forceAxes[(size_t) modifierIndex][2]
                                 : lerpParameter (runtime.current.velocityZ, runtime.target.velocityZ);

        fieldDrift[0] += static_cast<double> (vx) * energyGain;
        fieldDrift[1] += static_cast<double> (vy) * energyGain;
        fieldDrift[2] += static_cast<double> (vz) * energyGain;
    }

    const std::array<double, 3> totalVelocityBefore {
        baseVelocity[0] + voice.fieldVelocity[0] + fieldDrift[0] + randomVelocity[0],
        baseVelocity[1] + voice.fieldVelocity[1] + fieldDrift[1] + randomVelocity[1],
        baseVelocity[2] + voice.fieldVelocity[2] + fieldDrift[2] + randomVelocity[2]
    };
    const std::array<double, 3> relativeVelocityBefore {
        voice.fieldVelocity[0] + fieldDrift[0] + randomVelocity[0],
        voice.fieldVelocity[1] + fieldDrift[1] + randomVelocity[1],
        voice.fieldVelocity[2] + fieldDrift[2] + randomVelocity[2]
    };

    for (int modifierIndex = 0; modifierIndex < modifierRuntimeCount; ++modifierIndex)
    {
        auto& runtime = modifierRuntime[(size_t) modifierIndex];
        if (!runtime.target.enabled) continue;
        const float fieldEnergy = lerpParameter (runtime.current.energyAmount,
                                                 runtime.target.energyAmount);
        const float energyGain = weight * c.strength[(size_t) modifierIndex]
                               * ((1.0f - fieldEnergy) + fieldEnergy * energyValue);

        switch (runtime.type)
        {
            case orbitalis::ModifierType::wind:
            {
                const float accelerationX = lerpParameter (runtime.current.accelerationX, runtime.target.accelerationX);
                const float accelerationY = lerpParameter (runtime.current.accelerationY, runtime.target.accelerationY);
                const float accelerationZ = lerpParameter (runtime.current.accelerationZ, runtime.target.accelerationZ);

                fieldAcceleration[0] += static_cast<double> (accelerationX) * energyGain;
                fieldAcceleration[1] += static_cast<double> (accelerationY) * energyGain;
                fieldAcceleration[2] += static_cast<double> (accelerationZ) * energyGain;
                break;
            }
            case orbitalis::ModifierType::vortex:
            {
                const bool useAxis = c.useForceAxisOverrides && modifierIndex < automatedForceSlots;
                const float centerXField = useAxis ? limit (-20.0f, 20.0f, c.forceAxes[(size_t) modifierIndex][0])
                                                   : lerpParameter (runtime.current.vortexCenterX, runtime.target.vortexCenterX);
                const float centerZField = useAxis ? limit (-20.0f, 20.0f, c.forceAxes[(size_t) modifierIndex][2])
                                                   : lerpParameter (runtime.current.vortexCenterZ, runtime.target.vortexCenterZ);
                const float radiusField = std::max (0.01f, lerpParameter (runtime.current.vortexRadius, runtime.target.vortexRadius));
                // Scale the force once via grip, keeping the target angular rate stable.
                const float spin = lerpParameter (runtime.current.vortexSpin, runtime.target.vortexSpin);
                const float grip = lerpParameter (runtime.current.vortexGrip, runtime.target.vortexGrip) * energyGain;
                const float pull = lerpParameter (runtime.current.vortexPull, runtime.target.vortexPull) * energyGain;

                const double dx = fieldEvaluationPosition[0] - static_cast<double> (centerXField);
                const double dz = fieldEvaluationPosition[2] - static_cast<double> (centerZField);
                const double distanceSquared = dx * dx + dz * dz;

                if (distanceSquared > 1.0e-12)
                {
                    const double radiusFromCenter = std::sqrt (distanceSquared);
                    const double inverseDistance = 1.0 / radiusFromCenter;
                    const double tangentX = dz * inverseDistance;
                    const double tangentZ = -dx * inverseDistance;
                    const double inwardX = -dx * inverseDistance;
                    const double inwardZ = -dz * inverseDistance;
                    const double influence = 1.0 / (1.0 + (radiusFromCenter / static_cast<double> (radiusField))
                                                         * (radiusFromCenter / static_cast<double> (radiusField)));
                    const double targetTangentialSpeed = twoPi * static_cast<double> (spin)
                                                       * radiusFromCenter;
                    const double currentTangentialSpeed = totalVelocityBefore[0] * tangentX
                                                        + totalVelocityBefore[2] * tangentZ;
                    const double tangentialAcceleration = static_cast<double> (grip)
                                                        * (targetTangentialSpeed - currentTangentialSpeed);

                    fieldAcceleration[0] += influence * (tangentialAcceleration * tangentX
                                                       + static_cast<double> (pull) * inwardX);
                    fieldAcceleration[2] += influence * (tangentialAcceleration * tangentZ
                                                       + static_cast<double> (pull) * inwardZ);
                }
                break;
            }
            case orbitalis::ModifierType::tether:
            {
                const bool useAxis = c.useForceAxisOverrides && modifierIndex < automatedForceSlots;
                const float anchorX = useAxis ? limit (-20.0f, 20.0f, c.forceAxes[(size_t) modifierIndex][0])
                                              : lerpParameter (runtime.current.tetherAnchorX, runtime.target.tetherAnchorX);
                const float anchorY = useAxis ? limit (-20.0f, 20.0f, c.forceAxes[(size_t) modifierIndex][1])
                                              : lerpParameter (runtime.current.tetherAnchorY, runtime.target.tetherAnchorY);
                const float anchorZ = useAxis ? limit (-20.0f, 20.0f, c.forceAxes[(size_t) modifierIndex][2])
                                              : lerpParameter (runtime.current.tetherAnchorZ, runtime.target.tetherAnchorZ);
                const float stiffness = lerpParameter (runtime.current.tetherStiffness, runtime.target.tetherStiffness) * energyGain;
                const float damping = lerpParameter (runtime.current.tetherDamping, runtime.target.tetherDamping) * energyGain;

                const double offsetX = voice.fieldPosition[0] + randomPosition[0];
                const double offsetY = voice.fieldPosition[1] + randomPosition[1];
                const double offsetZ = voice.fieldPosition[2] + randomPosition[2];

                fieldAcceleration[0] += static_cast<double> (stiffness) * (static_cast<double> (anchorX) - offsetX)
                                      - static_cast<double> (damping) * relativeVelocityBefore[0];
                fieldAcceleration[1] += static_cast<double> (stiffness) * (static_cast<double> (anchorY) - offsetY)
                                      - static_cast<double> (damping) * relativeVelocityBefore[1];
                fieldAcceleration[2] += static_cast<double> (stiffness) * (static_cast<double> (anchorZ) - offsetZ)
                                      - static_cast<double> (damping) * relativeVelocityBefore[2];
                break;
            }
            case orbitalis::ModifierType::turbulence:
            {
                const float amount = lerpParameter (runtime.current.turbulenceAmount, runtime.target.turbulenceAmount)
                                   * energyGain;
                const float rate = lerpParameter (runtime.current.turbulenceRate, runtime.target.turbulenceRate);
                const auto noise = advanceNoise (runtime.noise[(size_t) voiceIndex], rate, dt);

                for (int axis = 0; axis < 3; ++axis)
                {
                    const auto index = static_cast<size_t> (axis);
                    fieldAcceleration[index] += static_cast<double> (amount) * noise.value[index];
                }
                break;
            }
            case orbitalis::ModifierType::random:
                break;
        }
    }



    for (int axis = 0; axis < 3; ++axis)
    {
        const auto index = static_cast<size_t> (axis);
        voice.fieldVelocity[index] = (voice.fieldVelocity[index] + fieldAcceleration[index] * dt)
                                   / (1.0 + c.drag * dt);
    }
    // Cap only modifier motion. The base orbit and random displacement stay independent.
    if (c.speed > 0)
    {
        double squared = 0;
        for (size_t i = 0; i < 3; ++i)
        {
            const double v = voice.fieldVelocity[i] + fieldDrift[i];
            squared += v*v;
        }
        if (squared > c.speed*c.speed)
        {
            const double scale = 1.0 + speedMix * (c.speed / std::sqrt (squared) - 1.0);
            for (size_t i = 0; i < 3; ++i)
            {
                voice.fieldVelocity[i] *= scale;
                fieldDrift[i] *= scale;
            }
        }
    }
    for (size_t index = 0; index < 3; ++index)
    {
        voice.fieldPosition[index] += (voice.fieldVelocity[index] + fieldDrift[index]) * dt;

        state.position[index] = static_cast<float> (basePosition[index]
                                                  + voice.fieldPosition[index]
                                                  + randomPosition[index]);
        state.velocity[index] = static_cast<float> (baseVelocity[index]
                                                  + voice.fieldVelocity[index]
                                                  + fieldDrift[index]
                                                  + randomVelocity[index]);
    }

    state.levelGain=voice.levelGain;
    state.timeOffsetSamples=voice.timeOffsetSamples;
    if(frozen) state.velocity={};
    return state;
}
}
