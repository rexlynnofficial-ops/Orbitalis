#pragma once
#include "MotionTypes.h"
#include <cstdint>
namespace orbitalis {
class MotionEngine {
public:
    struct MotionParameters
    {
        float centerX = 0.0f;
        float centerY = 0.0f;
        float centerZ = 0.0f;
        float radius = 3.0f;
        float orbitRate = 0.2f;
        float azimuth = 0.0f;
    };

    struct MotionState
    {
        std::array<float, 3> position {};
        std::array<float, 3> velocity {};
    };


    enum class MotionTriggerMode : int
    {
        free = 0,
        level = 1,
        midi = 2,
        levelAndMidi = 3
    };

    static constexpr int automatedForceSlots = 8;

    struct Frame : MotionState { float timeOffsetSamples = 0, levelGain = 1; };
    struct Controls
    {
        float range = 0, direction = 0, focus = 0, drag = 0, speed = 0;
        std::array<float, maxModifiers> strength {};
        bool useForceAxisOverrides = false;
        std::array<std::array<float, 3>, automatedForceSlots> forceAxes {};
        Controls() { strength.fill (1); }
    };
    void setControls (const Controls& controls, bool initialise = false) noexcept;
    void setMotionTriggerMode (MotionTriggerMode mode) noexcept;
    MotionTriggerMode getMotionTriggerMode() const noexcept { return triggerMode; }
    void handleMidiNote (bool isNoteOn, int activeNoteCount) noexcept;
    void resetMotionToStart() noexcept;
    bool isMotionActive() const noexcept { return motionActive; }
    void prepare(double rate);
    void resetFieldState() noexcept;
    void updateVoiceOffsets(int count,float spread,float orbitSpread,float timeSpreadMs,float levelSpreadDb,bool split);
    void applyModifierStackSnapshot(const MotionStack&);
    Frame tick(int voiceIndex, MotionParameters params,float ramp,float energyEnvelope,bool frozen);
    void setStep (int samples) noexcept
    {
        stepSeconds = samples / currentSampleRate;
        smoothing = float (1 - std::exp (-stepSeconds / 0.02));
    }
    void advance(float rate) { orbitPhase += 6.283185307179586 * rate / currentSampleRate; }
    void finishBlock();
    void configureEnergy(int,float,float,float);
    std::array<float,2> detect(float absInput, bool meter = true);
private:
    Controls currentControls, targetControls;
    MotionTriggerMode triggerMode = MotionTriggerMode::free;
    bool motionActive = true;
    bool levelTriggerArmed = true;
    bool midiGateOpen = false;
    float motionTailElapsed = 0.0f;
    float rangeMix = 0, speedMix = 0;
    double axisX = 0, axisZ = 1;
    float inputLevelEnvelope = 0.0f;
    float energyEnvelope = 0.0f;
    float energyTriggerElapsed = 0.0f;
    bool energyTriggerActive = false;
    bool energyArmed = true;

    int energyMode=0;
    float energyThresholdDb=0,energyAttackSeconds=0,energyReleaseSeconds=0;
    float energyAttackCoefficient=0,energyReleaseCoefficient=0,detectorAttackCoefficient=0;
    float detectorReleaseCoefficient=0,energyThresholdLinear=0,followRangeDb=0;
    double stepSeconds = 1.0 / 48000;
    double currentSampleRate=48000, orbitPhase=0;
    float smoothing=0;
    int active=0;
    std::array<Frame,maxParticles> frames {};
    struct NoiseState
    {
        std::array<float, 3> from {};
        std::array<float, 3> to {};
        float phase = 0.0f;
        std::uint32_t rng = 0;
    };

    struct NoiseSample
    {
        std::array<float, 3> value {};
        std::array<float, 3> velocity {};
    };

    struct VoiceState
    {
        std::array<double, 3> fieldPosition {};
        std::array<double, 3> fieldVelocity {};
        std::array<float, 3> spreadOffset {};
        double phaseOffsetRadians = 0.0;
        float timeOffsetSamples = 0.0f;
        float levelGain = 1.0f;
        bool ready=false, offsetsReady=false;
    };

    struct ModifierRuntime
    {
        int id = 0;
        orbitalis::ModifierType type = orbitalis::ModifierType::wind;

        // The audio thread ramps the current parameters towards target over each block.
        orbitalis::MotionModifier current {};
        orbitalis::MotionModifier target {};

        // Noise state for Random (position offset) and Turbulence (force field).
        // Every particle voice gets independent noise so a field does not produce
        // an exact clone on every voice.
        std::array<NoiseState, orbitalis::maxParticles> noise {};
    };

    ModifierRuntime* findModifierRuntime (int id, orbitalis::ModifierType type);
    void resetModifierRuntimeState (ModifierRuntime&);
    void resetVoiceState (VoiceState&, int voice);

    static void resetNoiseState (NoiseState&, int id, int voice);
    static NoiseSample advanceNoise (NoiseState&, float rate, double dt);
    std::array<ModifierRuntime, orbitalis::maxModifiers> modifierRuntime {};
    int modifierRuntimeCount = 0;


    std::array<VoiceState,maxParticles> voices {}, targets {};
};
}
