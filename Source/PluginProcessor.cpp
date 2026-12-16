#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
    const char* modifierTypeToString (orbitalis::ModifierType type)
    {
        switch (type)
        {
            case orbitalis::ModifierType::wind:       return "wind";
            case orbitalis::ModifierType::vortex:     return "vortex";
            case orbitalis::ModifierType::tether:     return "tether";
            case orbitalis::ModifierType::turbulence: return "turbulence";
            case orbitalis::ModifierType::random:     return "random";
        }

        return "wind";
    }

    bool modifierTypeFromString (const juce::String& text, orbitalis::ModifierType& type)
    {
        if (text == "wind" || text == "physics")
            type = orbitalis::ModifierType::wind;
        else if (text == "vortex")
            type = orbitalis::ModifierType::vortex;
        else if (text == "tether" || text == "attractor")
            type = orbitalis::ModifierType::tether;
        else if (text == "turbulence")
            type = orbitalis::ModifierType::turbulence;
        else if (text == "random")
            type = orbitalis::ModifierType::random;
        else
            return false;

        return true;
    }
}

OrbitalisAudioProcessor::OrbitalisAudioProcessor()
    : AudioProcessor (BusesProperties()
                          // REAPER's track-channel selector sets input and output
                          .withInput ("Input", juce::AudioChannelSet::create5point1(), true)
                          .withOutput ("Output", juce::AudioChannelSet::create5point1(), true))
{
    addParameter (azimuthParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "azimuth", 1 },
        "Azimuth",
        juce::NormalisableRange<float> (-180.0f, 180.0f, 0.01f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("deg")));

    addParameter (orbitRateParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "orbitRate", 1 },
        "Orbit Rate",
        juce::NormalisableRange<float> (-2.0f, 2.0f, 0.001f),
        0.2f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    addParameter (radiusParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "radius", 1 },
        "Radius",
        juce::NormalisableRange<float> (0.0f, 20.0f, 0.01f),
        3.0f,
        juce::AudioParameterFloatAttributes().withLabel ("m")));

    addParameter (centerXParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "centerX", 1 },
        "Center X",
        juce::NormalisableRange<float> (-20.0f, 20.0f, 0.01f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("m")));

    addParameter (centerYParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "centerY", 1 },
        "Center Y",
        juce::NormalisableRange<float> (-20.0f, 20.0f, 0.01f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("m")));

    addParameter (centerZParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "centerZ", 1 },
        "Center Z",
        juce::NormalisableRange<float> (-20.0f, 20.0f, 0.01f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("m")));

    addParameter (dopplerParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "doppler", 1 },
        "Doppler",
        juce::NormalisableRange<float> (0.0f, 200.0f, 0.1f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    addParameter (distanceGainParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "distanceGain", 1 },
        "Distance Gain",
        juce::NormalisableRange<float> (0.0f, 12.0f, 0.01f),
        3.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB/doubling")));

    addParameter (airParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "air", 1 },
        "Air",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    addParameter (particleCountParameter = new juce::AudioParameterInt (
        juce::ParameterID { "particleCount", 1 },
        "Particles",
        1,
        16,
        8));

    addParameter (spreadParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "spread", 1 },
        "Spread",
        juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f),
        1.5f,
        juce::AudioParameterFloatAttributes().withLabel ("m")));

    addParameter (orbitSpreadParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "orbitSpread", 1 },
        "Orbit Spread",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    addParameter (timeSpreadParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "timeSpread", 1 },
        "Time Spread",
        juce::NormalisableRange<float> (0.0f, 80.0f, 0.1f),
        15.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    addParameter (levelSpreadParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "levelSpread", 1 },
        "Level Spread",
        juce::NormalisableRange<float> (0.0f, 12.0f, 0.1f),
        3.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    addParameter (energyModeParameter = new juce::AudioParameterChoice (
        juce::ParameterID { "energyMode", 1 },
        "Energy Mode",
        juce::StringArray { "Trigger", "Follow" },
        0));

    addParameter (energyThresholdParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "energyThreshold", 1 },
        "Energy Threshold",
        juce::NormalisableRange<float> (-80.0f, 0.0f, 0.1f),
        -36.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dBFS")));

    addParameter (energyAttackParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "energyAttack", 1 },
        "Energy Attack",
        juce::NormalisableRange<float> (1.0f, 500.0f, 0.1f),
        10.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    addParameter (energyReleaseParameter = new juce::AudioParameterFloat (
        juce::ParameterID { "energyRelease", 1 },
        "Energy Release",
        juce::NormalisableRange<float> (10.0f, 2000.0f, 1.0f),
        300.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    addParameter(inputMode=new juce::AudioParameterChoice(juce::ParameterID{"inputMode",1},"Input Mode",juce::StringArray{"Mono (Ch 1)", "L+R Sum", "L/R Split"},0));
    addParameter(motionTriggerParameter=new juce::AudioParameterChoice(juce::ParameterID{"motionTrigger",1},"Motion Trigger",juce::StringArray{"Free", "Level", "MIDI", "Lvl+MIDI"},0));
    addParameter(freeze=new juce::AudioParameterBool(juce::ParameterID{"freeze",1},"Freeze",false));
    const auto addField = [this] (int i, juce::String id, juce::String name,
                                  float low, float high, float initial, juce::String unit)
    {
        addParameter (fieldParams[(size_t) i] = new juce::AudioParameterFloat (
            juce::ParameterID {id, 1}, name, juce::NormalisableRange<float> (low, high, 0.01f),
            initial, juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    addField (0, "fieldRange", "Field Range", 0, 100, 0, "m");
    addField (1, "fieldDirection", "Field Direction", -180, 180, 0, "deg");
    addField (2, "fieldFocus", "Directional Mix", 0, 100, 0, "%");
    addField (3, "fieldDrag", "Field Drag", 0, 20, 0, "1/s");
    addField (4, "fieldSpeed", "Field Speed Limit", 0, 100, 0, "m/s");
    for (int i = 0; i < orbitalis::maxModifiers; ++i)
        addField (5+i, "slotStrength" + juce::String (i+1), "Slot " + juce::String (i+1) + " Strength",
                  0, 200, 100, "%");

    // Standard fixed DAW automation parameters for draggable Force coordinates (Slots 1..8, X/Y/Z)
    const char* axisLabels[] { "X", "Y", "Z" };
    for (int s = 0; s < automatedForceSlots; ++s)
    {
        for (int a = 0; a < 3; ++a)
        {
            const auto id = "force" + juce::String (s + 1) + axisLabels[a];
            const auto name = "Force " + juce::String (s + 1) + " " + axisLabels[a];
            addParameter (forceAxisParams[(size_t) s][(size_t) a] = new juce::AudioParameterFloat (
                juce::ParameterID { id, 1 }, name,
                juce::NormalisableRange<float> (-50.0f, 50.0f, 0.01f), 0.0f));
        }
    }

    for (auto& cc : ccToParam)
        cc.store (-1, std::memory_order_relaxed);
    for (auto& pending : pendingCcNotify)
        pending.store (-1.0f, std::memory_order_relaxed);

    for(auto& level:visualTelemetry.levels) level.store(0);
}

void OrbitalisAudioProcessor::ModifierStackMailbox::publish (const orbitalis::MotionStack& stack) noexcept
{
    // The producer owns writeIndex, the audio thread owns readIndex, and the
    // third buffer is the one being handed over through 'shared'.
    buffers[(size_t) writeIndex] = stack;

    const auto previous = shared.exchange (static_cast<std::uint32_t> (writeIndex) | freshFlag,
                                           std::memory_order_acq_rel);
    writeIndex = static_cast<int> (previous & indexMask);
}

const orbitalis::MotionStack& OrbitalisAudioProcessor::ModifierStackMailbox::forAudioThread (bool& changed) noexcept
{
    changed = false;

    if ((shared.load (std::memory_order_acquire) & freshFlag) != 0)
    {
        const auto previous = shared.exchange (static_cast<std::uint32_t> (readIndex),
                                               std::memory_order_acq_rel);
        readIndex = static_cast<int> (previous & indexMask);
        changed = true;
    }

    return buffers[(size_t) readIndex];
}

OrbitalisAudioProcessor::MotionParameters OrbitalisAudioProcessor::readMotionParameters() const
{
    MotionParameters result;
    result.centerX = centerXParameter->get();
    result.centerY = centerYParameter->get();
    result.centerZ = centerZParameter->get();
    result.radius = radiusParameter->get();
    result.orbitRate = orbitRateParameter->get();
    result.azimuth = azimuthParameter->get();
    return result;
}

orbitalis::MotionEngine::Controls OrbitalisAudioProcessor::readControls() const
{
    orbitalis::MotionEngine::Controls c;
    c.range = fieldParameter (0).get();
    c.direction = fieldParameter (1).get();
    c.focus = fieldParameter (2).get() * 0.01f;
    c.drag = fieldParameter (3).get();
    c.speed = fieldParameter (4).get();
    for (int i = 0; i < orbitalis::maxModifiers; ++i)
        c.strength[(size_t) i] = fieldParameter (5+i).get() * 0.01f;
    c.useForceAxisOverrides = true;
    for (int s = 0; s < automatedForceSlots; ++s)
        for (int a = 0; a < 3; ++a)
            c.forceAxes[(size_t) s][(size_t) a] = forceAxisParams[(size_t) s][(size_t) a]->get();
    return c;
}

void OrbitalisAudioProcessor::syncForceAxesFromStack (const orbitalis::MotionStack& stack)
{
    for (int s = 0; s < automatedForceSlots; ++s)
    {
        float xyz[3] { 0.0f, 0.0f, 0.0f };
        if (s < stack.count)
        {
            const auto& m = stack.modifiers[(size_t) s];
            switch (m.type)
            {
                case orbitalis::ModifierType::wind:
                    xyz[0] = m.velocityX; xyz[1] = m.velocityY; xyz[2] = m.velocityZ; break;
                case orbitalis::ModifierType::vortex:
                    xyz[0] = m.vortexCenterX; xyz[1] = 0.0f; xyz[2] = m.vortexCenterZ; break;
                case orbitalis::ModifierType::tether:
                    xyz[0] = m.tetherAnchorX; xyz[1] = m.tetherAnchorY; xyz[2] = m.tetherAnchorZ; break;
                case orbitalis::ModifierType::turbulence:
                case orbitalis::ModifierType::random:
                    break;
            }
        }
        for (int a = 0; a < 3; ++a)
        {
            auto* p = forceAxisParams[(size_t) s][(size_t) a];
            static_cast<juce::AudioProcessorParameter*> (p)->setValue (p->convertTo0to1 (xyz[a]));
        }
    }
}

void OrbitalisAudioProcessor::setMidiCcMapping (int cc, int paramIndex) noexcept
{
    if (cc < 0 || cc >= numMidiCcs)
        return;
    clearMidiCcForParam (paramIndex);
    ccToParam[(size_t) cc].store (paramIndex, std::memory_order_release);
    midiMapRevision.fetch_add (1, std::memory_order_release);
}

void OrbitalisAudioProcessor::clearMidiCcForParam (int paramIndex) noexcept
{
    if (paramIndex < 0)
        return;
    for (int cc = 0; cc < numMidiCcs; ++cc)
        if (ccToParam[(size_t) cc].load (std::memory_order_acquire) == paramIndex)
            ccToParam[(size_t) cc].store (-1, std::memory_order_release);
    midiMapRevision.fetch_add (1, std::memory_order_release);
}

void OrbitalisAudioProcessor::clearAllMidiMappings() noexcept
{
    for (int cc = 0; cc < numMidiCcs; ++cc)
        ccToParam[(size_t) cc].store (-1, std::memory_order_release);
    midiLearnParamIndex.store (-1, std::memory_order_release);
    midiMapRevision.fetch_add (1, std::memory_order_release);
}

int OrbitalisAudioProcessor::getMidiCcForParam (int paramIndex) const noexcept
{
    if (paramIndex < 0)
        return -1;
    for (int cc = 0; cc < numMidiCcs; ++cc)
        if (ccToParam[(size_t) cc].load (std::memory_order_acquire) == paramIndex)
            return cc;
    return -1;
}

int OrbitalisAudioProcessor::findParameterIndexById (const juce::String& paramId) const
{
    const auto& params = getParameters();
    for (int i = 0; i < params.size(); ++i)
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (params[i]))
            if (ranged->paramID == paramId)
                return i;
    return -1;
}

void OrbitalisAudioProcessor::applyStandardMidiCcMappings()
{
    clearAllMidiMappings();
    struct DefaultCc { int cc; const char* id; };
    const DefaultCc defaults[] {
        { 1,  "orbitRate" },
        { 16, "centerX" },
        { 17, "centerY" },
        { 18, "centerZ" },
        { 19, "radius" },
        { 20, "azimuth" },
        { 21, "doppler" },
        { 22, "air" }
    };
    for (const auto& d : defaults)
    {
        const int idx = findParameterIndexById (d.id);
        if (idx >= 0)
            ccToParam[(size_t) d.cc].store (idx, std::memory_order_release);
    }
    midiMapRevision.fetch_add (1, std::memory_order_release);
}

void OrbitalisAudioProcessor::flushMidiCcToHost()
{
    if (! hasPendingCcNotify.exchange (false, std::memory_order_acq_rel))
        return;
    const auto& params = getParameters();
    for (int cc = 0; cc < numMidiCcs; ++cc)
    {
        const float val = pendingCcNotify[(size_t) cc].exchange (-1.0f, std::memory_order_acq_rel);
        if (val < 0.0f)
            continue;
        const int pIdx = ccToParam[(size_t) cc].load (std::memory_order_acquire);
        if (pIdx >= 0 && pIdx < params.size())
            params[pIdx]->setValueNotifyingHost (val);
    }
}

void OrbitalisAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = juce::jmax (1.0, sampleRate);

    gainLayout = -1;
    activeMidiNotes = 0;
    motion.setMotionTriggerMode (
        static_cast<orbitalis::MotionEngine::MotionTriggerMode> (motionTriggerParameter->getIndex()));
    motion.prepare (currentSampleRate);
    motion.setControls (readControls(), true);
    motion.applyModifierStackSnapshot (getModifierStack());
    // Consume any concurrent publication instead of discarding a newer edit.
    consumePendingModifierStack();
    motion.finishBlock();
    acoustic.prepare(currentSampleRate);
    currentMotion = readMotionParameters();

    currentDopplerAmount = dopplerParameter->get() * 0.01f;
    currentDistanceGainDb = distanceGainParameter->get();
    currentAirAmount = airParameter->get() * 0.01f;
    currentParticleCount = juce::jlimit (1, orbitalis::maxParticles, particleCountParameter->get());

    outputLayoutValid = false;

    if (auto* outputBus = getBus (false, 0))
    {
        const int hostFormat = orbitalis::outputFormatIndexForChannelSet (
            outputBus->getCurrentLayout());

        if (hostFormat >= 0)
        {
            currentOutputFormat = hostFormat;
            panner.configure (currentOutputFormat);
            outputLayoutValid = true;
        }
        else
        {
            currentOutputFormat = orbitalis::defaultOutputFormatIndex;
            panner.configure (currentOutputFormat);
        }
    }
    else
    {
        currentOutputFormat = orbitalis::defaultOutputFormatIndex;
        panner.configure (currentOutputFormat);
    }

    VisualState initial;
    initial.particleCount = currentParticleCount;
    initial.outputFormat = currentOutputFormat;
    initial.inputLevelDb = -120.0f;
    initial.energyEnvelope = 0.0f;

    // Preview the starting positions without advancing the live simulation.
    auto preview = motion;
    const bool split = orbitalis::effectiveInputMode (inputMode->getIndex(), getTotalNumInputChannels())
                       == orbitalis::InputMode::split;
    initial.particleCount = std::max(split ? 2 : 1, currentParticleCount);
    preview.updateVoiceOffsets(initial.particleCount, spreadParameter->get(), orbitSpreadParameter->get()*0.01f,
                               timeSpreadParameter->get(), levelSpreadParameter->get(), split);
    for (int i=0; i<initial.particleCount; ++i)
        initial.particlePositions[static_cast<size_t>(i)] = preview.tick(i,currentMotion,1,0,true).position;
    initial.position = initial.particlePositions[0];
    const auto [x,y,z] = initial.position;
    initial.distance = std::hypot(x,y,z);
    initial.azimuthDegrees = juce::radiansToDegrees(std::atan2(x,z));
    initial.elevationDegrees = juce::radiansToDegrees(std::atan2(y,std::hypot(x,z)));
    publishVisualState(initial);
}
double OrbitalisAudioProcessor::getTailLengthSeconds() const { return 0.8; }
void OrbitalisAudioProcessor::publishVisualState (const VisualState& state) noexcept
{

    visualTelemetry.elevation.store(state.elevationDegrees);
    for(int i=0;i<orbitalis::maxOutputChannels;++i) visualTelemetry.levels[static_cast<std::size_t>(i)].store(state.speakerLevels[static_cast<std::size_t>(i)]);
    visualTelemetry.positionX.store (state.position[0], std::memory_order_relaxed);
    visualTelemetry.positionY.store (state.position[1], std::memory_order_relaxed);
    visualTelemetry.positionZ.store (state.position[2], std::memory_order_relaxed);
    visualTelemetry.velocityX.store (state.velocity[0], std::memory_order_relaxed);
    visualTelemetry.velocityY.store (state.velocity[1], std::memory_order_relaxed);
    visualTelemetry.velocityZ.store (state.velocity[2], std::memory_order_relaxed);
    visualTelemetry.distance.store (state.distance, std::memory_order_relaxed);
    visualTelemetry.azimuthDegrees.store (state.azimuthDegrees, std::memory_order_relaxed);
    visualTelemetry.dopplerRatio.store (state.dopplerRatio, std::memory_order_relaxed);
    visualTelemetry.dopplerDelayMs.store (state.dopplerDelayMs, std::memory_order_relaxed);
    visualTelemetry.airGainDb.store (state.airGainDb, std::memory_order_relaxed);
    visualTelemetry.airCutoffHz.store (state.airCutoffHz, std::memory_order_relaxed);
    visualTelemetry.inputLevelDb.store (state.inputLevelDb, std::memory_order_relaxed);
    visualTelemetry.energyEnvelope.store (state.energyEnvelope, std::memory_order_relaxed);
    visualTelemetry.outputFormat.store (state.outputFormat, std::memory_order_relaxed);
    visualTelemetry.particleCount.store (state.particleCount, std::memory_order_relaxed);
    visualTelemetry.motionActive.store (state.motionActive, std::memory_order_relaxed);
    visualTelemetry.midiActive.store (state.midiActive, std::memory_order_relaxed);

    for (int i = 0; i < orbitalis::maxParticles; ++i)
    {
        const auto index = static_cast<size_t> (i);
        visualTelemetry.particleX[index].store (state.particlePositions[index][0], std::memory_order_relaxed);
        visualTelemetry.particleY[index].store (state.particlePositions[index][1], std::memory_order_relaxed);
        visualTelemetry.particleZ[index].store (state.particlePositions[index][2], std::memory_order_relaxed);
    }
}

OrbitalisAudioProcessor::VisualState OrbitalisAudioProcessor::getVisualState() const noexcept
{
    VisualState state;

    state.elevationDegrees=visualTelemetry.elevation.load();
    for(int i=0;i<orbitalis::maxOutputChannels;++i) state.speakerLevels[static_cast<std::size_t>(i)]=visualTelemetry.levels[static_cast<std::size_t>(i)].load();
    state.position[0] = visualTelemetry.positionX.load (std::memory_order_relaxed);
    state.position[1] = visualTelemetry.positionY.load (std::memory_order_relaxed);
    state.position[2] = visualTelemetry.positionZ.load (std::memory_order_relaxed);
    state.velocity[0] = visualTelemetry.velocityX.load (std::memory_order_relaxed);
    state.velocity[1] = visualTelemetry.velocityY.load (std::memory_order_relaxed);
    state.velocity[2] = visualTelemetry.velocityZ.load (std::memory_order_relaxed);
    state.distance = visualTelemetry.distance.load (std::memory_order_relaxed);
    state.azimuthDegrees = visualTelemetry.azimuthDegrees.load (std::memory_order_relaxed);
    state.dopplerRatio = visualTelemetry.dopplerRatio.load (std::memory_order_relaxed);
    state.dopplerDelayMs = visualTelemetry.dopplerDelayMs.load (std::memory_order_relaxed);
    state.airGainDb = visualTelemetry.airGainDb.load (std::memory_order_relaxed);
    state.airCutoffHz = visualTelemetry.airCutoffHz.load (std::memory_order_relaxed);
    state.inputLevelDb = visualTelemetry.inputLevelDb.load (std::memory_order_relaxed);
    state.energyEnvelope = visualTelemetry.energyEnvelope.load (std::memory_order_relaxed);
    state.outputFormat = visualTelemetry.outputFormat.load (std::memory_order_relaxed);
    state.particleCount = visualTelemetry.particleCount.load (std::memory_order_relaxed);
    state.motionActive = visualTelemetry.motionActive.load (std::memory_order_relaxed);
    state.midiActive = visualTelemetry.midiActive.load (std::memory_order_relaxed);

    for (int i = 0; i < orbitalis::maxParticles; ++i)
    {
        const auto index = static_cast<size_t> (i);
        state.particlePositions[index][0] = visualTelemetry.particleX[index].load (std::memory_order_relaxed);
        state.particlePositions[index][1] = visualTelemetry.particleY[index].load (std::memory_order_relaxed);
        state.particlePositions[index][2] = visualTelemetry.particleZ[index].load (std::memory_order_relaxed);
    }

    return state;
}

void OrbitalisAudioProcessor::consumePendingModifierStack()
{
    bool changed = false;
    const auto& snapshot = modifierStackMailbox.forAudioThread (changed);

    if (changed)
        motion.applyModifierStackSnapshot (snapshot);
}

void OrbitalisAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    consumePendingModifierStack();

    // Process incoming MIDI (Note triggers & CC mapping / Learn) — lock-free & allocation-free
    motion.setMotionTriggerMode (
        static_cast<orbitalis::MotionEngine::MotionTriggerMode> (motionTriggerParameter->getIndex()));

    const int channelFilter = midiChannel.load (std::memory_order_relaxed);
    const auto& allParams = getParameters();

    for (const auto metadata : midiMessages)
    {
        const auto msg = metadata.getMessage();
        if (channelFilter > 0 && msg.getChannel() != channelFilter)
            continue;

        if (msg.isNoteOn())
        {
            ++activeMidiNotes;
            motion.handleMidiNote (true, activeMidiNotes);
        }
        else if (msg.isNoteOff())
        {
            activeMidiNotes = std::max (0, activeMidiNotes - 1);
            motion.handleMidiNote (false, activeMidiNotes);
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            activeMidiNotes = 0;
            motion.handleMidiNote (false, 0);
        }
        else if (msg.isController())
        {
            const int cc = msg.getControllerNumber();
            if (cc >= 0 && cc < numMidiCcs)
            {
                const int learnTarget = midiLearnParamIndex.exchange (-1, std::memory_order_acq_rel);
                if (learnTarget >= 0 && learnTarget < allParams.size())
                {
                    for (int k = 0; k < numMidiCcs; ++k)
                        if (ccToParam[(size_t) k].load (std::memory_order_relaxed) == learnTarget)
                            ccToParam[(size_t) k].store (-1, std::memory_order_relaxed);
                    ccToParam[(size_t) cc].store (learnTarget, std::memory_order_release);
                    midiMapRevision.fetch_add (1, std::memory_order_release);
                }

                const int pIdx = ccToParam[(size_t) cc].load (std::memory_order_acquire);
                if (pIdx >= 0 && pIdx < allParams.size())
                {
                    const float normValue = static_cast<float> (msg.getControllerValue()) / 127.0f;
                    allParams[pIdx]->setValue (normValue);
                    pendingCcNotify[(size_t) cc].store (normValue, std::memory_order_release);
                    hasPendingCcNotify.store (true, std::memory_order_release);
                }
            }
        }
    }

    if (manualTriggerRequested.exchange (false))
        motion.handleMidiNote (true, activeMidiNotes);

    auto inputBuffer = getBusBuffer (buffer, true, 0);
    auto outputBuffer = getBusBuffer (buffer, false, 0);

    if (inputBuffer.getNumChannels() == 0
        || outputBuffer.getNumChannels() == 0)
    {
        buffer.clear();
        return;
    }

    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0)
        return;

    // Follow the host/track layout. REAPER can change the bus layout when the
    // track channel count changes; rebuilding here keeps the panner in sync.
    if (auto* outputBus = getBus (false, 0))
    {
        const int hostFormat = orbitalis::outputFormatIndexForChannelSet (
            outputBus->getCurrentLayout());

        if (hostFormat >= 0)
        {
            outputLayoutValid = true;

            if (hostFormat != currentOutputFormat)
            {
                currentOutputFormat = hostFormat;
                panner.configure (currentOutputFormat);
            }
        }
        else
        {
            outputLayoutValid = false;
        }
    }

    if (! outputLayoutValid)
    {
        buffer.clear();
        return;
    }


    motion.setControls (readControls());
    acoustic.setInterpolationQuality (
        static_cast<orbitalis::DopplerQuality> (dopplerQuality.load (std::memory_order_relaxed)));
    if(resetRequested.exchange(false)) motion.resetFieldState();
    const bool frozen=freeze->get();
    const auto routing = orbitalis::effectiveInputMode (inputMode->getIndex(), inputBuffer.getNumChannels());
    const bool split = routing == orbitalis::InputMode::split;
    const int particleCount=std::max(split?2:1,particleCountParameter->get());
    int primed = gainLayout == currentOutputFormat ? currentParticleCount : 0;
    gainLayout = currentOutputFormat;
    for(int i=currentParticleCount;i<particleCount;++i) acoustic.reset(i);
    currentParticleCount=particleCount;
    motion.updateVoiceOffsets(particleCount,spreadParameter->get(),orbitSpreadParameter->get()*0.01f,
                              timeSpreadParameter->get(),levelSpreadParameter->get(),split);
    const auto targetMotion = readMotionParameters();

    const float centerXDelta = targetMotion.centerX - currentMotion.centerX;
    const float centerYDelta = targetMotion.centerY - currentMotion.centerY;
    const float centerZDelta = targetMotion.centerZ - currentMotion.centerZ;
    const float radiusDelta = targetMotion.radius - currentMotion.radius;
    const float orbitRateDelta = targetMotion.orbitRate - currentMotion.orbitRate;
    const float azimuthDelta = targetMotion.azimuth - currentMotion.azimuth;

    const float targetDopplerAmount = dopplerParameter->get() * 0.01f;
    const float targetDistanceGainDb = distanceGainParameter->get();
    const float targetAirAmount = airParameter->get() * 0.01f;
    const float dopplerDelta = targetDopplerAmount - currentDopplerAmount;
    const float distanceGainDelta = targetDistanceGainDb - currentDistanceGainDb;
    const float airDelta = targetAirAmount - currentAirAmount;

    const int energyMode = energyModeParameter->getIndex();
    const float energyThresholdDb = energyThresholdParameter->get();
    const float energyAttackSeconds = juce::jmax (0.0001f, energyAttackParameter->get() * 0.001f);
    const float energyReleaseSeconds = juce::jmax (0.001f, energyReleaseParameter->get() * 0.001f);
    motion.configureEnergy(energyMode,energyThresholdDb,energyAttackSeconds,energyReleaseSeconds);
    const float invNumSamples = 1.0f / static_cast<float> (numSamples);
    const int outputChannelsToProcess = juce::jmin (outputBuffer.getNumChannels(),
                                                    orbitalis::maxOutputChannels);

    using Gains = orbitalis::SpatialPanner::Gains;
    std::array<Gains, orbitalis::maxParticles> steps {};
    const float normalisation[] = {
        1.f / std::sqrt (float (split ? 2*((particleCount+1)/2) : particleCount)),
        1.f / std::sqrt (float (split ? 2*(particleCount/2) : particleCount))
    };
    VisualState lastVisualState {};
    const auto input = [&] (int n)
    {
        const float l = inputBuffer.getSample (0,n);
        const float r = routing == orbitalis::InputMode::mono ? 0.f : inputBuffer.getSample (1,n);
        return std::array<float,2> {l,r};
    };
    for (int start = 0; start < numSamples; start += 16)
    {
        const int length = std::min (16, numSamples-start);
        const float ramp = float (start+length) * invNumSamples;
        const float inv = 1.f / float (length);
        // Inspect the small input window before overwriting the shared host buffer.
        for (int j=0; j<length; ++j)
        {
            const auto [l,r] = input (start+j);
            const auto [db,env] = motion.detect (split ? std::max (std::abs(l),std::abs(r))
                : std::abs (routing == orbitalis::InputMode::sum ? (l+r)*0.5f : l), j+1==length);
            lastVisualState.inputLevelDb = db;
            lastVisualState.energyEnvelope = env;
        }
        motion.setStep (length);
        const MotionParameters params {currentMotion.centerX + centerXDelta*ramp,
            currentMotion.centerY + centerYDelta*ramp, currentMotion.centerZ + centerZDelta*ramp,
            currentMotion.radius + radiusDelta*ramp, currentMotion.orbitRate + orbitRateDelta*ramp,
            currentMotion.azimuth + azimuthDelta*ramp};
        if (!frozen && motion.isMotionActive()) motion.advance (params.orbitRate * float(length));
        for (int i=0; i<particleCount; ++i)
        {
            const auto frame = motion.tick (i,params,ramp,lastVisualState.energyEnvelope,frozen);
            const auto& xyz = frame.position;
            const float distance = std::sqrt (xyz[0]*xyz[0]+xyz[1]*xyz[1]+xyz[2]*xyz[2]);
            acoustic.beginRamp (i,distance,currentDopplerAmount+dopplerDelta*ramp,frame.timeOffsetSamples,
                                currentDistanceGainDb+distanceGainDelta*ramp,currentAirAmount+airDelta*ramp,length);
            Gains target {};
            panner.render (xyz[0],xyz[1],xyz[2],target);
            const float gain = normalisation[i&1] * frame.levelGain;
            for (int ch=0; ch<outputChannelsToProcess; ++ch)
            {
                auto& previous = previousGains[(size_t)i][(size_t)ch];
                const float next = target[(size_t)ch]*gain;
                if (i >= primed) previous = next;
                steps[(size_t)i][(size_t)ch] = (next-previous)*inv;
            }
            lastVisualState.particlePositions[(size_t)i] = xyz;
            if (i==0)
            {
                lastVisualState.position = xyz;
                lastVisualState.velocity = frame.velocity;
                lastVisualState.distance = distance;
            }
        }
        primed = particleCount;
        for (int j=0; j<length; ++j)
        {
            const auto [l,r] = input (start+j);
            acoustic.push (l,r,routing);
            Gains mix {};
            for (int i=0; i<particleCount; ++i)
            {
                const float sample = acoustic.read (i);
                for (int ch=0; ch<outputChannelsToProcess; ++ch)
                {
                    auto& gain = previousGains[(size_t)i][(size_t)ch];
                    gain += steps[(size_t)i][(size_t)ch];
                    mix[(size_t)ch] += sample*gain;
                }
            }
            for (int ch=0; ch<outputChannelsToProcess; ++ch)
            {
                auto& peak = lastVisualState.speakerLevels[(size_t)ch];
                peak = std::max (peak,std::abs (mix[(size_t)ch]));
                outputBuffer.setSample (ch,start+j,mix[(size_t)ch]);
            }
        }
    }
    const auto& primary = acoustic.meter (0);
    lastVisualState.dopplerRatio = float (primary.ratio);
    lastVisualState.dopplerDelayMs = float (primary.delay*1000/currentSampleRate);
    lastVisualState.airGainDb = 20.f*std::log10 (std::max (1.e-6f,primary.smoothedAirGain));
    lastVisualState.airCutoffHz = primary.smoothedAirCutoff;
    lastVisualState.azimuthDegrees = juce::radiansToDegrees (std::atan2 (lastVisualState.position[0], lastVisualState.position[2]));
    const auto& pos=lastVisualState.position;
    lastVisualState.elevationDegrees=juce::radiansToDegrees(std::atan2(pos[1],std::hypot(pos[0],pos[2])));
    motion.finishBlock();


    lastVisualState.particleCount = particleCount;
    lastVisualState.outputFormat = currentOutputFormat;
    lastVisualState.motionActive = motion.isMotionActive();
    lastVisualState.midiActive = activeMidiNotes > 0;

    currentMotion = targetMotion;
    currentDopplerAmount = targetDopplerAmount;
    currentDistanceGainDb = targetDistanceGainDb;
    currentAirAmount = targetAirAmount;
    publishVisualState (lastVisualState);

    for (int channel = outputChannelsToProcess; channel < outputBuffer.getNumChannels(); ++channel)
        outputBuffer.clear (channel, 0, numSamples);
}

