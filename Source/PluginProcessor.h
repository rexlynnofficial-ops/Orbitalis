#pragma once
#include "MotionEngine.h"
#include "AcousticProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

#include "MotionTypes.h"
#include "OutputFormats.h"
#include "SpatialPanner.h"

class OrbitalisAudioProcessor final : public juce::AudioProcessor
{
public:
    OrbitalisAudioProcessor();
    ~OrbitalisAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Orbitalis"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    std::unique_ptr<juce::XmlElement> createStateXml() const;
    bool loadStateXml (const juce::XmlElement&);

    void setDopplerQuality (int qualityIndex) noexcept
    {
        dopplerQuality.store (juce::jlimit (0, 2, qualityIndex), std::memory_order_relaxed);
    }
    int getDopplerQuality() const noexcept
    {
        return dopplerQuality.load (std::memory_order_relaxed);
    }

    bool isBusesLayoutSupported (const juce::AudioProcessor::BusesLayout&) const override;

    // The modifier list is edited on the message thread. The audio thread receives
    // full snapshots through a lock-free triple buffer.
    orbitalis::MotionStack getModifierStack() const;
    void setModifierStack (const orbitalis::MotionStack&);
    std::uint32_t getModifierStackRevision() const noexcept;

    // Last audio-thread state, published for the editor's coordinate view. This is
    // intentionally visual-only and lock-free.
    struct VisualState
    {
        std::array<float, 3> position {};
        std::array<float, 3> velocity {};
        std::array<float, orbitalis::maxOutputChannels> speakerLevels {};
        float elevationDegrees = 0.0f;
        float distance = 0.0f;
        float azimuthDegrees = 0.0f;
        float dopplerRatio = 1.0f;
        float dopplerDelayMs = 0.0f;
        float airGainDb = 0.0f;
        float airCutoffHz = 20000.0f;
        float inputLevelDb = -120.0f;
        float energyEnvelope = 0.0f;
        int outputFormat = orbitalis::defaultOutputFormatIndex;
        int particleCount = 1;
        bool motionActive = true;
        bool midiActive = false;
        std::array<std::array<float, 3>, orbitalis::maxParticles> particlePositions {};
    };

    static const juce::StringArray& factoryNames();
    void loadFactory (int index);
    static constexpr int fieldCount = 5 + orbitalis::maxModifiers;
    static constexpr int automatedForceSlots = orbitalis::MotionEngine::automatedForceSlots;
    static constexpr int numMidiCcs = 128;

    juce::AudioParameterFloat& fieldParameter (int i) const { return *fieldParams[(size_t) i]; }
    juce::AudioParameterFloat* forceAxisParameter (int slot, int axis) const noexcept
    {
        if (slot < 0 || slot >= automatedForceSlots || axis < 0 || axis >= 3)
            return nullptr;
        return forceAxisParams[(size_t) slot][(size_t) axis];
    }
    void syncForceAxesFromStack (const orbitalis::MotionStack& stack);

    // MIDI configuration & lock-free CC mapping / MIDI Learn
    void setMidiChannel (int ch) noexcept { midiChannel.store (juce::jlimit (0, 16, ch), std::memory_order_relaxed); }
    int getMidiChannel() const noexcept { return midiChannel.load (std::memory_order_relaxed); }

    void startMidiLearn (int paramIndex) noexcept { midiLearnParamIndex.store (paramIndex, std::memory_order_release); }
    void cancelMidiLearn() noexcept { midiLearnParamIndex.store (-1, std::memory_order_release); }
    int getMidiLearnParamIndex() const noexcept { return midiLearnParamIndex.load (std::memory_order_acquire); }

    void setMidiCcMapping (int cc, int paramIndex) noexcept;
    void clearMidiCcForParam (int paramIndex) noexcept;
    void clearAllMidiMappings() noexcept;
    void applyStandardMidiCcMappings();
    int getMidiCcForParam (int paramIndex) const noexcept;
    int findParameterIndexById (const juce::String& paramId) const;
    std::uint32_t getMidiMapRevision() const noexcept { return midiMapRevision.load (std::memory_order_acquire); }
    void flushMidiCcToHost();