juce::AudioProcessorEditor* OrbitalisAudioProcessor::createEditor()
{
    return new OrbitalisAudioProcessorEditor (*this);
}

orbitalis::MotionStack OrbitalisAudioProcessor::getModifierStack() const
{
    const juce::SpinLock::ScopedLockType lock (modifierStackLock);
    return uiModifierStack;
}

void OrbitalisAudioProcessor::setModifierStack (const orbitalis::MotionStack& stack)
{
    {
        const juce::SpinLock::ScopedLockType lock (modifierStackLock);
        uiModifierStack = stack;
        modifierStackMailbox.publish (stack);
        modifierStackRevision.fetch_add (1, std::memory_order_release);
    }
    syncForceAxesFromStack (stack);
}

std::uint32_t OrbitalisAudioProcessor::getModifierStackRevision() const noexcept
{
    return modifierStackRevision.load (std::memory_order_acquire);
}

std::unique_ptr<juce::XmlElement> OrbitalisAudioProcessor::createStateXml() const
{
    auto state = std::make_unique<juce::XmlElement> ("Orbitalis");

    state->setAttribute ("version", 10);
    // JUCE's normalised float round trip can perturb an exact zero.
    // All float controls use decimal steps with at most three places.
    const auto stored = [] (const juce::AudioParameterFloat* param)
    {
        const double rounded = std::round (double (param->get()) * 1000.);
        return std::abs (rounded) < 0.5 ? 0.0 : rounded / 1000.;
    };
    for (auto* parameter : fieldParams)
        state->setAttribute (parameter->paramID, stored (parameter));
    for (int s = 0; s < automatedForceSlots; ++s)
        for (int a = 0; a < 3; ++a)
            state->setAttribute (forceAxisParams[(size_t) s][(size_t) a]->paramID,
                                 stored (forceAxisParams[(size_t) s][(size_t) a]));
    state->setAttribute("freeze",freeze->get());
    state->setAttribute("inputMode",inputMode->getIndex());
    state->setAttribute("motionTrigger",motionTriggerParameter->getIndex());
    state->setAttribute ("azimuth", stored (azimuthParameter));
    state->setAttribute ("orbitRate", stored (orbitRateParameter));
    state->setAttribute ("radius", stored (radiusParameter));
    state->setAttribute ("centerX", stored (centerXParameter));
    state->setAttribute ("centerY", stored (centerYParameter));
    state->setAttribute ("centerZ", stored (centerZParameter));
    state->setAttribute ("doppler", stored (dopplerParameter));
    state->setAttribute ("distanceGain", stored (distanceGainParameter));
    state->setAttribute ("air", stored (airParameter));
    state->setAttribute ("energyMode", energyModeParameter->getIndex());
    state->setAttribute ("energyThreshold", stored (energyThresholdParameter));
    state->setAttribute ("energyAttack", stored (energyAttackParameter));
    state->setAttribute ("energyRelease", stored (energyReleaseParameter));
    state->setAttribute ("particles", particleCountParameter->get());
    state->setAttribute ("spread", stored (spreadParameter));
    state->setAttribute ("orbitSpread", stored (orbitSpreadParameter));
    state->setAttribute ("timeSpread", stored (timeSpreadParameter));
    state->setAttribute ("levelSpread", stored (levelSpreadParameter));

    const auto stack = getModifierStack();
    auto* modifiers = state->createNewChildElement ("Modifiers");
    modifiers->setAttribute ("nextId", stack.nextId);

    for (int i = 0; i < stack.count; ++i)
    {
        const auto& modifier = stack.modifiers[(size_t) i];
        auto* element = modifiers->createNewChildElement ("Modifier");
        element->setAttribute ("id", modifier.id);

        element->setAttribute("enabled",modifier.enabled);
        element->setAttribute ("type", modifierTypeToString (modifier.type));
        element->setAttribute ("energy", modifier.energyAmount);

        switch (modifier.type)
        {
            case orbitalis::ModifierType::wind:
                element->setAttribute ("vx", modifier.velocityX);
                element->setAttribute ("vy", modifier.velocityY);
                element->setAttribute ("vz", modifier.velocityZ);
                element->setAttribute ("ax", modifier.accelerationX);
                element->setAttribute ("ay", modifier.accelerationY);
                element->setAttribute ("az", modifier.accelerationZ);
                break;

            case orbitalis::ModifierType::vortex:
                element->setAttribute ("centerX", modifier.vortexCenterX);
                element->setAttribute ("centerZ", modifier.vortexCenterZ);
                element->setAttribute ("radius", modifier.vortexRadius);
                element->setAttribute ("spin", modifier.vortexSpin);
                element->setAttribute ("grip", modifier.vortexGrip);
                element->setAttribute ("pull", modifier.vortexPull);
                break;

            case orbitalis::ModifierType::tether:
                element->setAttribute ("anchorX", modifier.tetherAnchorX);
                element->setAttribute ("anchorY", modifier.tetherAnchorY);
                element->setAttribute ("anchorZ", modifier.tetherAnchorZ);
                element->setAttribute ("stiffness", modifier.tetherStiffness);
                element->setAttribute ("damping", modifier.tetherDamping);
                break;

            case orbitalis::ModifierType::turbulence:
                element->setAttribute ("amount", modifier.turbulenceAmount);
                element->setAttribute ("rate", modifier.turbulenceRate);
                break;

            case orbitalis::ModifierType::random:
                element->setAttribute ("amount", modifier.randomAmount);
                element->setAttribute ("rate", modifier.randomRate);
                break;
        }
    }

    auto* midiMap = state->createNewChildElement ("MidiMap");
    const auto& params = getParameters();
    for (int cc = 0; cc < numMidiCcs; ++cc)
    {
        const int pIdx = ccToParam[(size_t) cc].load (std::memory_order_acquire);
        if (pIdx >= 0 && pIdx < params.size())
        {
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (params[pIdx]))
            {
                auto* entry = midiMap->createNewChildElement ("Map");
                entry->setAttribute ("cc", cc);
                entry->setAttribute ("param", ranged->paramID);
            }
        }
    }

    return state;
}

void OrbitalisAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    destData.reset();
    if (auto state = createStateXml())
        copyXmlToBinary (*state, destData);
}

bool OrbitalisAudioProcessor::loadStateXml (const juce::XmlElement& stateRef)
{
    const auto* state = &stateRef;
    if (! state->hasTagName ("Orbitalis"))
        return false;

    const int version = state->getIntAttribute ("version", 0);
    if (version < 1 || version > 10)
        return false;


    setMotionFrozen(state->getBoolAttribute("freeze",false));
    const int storedMode = state->getIntAttribute ("inputMode", 0);
    inputMode->setValueNotifyingHost (
        inputMode->convertTo0to1 (static_cast<float> (juce::jlimit (0, 2, storedMode))));
    const int storedTrigger = state->getIntAttribute ("motionTrigger", 0);
    motionTriggerParameter->setValueNotifyingHost (
        motionTriggerParameter->convertTo0to1 (static_cast<float> (juce::jlimit (0, 3, storedTrigger))));
    const auto restore = [&] (juce::AudioParameterFloat* parameter, const char* attribute)
    {
        if (! state->hasAttribute (attribute))
            return;

        const double value = state->getDoubleAttribute (attribute);

        if (std::isfinite (value))
            parameter->setValueNotifyingHost (
                parameter->convertTo0to1 (static_cast<float> (value)));
    };

    for (auto* parameter : fieldParams)
    {
        if (state->hasAttribute (parameter->paramID))
            restore (parameter, parameter->paramID.toRawUTF8());
        else
            parameter->setValueNotifyingHost (static_cast<juce::AudioProcessorParameter*>(parameter)->getDefaultValue());
    }
    restore (azimuthParameter, "azimuth");
    restore (orbitRateParameter, "orbitRate");
    restore (radiusParameter, "radius");
    restore (centerXParameter, "centerX");
    restore (centerYParameter, "centerY");
    restore (centerZParameter, "centerZ");
    restore (dopplerParameter, "doppler");
    restore (distanceGainParameter, "distanceGain");
    restore (airParameter, "air");
    restore (energyThresholdParameter, "energyThreshold");
    restore (energyAttackParameter, "energyAttack");
    restore (energyReleaseParameter, "energyRelease");

    if (state->hasAttribute ("energyMode"))
    {
        const int mode = juce::jlimit (0, 1, state->getIntAttribute ("energyMode", 0));
        energyModeParameter->setValueNotifyingHost (mode == 0 ? 0.0f : 1.0f);
    }

    if (version >= 6)
    {
        restore (spreadParameter, "spread");
        restore (orbitSpreadParameter, "orbitSpread");
        restore (timeSpreadParameter, "timeSpread");
        restore (levelSpreadParameter, "levelSpread");

        const int particles = juce::jlimit (1, orbitalis::maxParticles,
                                            state->getIntAttribute ("particles", 8));
        particleCountParameter->setValueNotifyingHost (
            particleCountParameter->convertTo0to1 (static_cast<float> (particles)));
    }
    else
    {
        // Version 5 and earlier only had a single particle, no spread and a 5.1
        // output. Keep old sessions sounding like they did.
        const auto reset = [&] (juce::RangedAudioParameter* parameter, float value)
        {
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        };

        reset (particleCountParameter, 1.0f);
        reset (spreadParameter, 0.0f);
        reset (orbitSpreadParameter, 0.0f);
        reset (timeSpreadParameter, 0.0f);
        reset (levelSpreadParameter, 0.0f);
    }

    orbitalis::MotionStack stack;

    if (version >= 2)
    {
        if (auto* modifiers = state->getChildByName ("Modifiers"))
        {
            stack.nextId = juce::jmax (1, modifiers->getIntAttribute ("nextId", 1));

            for (int i = 0; i < modifiers->getNumChildElements() && stack.count < orbitalis::maxModifiers; ++i)
            {
                auto* element = modifiers->getChildElement (i);

                if (element == nullptr || ! element->hasTagName ("Modifier"))
                    continue;

                orbitalis::MotionModifier modifier;
                modifier.id = element->getIntAttribute ("id", 0);

                modifier.enabled=element->getBoolAttribute("enabled",true);

                if (modifier.id <= 0)
                    continue;

                const auto type = element->getStringAttribute ("type");

                if (! modifierTypeFromString (type, modifier.type))
                    continue;

                modifier.energyAmount = static_cast<float> (element->getDoubleAttribute ("energy", 0.0));

                switch (modifier.type)
                {
                    case orbitalis::ModifierType::wind:
                        modifier.velocityX = static_cast<float> (element->getDoubleAttribute ("vx", 0.0));
                        modifier.velocityY = static_cast<float> (element->getDoubleAttribute ("vy", 0.0));
                        modifier.velocityZ = static_cast<float> (element->getDoubleAttribute ("vz", 0.0));
                        modifier.accelerationX = static_cast<float> (element->getDoubleAttribute ("ax", 0.0));
                        modifier.accelerationY = static_cast<float> (element->getDoubleAttribute ("ay", 0.0));
                        modifier.accelerationZ = static_cast<float> (element->getDoubleAttribute ("az", 0.0));
                        break;

                    case orbitalis::ModifierType::vortex:
                        modifier.vortexCenterX = static_cast<float> (element->getDoubleAttribute ("centerX", 0.0));
                        modifier.vortexCenterZ = static_cast<float> (element->getDoubleAttribute ("centerZ", 0.0));
                        modifier.vortexPull = static_cast<float> (element->getDoubleAttribute ("pull", 0.0));

                        if (element->hasAttribute ("spin"))
                        {
                            modifier.vortexRadius = static_cast<float> (element->getDoubleAttribute ("radius", 10.0));
                            modifier.vortexSpin = static_cast<float> (element->getDoubleAttribute ("spin", 0.5));
                            modifier.vortexGrip = static_cast<float> (element->getDoubleAttribute ("grip", 2.0));
                        }
                        else
                        {
                            // Version 4 and earlier used a constant tangential
                            // acceleration ("swirl"). Approximate it by a target spin.
                            const float oldSwirl = static_cast<float> (element->getDoubleAttribute ("swirl", 0.0));
                            modifier.vortexRadius = 10.0f;
                            modifier.vortexSpin = oldSwirl != 0.0f ? oldSwirl * 0.25f : 0.0f;
                            modifier.vortexGrip = oldSwirl != 0.0f ? 2.0f : 0.0f;
                        }
                        break;

                    case orbitalis::ModifierType::tether:
                        if (element->hasAttribute ("stiffness"))
                        {
                            modifier.tetherAnchorX = static_cast<float> (element->getDoubleAttribute ("anchorX", 0.0));
                            modifier.tetherAnchorY = static_cast<float> (element->getDoubleAttribute ("anchorY", 0.0));
                            modifier.tetherAnchorZ = static_cast<float> (element->getDoubleAttribute ("anchorZ", 0.0));
                            modifier.tetherStiffness = static_cast<float> (element->getDoubleAttribute ("stiffness", 2.0));
                            modifier.tetherDamping = static_cast<float> (element->getDoubleAttribute ("damping", 2.0));
                        }
                        else
                        {
                            // Version 4 and earlier stored an Attractor. Use its
                            // center as the tether anchor and its strength as a
                            // starting stiffness; the damping makes it settle.
                            modifier.tetherAnchorX = static_cast<float> (element->getDoubleAttribute ("centerX", 0.0));
                            modifier.tetherAnchorY = static_cast<float> (element->getDoubleAttribute ("centerY", 0.0));
                            modifier.tetherAnchorZ = static_cast<float> (element->getDoubleAttribute ("centerZ", 0.0));
                            modifier.tetherStiffness = static_cast<float> (element->getDoubleAttribute ("strength", 0.0));
                            modifier.tetherDamping = 2.0f;
                        }
                        break;

                    case orbitalis::ModifierType::turbulence:
                        modifier.turbulenceAmount = static_cast<float> (element->getDoubleAttribute ("amount", 0.5));
                        modifier.turbulenceRate = static_cast<float> (element->getDoubleAttribute ("rate", 0.5));
                        break;

                    case orbitalis::ModifierType::random:
                        modifier.randomAmount = static_cast<float> (element->getDoubleAttribute ("amount", 0.5));
                        modifier.randomRate = static_cast<float> (element->getDoubleAttribute ("rate", 0.5));
                        break;
                }

                stack.modifiers[(size_t) stack.count++] = modifier;
                stack.nextId = juce::jmax (stack.nextId, modifier.id + 1);
            }
        }
    }

    setModifierStack (stack);

    if (version >= 10)
    {
        for (int s = 0; s < automatedForceSlots; ++s)
            for (int a = 0; a < 3; ++a)
                restore (forceAxisParams[(size_t) s][(size_t) a],
                         forceAxisParams[(size_t) s][(size_t) a]->paramID.toRawUTF8());

        if (auto* midiMap = state->getChildByName ("MidiMap"))
        {
            clearAllMidiMappings();
            for (int i = 0; i < midiMap->getNumChildElements(); ++i)
            {
                if (auto* entry = midiMap->getChildElement (i); entry && entry->hasTagName ("Map"))
                {
                    const int cc = entry->getIntAttribute ("cc", -1);
                    const auto paramId = entry->getStringAttribute ("param");
                    const int pIdx = findParameterIndexById (paramId);
                    if (cc >= 0 && cc < numMidiCcs && pIdx >= 0)
                        ccToParam[(size_t) cc].store (pIdx, std::memory_order_release);
                }
            }
            midiMapRevision.fetch_add (1, std::memory_order_release);
        }
    }

    return true;
}

void OrbitalisAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    auto state = getXmlFromBinary (data, sizeInBytes);
    if (state != nullptr)
        loadStateXml (*state);
}

bool OrbitalisAudioProcessor::isBusesLayoutSupported (const juce::AudioProcessor::BusesLayout& layouts) const
{
    const auto inputSet = layouts.getMainInputChannelSet();
    const auto outputSet = layouts.getMainOutputChannelSet();

    if (orbitalis::outputFormatIndexForChannelSet (outputSet) < 0)
        return false;


    if(inputSet==juce::AudioChannelSet::mono() || inputSet==juce::AudioChannelSet::stereo())
        return true;

    return inputSet.size() == outputSet.size();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OrbitalisAudioProcessor();
}

const juce::StringArray& OrbitalisAudioProcessor::factoryNames()
{
    static const juce::StringArray names { "Init Orbit", "Close Doppler Flyby", "Atmos Canopy Swarm",
        "Transient Vortex Burst", "Wind Tunnel Tether", "Stereo Split Cloud" };
    return names;
}

void OrbitalisAudioProcessor::loadFactory (int index)
{
    if (index < 0 || index >= factoryNames().size()) return;
    orbitalis::MotionStack stack;
    // Resolve the entire preset before issuing a single gesture per changed parameter.
    juce::NamedValueSet values;
    auto set = [&] (juce::Identifier key, float value) { values.set (key, value); };
    set ("particleCount", 1);
    set ("levelSpread", 0);
    switch (index)
    {
        case 0: break;
        case 1:
            set ("radius", 8); set ("centerZ", 7.4f); set ("orbitRate", 0.72f);
            set ("doppler", 120); set ("distanceGain", 4); set ("air", 60);
            break;
        case 2:
            set ("particleCount", 16); set ("radius", 5); set ("centerY", 6);
            set ("spread", 3); set ("orbitRate", 0.08f); set ("timeSpread", 46);
            stack.appendPreset (2); set ("fieldDrag", 1.4f);
            break;
        case 3:
            set ("particleCount", 4); set ("energyThreshold", -28); set ("energyAttack", 8);
            set ("energyRelease", 450); set ("orbitRate", 0.05f);
            stack.appendPreset (1);
            stack.modifiers[0].energyAmount = 1;
            stack.modifiers[0].vortexSpin = 1.4f;
            stack.modifiers[0].vortexGrip = 8;
            set ("fieldSpeed", 18);
            break;
        case 4:
            stack.appendPreset (0); stack.modifiers[0].velocityX = 6;
            set ("fieldDrag", 1); set ("fieldSpeed", 6); set ("orbitRate", -0.12f);
            break;
        case 5:
            set ("inputMode", 2); set ("particleCount", 10); set ("spread", 3.5f);
            set ("timeSpread", 38); set ("orbitRate", 0.09f); set ("air", 40);
            stack.appendPreset (3);
            break;
    }
    for (auto* parameter : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
        {
            const juce::Identifier key (ranged->paramID);
            const float normal = values.contains (key) ? ranged->convertTo0to1 (float (values[key]))
                                                       : parameter->getDefaultValue();
            if (std::abs (normal - parameter->getValue()) < 1.e-6f) continue;
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (normal);
            parameter->endChangeGesture();
        }
    setModifierStack (stack);
    requestResetFieldState();
}