    void requestResetFieldState() noexcept { resetRequested.store(true); }
    void requestManualTrigger() noexcept { manualTriggerRequested.store(true); }
    void setMotionFrozen(bool value) { freeze->setValueNotifyingHost(value?1.f:0.f); }
    VisualState getVisualState() const noexcept;

private:
    using MotionParameters=orbitalis::MotionEngine::MotionParameters;
    using MotionState=orbitalis::MotionEngine::MotionState;
    std::array<juce::AudioParameterFloat*, fieldCount> fieldParams {};
    std::array<std::array<juce::AudioParameterFloat*, 3>, automatedForceSlots> forceAxisParams {};
    orbitalis::MotionEngine::Controls readControls() const;
    orbitalis::MotionEngine motion;
    orbitalis::AcousticProcessor acoustic;
    std::atomic<int> dopplerQuality { 1 };
    std::atomic<int> midiChannel { 0 };
    std::atomic<int> midiLearnParamIndex { -1 };
    std::atomic<std::uint32_t> midiMapRevision { 0 };
    std::array<std::atomic<int>, numMidiCcs> ccToParam {};
    std::array<std::atomic<float>, numMidiCcs> pendingCcNotify {};
    std::atomic<bool> hasPendingCcNotify { false };
    int activeMidiNotes = 0;
    std::atomic<bool> resetRequested {false};
    std::atomic<bool> manualTriggerRequested {false};
    juce::AudioParameterChoice* inputMode=nullptr;
    juce::AudioParameterChoice* motionTriggerParameter=nullptr;
    juce::AudioParameterBool* freeze=nullptr;
    class ModifierStackMailbox
    {
    public:
        void publish (const orbitalis::MotionStack&) noexcept;
        const orbitalis::MotionStack& forAudioThread (bool& changed) noexcept;

    private:
        static constexpr std::uint32_t freshFlag = 0x80000000u;
        static constexpr std::uint32_t indexMask = 0x7fffffffu;

        std::atomic<std::uint32_t> shared { 2 };
        int writeIndex = 0;
        int readIndex = 1;
        std::array<orbitalis::MotionStack, 3> buffers {};
    };

    struct VisualTelemetry
    {
        std::array<std::atomic<float>,orbitalis::maxOutputChannels> levels {};
        std::atomic<float> elevation {0};
        std::atomic<float> positionX { 0.0f };
        std::atomic<float> positionY { 0.0f };
        std::atomic<float> positionZ { 0.0f };
        std::atomic<float> velocityX { 0.0f };
        std::atomic<float> velocityY { 0.0f };
        std::atomic<float> velocityZ { 0.0f };
        std::atomic<float> distance { 0.0f };
        std::atomic<float> azimuthDegrees { 0.0f };
        std::atomic<float> dopplerRatio { 1.0f };
        std::atomic<float> dopplerDelayMs { 0.0f };
        std::atomic<float> airGainDb { 0.0f };
        std::atomic<float> airCutoffHz { 20000.0f };
        std::atomic<float> inputLevelDb { -120.0f };
        std::atomic<float> energyEnvelope { 0.0f };
        std::atomic<int> outputFormat { orbitalis::defaultOutputFormatIndex };
        std::atomic<int> particleCount { 1 };
        std::atomic<bool> motionActive { true };
        std::atomic<bool> midiActive { false };
        std::array<std::atomic<float>, orbitalis::maxParticles> particleX {};
        std::array<std::atomic<float>, orbitalis::maxParticles> particleY {};
        std::array<std::atomic<float>, orbitalis::maxParticles> particleZ {};
    };

    MotionParameters readMotionParameters() const;
    void consumePendingModifierStack();
    void publishVisualState (const VisualState&) noexcept;

    juce::AudioParameterFloat* azimuthParameter = nullptr;
    juce::AudioParameterFloat* orbitRateParameter = nullptr;
    juce::AudioParameterFloat* radiusParameter = nullptr;
    juce::AudioParameterFloat* centerXParameter = nullptr;
    juce::AudioParameterFloat* centerYParameter = nullptr;
    juce::AudioParameterFloat* centerZParameter = nullptr;
    juce::AudioParameterFloat* dopplerParameter = nullptr;
    juce::AudioParameterFloat* distanceGainParameter = nullptr;
    juce::AudioParameterFloat* airParameter = nullptr;

    juce::AudioParameterChoice* energyModeParameter = nullptr;
    juce::AudioParameterFloat* energyThresholdParameter = nullptr;
    juce::AudioParameterFloat* energyAttackParameter = nullptr;
    juce::AudioParameterFloat* energyReleaseParameter = nullptr;

    juce::AudioParameterInt* particleCountParameter = nullptr;
    juce::AudioParameterFloat* spreadParameter = nullptr;
    juce::AudioParameterFloat* orbitSpreadParameter = nullptr;
    juce::AudioParameterFloat* timeSpreadParameter = nullptr;
    juce::AudioParameterFloat* levelSpreadParameter = nullptr;

    int currentParticleCount = 1;

    std::array<orbitalis::SpatialPanner::Gains, orbitalis::maxParticles> previousGains {};
    int gainLayout = -1;
    orbitalis::SpatialPanner panner;
    int currentOutputFormat = orbitalis::defaultOutputFormatIndex;
    bool outputLayoutValid = false;

    double currentSampleRate = 48000.0;

    MotionParameters currentMotion {};

    float currentDopplerAmount = 1.0f;
    float currentDistanceGainDb = 3.0f;
    float currentAirAmount = 1.0f;
    VisualTelemetry visualTelemetry;

    orbitalis::MotionStack uiModifierStack;
    mutable juce::SpinLock modifierStackLock;
    std::atomic<std::uint32_t> modifierStackRevision { 0 };
    ModifierStackMailbox modifierStackMailbox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrbitalisAudioProcessor)
};
