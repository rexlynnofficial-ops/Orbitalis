#include "PluginEditor.h"
#include "AcousticModel.h"
#include <algorithm>
#include <cmath>
#include <numeric>

using namespace juce;
using namespace orbitalis::ui;
using MT = orbitalis::ModifierType;

namespace
{
    enum KnobIndex : int
    {
        kAzimuth = 0,
        kOrbitRate,
        kCenterX,
        kCenterY,
        kCenterZ,
        kRadius,
        kSpread,
        kOrbitSpread,
        kTimeSpread,
        kLevelSpread,
        kDoppler,
        kDistanceGain,
        kAir,
        kEnergyThreshold,
        kEnergyAttack,
        kEnergyRelease
    };

    struct ModifierParameterSpec
    {
        const char* label;
        double minimum;
        double maximum;
        double interval;
    };

    const std::array<ModifierParameterSpec, 6> windParameterSpecs {{
        { "Velocity X (m/s)", -50.0, 50.0, 0.01 },
        { "Velocity Y (m/s)", -50.0, 50.0, 0.01 },
        { "Velocity Z (m/s)", -50.0, 50.0, 0.01 },
        { "Accel X (m/s\xc2\xb2)", -20.0, 20.0, 0.01 },
        { "Accel Y (m/s\xc2\xb2)", -20.0, 20.0, 0.01 },
        { "Accel Z (m/s\xc2\xb2)", -20.0, 20.0, 0.01 }
    }};

    const std::array<ModifierParameterSpec, 6> vortexParameterSpecs {{
        { "Center X (m)", -20.0, 20.0, 0.01 },
        { "Center Z (m)", -20.0, 20.0, 0.01 },
        { "Radius (m)", 1.0, 50.0, 0.01 },
        { "Spin (Hz)", -5.0, 5.0, 0.01 },
        { "Grip (1/s)", 0.0, 20.0, 0.01 },
        { "Pull (m/s\xc2\xb2)", -20.0, 20.0, 0.01 }
    }};

    const std::array<ModifierParameterSpec, 5> tetherParameterSpecs {{
        { "Anchor X (m)", -20.0, 20.0, 0.01 },
        { "Anchor Y (m)", -20.0, 20.0, 0.01 },
        { "Anchor Z (m)", -20.0, 20.0, 0.01 },
        { "Stiffness (1/s\xc2\xb2)", 0.0, 20.0, 0.01 },
        { "Damping (1/s)", 0.0, 20.0, 0.01 }
    }};

    const std::array<ModifierParameterSpec, 2> turbulenceParameterSpecs {{
        { "Amount (m/s\xc2\xb2)", 0.0, 20.0, 0.01 },
        { "Rate (Hz)", 0.0, 10.0, 0.01 }
    }};

    const std::array<ModifierParameterSpec, 2> randomParameterSpecs {{
        { "Amount (m)", 0.0, 10.0, 0.01 },
        { "Rate (Hz)", 0.0, 10.0, 0.01 }
    }};

    struct ModifierTypeSpec
    {
        const char* name;
        const char* shortName;
        const ModifierParameterSpec* parameters;
        int parameterCount;
    };

    const ModifierTypeSpec& modifierTypeSpec (orbitalis::ModifierType type)
    {
        static const ModifierTypeSpec wind       { "Wind",       "Wind",   windParameterSpecs.data(), 6 };
        static const ModifierTypeSpec vortex     { "Vortex",     "Vortex", vortexParameterSpecs.data(), 6 };
        static const ModifierTypeSpec tether     { "Tether",     "Tether", tetherParameterSpecs.data(), 5 };
        static const ModifierTypeSpec turbulence { "Turbulence", "Turb",   turbulenceParameterSpecs.data(), 2 };
        static const ModifierTypeSpec random     { "Random",     "Random", randomParameterSpecs.data(), 2 };

        switch (type)
        {
            case orbitalis::ModifierType::wind:       return wind;
            case orbitalis::ModifierType::vortex:     return vortex;
            case orbitalis::ModifierType::tether:     return tether;
            case orbitalis::ModifierType::turbulence: return turbulence;
            case orbitalis::ModifierType::random:     return random;
        }
        return wind;
    }

    constexpr MT kinds[] { MT::vortex, MT::wind, MT::tether, MT::turbulence, MT::random };

    Colour tone (MT m)
    {
        // Cohesive warm amber/gold family for all Force Fields so they never clash
        // with the pure solid blue SpinTracer particles or neutral slate speakers.
        switch (m)
        {
            case MT::vortex:     return rgb (0xf5a524);
            case MT::wind:       return rgb (0xeab308);
            case MT::tether:     return rgb (0xf97316);
            case MT::turbulence: return rgb (0xd99b43);
            case MT::random:     return rgb (0xe08a3c);
        }
        return rgb (0xf5a524);
    }

    struct FieldPanel final : Component
    {
        std::array<Encoder, 5> enc;
        explicit FieldPanel (OrbitalisAudioProcessor& p)
        {
            const char* labels[] { "Range", "Direction", "Focus", "Drag", "Speed" };
            for (size_t i = 0; i < enc.size(); ++i)
            {
                auto& e = enc[i];
                auto& par = p.fieldParameter (int (i));
                e.caption = labels[i];
                e.bind (par);
                e.unit = " " + par.getLabel();
                addAndMakeVisible (e);
                e.setBounds (6 + int (i) * 94, 10, 94, 114);
            }
            setSize (482, 134);
        }
        Skin panelSkin;
        ~FieldPanel() override { setLookAndFeel (nullptr); }
        void paint (Graphics& g) override { metal (g, getLocalBounds(), panelSkin.t); }
    };

    constexpr int stageW = 1062;
    constexpr int stageH = 500;
    constexpr float stageCx = stageW * 0.5f;   // 531.0f
    constexpr float stageCy = stageH * 0.5f;   // 250.0f
    constexpr float stageRadiusPx = 205.0f;
    const Rectangle<int> scalePillBounds (stageW - 98, 10, 88, 24);

    float db (float v)   { return Decibels::gainToDecibels (v, -60.0f); }
    float norm (float v) { return jlimit (0.0f, 1.0f, 1.0f + v / 60.0f); }

    enum ModifierAction { toggleEffect = 1, duplicateEffect, restoreDefaults, resetFields };
}

//==============================================================================
// FabFilter-style floating VOICES HUD on the particle stage
//==============================================================================
Observatory::FloatingVoicesHud::FloatingVoicesHud (Observatory& o)
    : owner (o)
{
    setRepaintsOnMouseActivity (true);
    setMouseCursor (MouseCursor::UpDownResizeCursor);
}

void Observatory::FloatingVoicesHud::setCount (int c)
{
    if (count != c)
    {
        count = c;
        repaint();
    }
}

void Observatory::FloatingVoicesHud::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const auto accent = owner.settings.primaryParticleColour();

    g.setColour (rgb (0x0c1118).withAlpha (0.86f));
    g.fillRoundedRectangle (b, 15.0f);
    g.setColour (isMouseOverOrDragging() ? accent.withAlpha (0.85f) : rgb (0x364454).withAlpha (0.85f));
    g.drawRoundedRectangle (b, 15.0f, 1.2f);

    text (g, "VOICES", 10, 0, 50, getHeight(), rgb (0x9bb0c4), 10.2f, true, Justification::centredLeft);

    const bool canLess = count > 1;
    const bool canMore = count < orbitalis::maxParticles;
    g.setColour (rgb (0x18212d));
    g.fillRoundedRectangle (62.0f, 5.0f, 20.0f, 22.0f, 6.0f);
    g.fillRoundedRectangle (112.0f, 5.0f, 20.0f, 22.0f, 6.0f);

    text (g, "-", 62, 4, 20, 22, canLess ? Colours::white : rgb (0x4c5a69), 14.0f, true);
    text (g, "+", 112, 4, 20, 22, canMore ? Colours::white : rgb (0x4c5a69), 13.5f, true);
    text (g, String (count), 82, 0, 30, getHeight(), accent.brighter (0.25f), 13.5f, true);
}

void Observatory::FloatingVoicesHud::mouseDown (const MouseEvent& e)
{
    if (e.x >= 58 && e.x <= 82)
    {
        owner.setVoiceCountFromUi (jmax (1, count - 1));
        dragging = false;
        return;
    }
    if (e.x >= 110)
    {
        owner.setVoiceCountFromUi (jmin (orbitalis::maxParticles, count + 1));
        dragging = false;
        return;
    }
    dragStartCount = count;
    dragging = true;
}

void Observatory::FloatingVoicesHud::mouseDrag (const MouseEvent& e)
{
    if (! dragging)
        return;
    const int delta = -e.getDistanceFromDragStartY() / 10;
    owner.setVoiceCountFromUi (jlimit (1, orbitalis::maxParticles, dragStartCount + delta));
}

void Observatory::FloatingVoicesHud::mouseUp (const MouseEvent&)
{
    dragging = false;
}

void Observatory::FloatingVoicesHud::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) < 1.0e-4f)
        return;
    owner.setVoiceCountFromUi (jlimit (1, orbitalis::maxParticles, count + (w.deltaY > 0.0f ? 1 : -1)));
}

//==============================================================================
// Observatory
//==============================================================================
Observatory::Param& Observatory::param (const String& id)
{
    for (auto* p : audioProcessor.getParameters())
        if (auto* r = dynamic_cast<Param*> (p); r && r->paramID == id)
            return *r;
    jassertfalse;
    std::terminate();
}

void Observatory::showScale (int n)
{
    const auto label = String (n) + "%";
    if (zoomBtn.getButtonText() != label)
        zoomBtn.setButtonText (label);
}

void Observatory::applySettings (const UserSettings& next, bool save)
{
    settings = next;
    skin.apply (settings.theme);
    audioProcessor.setDopplerQuality (settings.dopplerQuality);
    audioProcessor.setMidiChannel (settings.midiChannel);
    if (save)
        settings.save();
    sendLookAndFeelChange();
    invalidateFaceplate();
    invalidateStageBg();
    envScopeView.repaint();
    voicesHud.repaint();
}

void Observatory::set3DCameraMode (Camera3DMode mode)
{
    if (camMode == Camera3DMode::free && mode != Camera3DMode::free)
    {
        savedFreeYaw = yaw;
        savedFreePitch = pitch;
    }

    camMode = mode;
    if (camMode == Camera3DMode::free)
    {
        yaw = savedFreeYaw;
        pitch = savedFreePitch;
    }
    else if (camMode == Camera3DMode::elevation)
    {
        pitch = 0.0f;
    }
    else if (camMode == Camera3DMode::plan)
    {
        yaw = 0.0f;
        pitch = MathConstants<float>::halfPi;
    }

    for (int i = 0; i < 3; ++i)
        camModeBtns[size_t (i)].setToggleState (int (camMode) == i, dontSendNotification);

    invalidateStageBg();
}

int Observatory::forceFieldToAxis (orbitalis::ModifierType type, int fieldIndex) const noexcept
{
    switch (type)
    {
        case MT::wind:
        case MT::tether:
            return (fieldIndex >= 0 && fieldIndex < 3) ? fieldIndex : -1;
        case MT::vortex:
            if (fieldIndex == 0) return 0; // X
            if (fieldIndex == 1) return 2; // Z
            return -1;
        case MT::turbulence:
        case MT::random:
            return -1;
    }
    return -1;
}

void Observatory::beginForceAxisGesture (int slot, int axis)
{
    if (auto* p = audioProcessor.forceAxisParameter (slot, axis))
        p->beginChangeGesture();
}

void Observatory::setForceAxisValue (int slot, int axis, float value)
{
    if (auto* p = audioProcessor.forceAxisParameter (slot, axis))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void Observatory::endForceAxisGesture (int slot, int axis)
{
    if (auto* p = audioProcessor.forceAxisParameter (slot, axis))
        p->endChangeGesture();
}

void Observatory::syncAutomatedForceAxesFromProcessor()
{
    if (drag >= 0)
        return;

    bool selectedChanged = false;
    const int limitSlots = jmin (workingStack.count, OrbitalisAudioProcessor::automatedForceSlots);
    for (int s = 0; s < limitSlots; ++s)
    {
        auto& m = workingStack.modifiers[size_t (s)];
        auto readAxis = [this, s] (int a) -> float
        {
            auto* p = audioProcessor.forceAxisParameter (s, a);
            return p ? p->get() : 0.0f;
        };

        auto syncFloat = [&] (float& dst, float val)
        {
            if (std::abs (dst - val) > 0.005f)
            {
                dst = val;
                if (s == selectedModifierIndex)
                    selectedChanged = true;
            }
        };

        if (m.type == MT::wind)
        {
            syncFloat (m.velocityX, readAxis (0));
            syncFloat (m.velocityY, readAxis (1));
            syncFloat (m.velocityZ, readAxis (2));
        }
        else if (m.type == MT::vortex)
        {
            syncFloat (m.vortexCenterX, jlimit (-20.0f, 20.0f, readAxis (0)));
            syncFloat (m.vortexCenterZ, jlimit (-20.0f, 20.0f, readAxis (2)));
        }
        else if (m.type == MT::tether)
        {
            syncFloat (m.tetherAnchorX, jlimit (-20.0f, 20.0f, readAxis (0)));
            syncFloat (m.tetherAnchorY, jlimit (-20.0f, 20.0f, readAxis (1)));
            syncFloat (m.tetherAnchorZ, jlimit (-20.0f, 20.0f, readAxis (2)));
        }
    }

    if (selectedChanged)
    {
        const ScopedValueSetter<bool> guard (updatingModifierControls, true);
        for (int i : { 0, 1, 2 })
            if (force[size_t (i)].isVisible() && ! force[size_t (i)].isMouseButtonDown())
                force[size_t (i)].setValue (getModifierFieldValue (i), dontSendNotification);
    }
}

void Observatory::showKnobMidiMenu (int paramIndex, Encoder& enc)
{
    if (paramIndex < 0)
        return;

    const int mappedCc = audioProcessor.getMidiCcForParam (paramIndex);
    const bool isLearning = (audioProcessor.getMidiLearnParamIndex() == paramIndex);

    PopupMenu menu;
    menu.setLookAndFeel (&skin);
    menu.addSectionHeader (enc.caption.toUpperCase());
    menu.addItem (1, isLearning ? "Cancel MIDI Learn" : "MIDI Learn (Move Controller CC)");
    if (mappedCc >= 0)
        menu.addItem (2, "Clear MIDI CC  (CC #" + String (mappedCc) + ")");
    menu.addSeparator();
    menu.addItem (3, "Type Exact Value...");
    menu.addItem (4, "Reset to Default");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&enc),
        [safe = Component::SafePointer<Observatory> (this), paramIndex, isLearning, &enc] (int r)
        {
            if (! safe || r <= 0)
                return;
            if (r == 1)
            {
                if (isLearning) safe->audioProcessor.cancelMidiLearn();
                else            safe->audioProcessor.startMidiLearn (paramIndex);
                safe->refreshKnobMidiBadges();
            }
            else if (r == 2)
            {
                safe->audioProcessor.clearMidiCcForParam (paramIndex);
                safe->refreshKnobMidiBadges();
            }
            else if (r == 3)
            {
                enc.openInlineNumericEditor();
            }
            else if (r == 4)
            {
                if (enc.isDoubleClickReturnEnabled())
                    enc.setValue (enc.getDoubleClickReturnValue(), sendNotificationSync);
            }
        });
}

void Observatory::refreshKnobMidiBadges()
{
    const int learnIdx = audioProcessor.getMidiLearnParamIndex();
    const auto rev = audioProcessor.getMidiMapRevision();
    lastMidiMapRevision = rev;
    lastMidiLearnParam = learnIdx;

    auto updateEnc = [this, learnIdx] (Encoder& e, int pIdx)
    {
        if (pIdx < 0)
        {
            e.setMidiStatus ({}, false);
            return;
        }
        const int cc = audioProcessor.getMidiCcForParam (pIdx);
        e.setMidiStatus (cc >= 0 ? ("CC" + String (cc)) : String(), learnIdx == pIdx);
    };

    for (size_t i = 0; i < knobs.size(); ++i)
        updateEnc (knobs[i], knobParamIndices[i]);

    if (isPositiveAndBelow (selectedModifierIndex, workingStack.count))
    {
        const auto& m = workingStack.modifiers[size_t (selectedModifierIndex)];
        for (int i = 0; i < 6; ++i)
        {
            const int axis = forceFieldToAxis (m.type, i);
            int pIdx = -1;
            if (axis >= 0 && selectedModifierIndex < OrbitalisAudioProcessor::automatedForceSlots)
                if (auto* fp = audioProcessor.forceAxisParameter (selectedModifierIndex, axis))
                    pIdx = audioProcessor.findParameterIndexById (fp->paramID);
            updateEnc (force[size_t (i)], pIdx);
        }
        const auto& slotParam = audioProcessor.fieldParameter (5 + selectedModifierIndex);
        updateEnc (force[7], audioProcessor.findParameterIndexById (slotParam.paramID));
    }
}

void Observatory::setVoiceCountFromUi (int newCount)
{
    const int clamped = jlimit (1, orbitalis::maxParticles, newCount);
    if (clamped == voiceCount)
        return;
    voicesAttachment->setValueAsCompleteGesture (float (clamped));
}

void Observatory::loadFactoryPreset (int index)
{
    const auto& names = audioProcessor.factoryNames();
    if (names.isEmpty())
        return;
    const int clamped = (index % names.size() + names.size()) % names.size();
    audioProcessor.loadFactory (clamped);
    currentPresetFlatIndex = clamped;
    currentPresetName = names[clamped];
    currentUserPresetFile = File();
    presetBtn.setButtonText (currentPresetName);
    selectedModifierIndex = -1;
    loadStackFromProcessor();
    for (auto& tr : particleTrails) tr.clear();
}

void Observatory::loadUserPresetFile (const File& file)
{
    if (! PresetManager::loadUserPreset (audioProcessor, file))
        return;
    currentUserPresetFile = file;
    currentPresetName = file.getFileNameWithoutExtension();
    presetBtn.setButtonText (currentPresetName);

    const auto all = PresetManager::scanAll();
    currentPresetFlatIndex = -1;
    for (size_t i = 0; i < all.size(); ++i)
        if (! all[i].isFactory && all[i].file == file)
            currentPresetFlatIndex = int (i);

    selectedModifierIndex = -1;
    loadStackFromProcessor();
    for (auto& tr : particleTrails) tr.clear();
}

void Observatory::stepPreset (int delta)
{
    const auto all = PresetManager::scanAll();
    if (all.empty())
        return;
    const int count = int (all.size());
    const int nextIndex = currentPresetFlatIndex < 0
                              ? (delta > 0 ? 0 : count - 1)
                              : (currentPresetFlatIndex + delta + count) % count;
    const auto& entry = all[size_t (nextIndex)];
    if (entry.isFactory)
        loadFactoryPreset (entry.factoryIndex);
    else
        loadUserPresetFile (entry.file);
}

void Observatory::promptSavePreset()
{
    auto* dialog = new AlertWindow ("Save User Preset",
                                    "Save into ~/Library/Audio/Presets/G14 Sound/Orbitalis",
                                    MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&skin);
    dialog->addTextEditor ("name", currentUserPresetFile.existsAsFile()
                                       ? currentUserPresetFile.getFileNameWithoutExtension()
                                       : currentPresetName,
                           "Preset Name:");
    dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    dialog->enterModalState (true,
        ModalCallbackFunction::create ([safe = Component::SafePointer<Observatory> (this), dialog] (int result)
        {
            const auto name = dialog->getTextEditorContents ("name").trim();
            dialog->setLookAndFeel (nullptr);
            if (! safe || result != 1 || name.isEmpty())
                return;
            const auto saved = PresetManager::saveUserPreset (safe->audioProcessor, name);
            if (saved.existsAsFile())
            {
                safe->currentUserPresetFile = saved;
                safe->currentPresetName = saved.getFileNameWithoutExtension();
                safe->presetBtn.setButtonText (safe->currentPresetName);
                const auto all = PresetManager::scanAll();
                for (size_t i = 0; i < all.size(); ++i)
                    if (! all[i].isFactory && all[i].file == saved)
                        safe->currentPresetFlatIndex = int (i);
            }
        }), true);
}

void Observatory::showPresetMenu()
{
    PopupMenu menu;
    menu.setLookAndFeel (&skin);

    menu.addSectionHeader ("FACTORY PRESETS");
    const auto& factory = audioProcessor.factoryNames();
    for (int i = 0; i < factory.size(); ++i)
    {
        const bool active = (! currentUserPresetFile.existsAsFile() && currentPresetName == factory[i]);
        menu.addItem (100 + i, factory[i], true, active);
    }

    const auto userFiles = PresetManager::scanUserPresets();
    menu.addSeparator();
    menu.addSectionHeader ("USER PRESETS");
    if (userFiles.empty())
    {
        menu.addItem (999, "(No user presets saved yet)", false, false);
    }
    else
    {
        for (size_t i = 0; i < userFiles.size(); ++i)
        {
            const bool active = (currentUserPresetFile == userFiles[i]);
            menu.addItem (1000 + int (i), userFiles[i].getFileNameWithoutExtension(), true, active);
        }
    }

    menu.addSeparator();
    menu.addItem (1, "Save Preset...");
    menu.addItem (2, "Delete Current User Preset", currentUserPresetFile.existsAsFile());
    menu.addItem (3, "Open Presets Folder");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetBtn),
        [safe = Component::SafePointer<Observatory> (this), userFiles] (int result)
        {
            if (! safe || result <= 0)
                return;
            if (result == 1)
                safe->promptSavePreset();
            else if (result == 2)
            {
                if (PresetManager::deleteUserPreset (safe->currentUserPresetFile))
                {
                    safe->currentUserPresetFile = File();
                    safe->currentPresetName = "Unsaved";
                    safe->presetBtn.setButtonText (safe->currentPresetName);
                }
            }
            else if (result == 3)
                PresetManager::revealPresetsFolder();
            else if (result >= 100 && result < 1000)
                safe->loadFactoryPreset (result - 100);
            else if (result >= 1000 && size_t (result - 1000) < userFiles.size())
                safe->loadUserPresetFile (userFiles[size_t (result - 1000)]);
        });
}

void Observatory::promptSaveFieldPreset()
{
    auto* dialog = new AlertWindow ("Save Force Field Preset",
                                    "Save into ~/Library/Audio/Presets/G14 Sound/Orbitalis/Field Presets",
                                    MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&skin);
    dialog->addTextEditor ("name", "My Force Field", "Field Preset Name:");
    dialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    dialog->enterModalState (true,
        ModalCallbackFunction::create ([safe = Component::SafePointer<Observatory> (this), dialog] (int result)
        {
            const auto name = dialog->getTextEditorContents ("name").trim();
            dialog->setLookAndFeel (nullptr);
            if (! safe || result != 1 || name.isEmpty())
                return;
            PresetManager::saveUserFieldPreset (safe->workingStack, name);
        }), true);
}

void Observatory::showFieldPresetMenu()
{
    PopupMenu menu;
    menu.setLookAndFeel (&skin);

    menu.addSectionHeader ("FACTORY FORCE FIELDS  (REPLACES STACK)");
    const char* factoryFields[] { "Crosswind", "Whirlpool", "Buffeting", "Jitter" };
    for (int i = 0; i < 4; ++i)
        menu.addItem (100 + i, factoryFields[i]);

    const auto userFields = PresetManager::scanUserFieldPresets();
    menu.addSeparator();
    menu.addSectionHeader ("USER FIELD PRESETS");
    if (userFields.empty())
    {
        menu.addItem (999, "(No user field presets saved yet)", false, false);
    }
    else
    {
        for (size_t i = 0; i < userFields.size(); ++i)
            menu.addItem (1000 + int (i), userFields[i].getFileNameWithoutExtension());
    }

    menu.addSeparator();
    menu.addItem (1, "Save Current Field...", workingStack.count > 0);
    menu.addItem (2, "Clear All Force Slots", workingStack.count > 0);

    if (! userFields.empty())
    {
        PopupMenu delMenu;
        delMenu.setLookAndFeel (&skin);
        for (size_t i = 0; i < userFields.size(); ++i)
            delMenu.addItem (2000 + int (i), userFields[i].getFileNameWithoutExtension());
        menu.addSubMenu ("Delete User Field Preset", delMenu);
    }

    menu.addItem (3, "Open Field Presets Folder");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&appendBtn),
        [safe = Component::SafePointer<Observatory> (this), userFields] (int result)
        {
            if (! safe || result <= 0)
                return;
            if (result == 1)
            {
                safe->promptSaveFieldPreset();
            }
            else if (result == 2)
            {
                safe->workingStack = orbitalis::MotionStack {};
                safe->selectedModifierIndex = -1;
                safe->commitStack();
                safe->audioProcessor.requestResetFieldState();
                safe->updateModifierList();
                safe->updateModifierControls();
            }
            else if (result == 3)
            {
                PresetManager::revealFieldPresetsFolder();
            }
            else if (result >= 100 && result < 104)
            {
                safe->workingStack = orbitalis::MotionStack {};
                if (safe->workingStack.appendPreset (result - 100))
                    safe->selectedModifierIndex = 0;
                else
                    safe->selectedModifierIndex = -1;
                safe->commitStack();
                safe->audioProcessor.requestResetFieldState();
                safe->updateModifierList();
                safe->updateModifierControls();
            }
            else if (result >= 1000 && size_t (result - 1000) < userFields.size())
            {
                orbitalis::MotionStack loaded;
                if (PresetManager::loadUserFieldPreset (userFields[size_t (result - 1000)], loaded))
                {
                    safe->workingStack = loaded;
                    safe->selectedModifierIndex = loaded.count > 0 ? 0 : -1;
                    safe->commitStack();
                    safe->audioProcessor.requestResetFieldState();
                    safe->updateModifierList();
                    safe->updateModifierControls();
                }
            }
            else if (result >= 2000 && size_t (result - 2000) < userFields.size())
            {
                PresetManager::deleteUserFieldPreset (userFields[size_t (result - 2000)]);
            }
        });
}

void Observatory::openSettingsOverlay()
{
    auto panel = std::make_unique<SettingsOverlay> (audioProcessor, settings,
        [safe = Component::SafePointer<Observatory> (this)] (const UserSettings& updated)
        {
            if (safe)
                safe->applySettings (updated, true);
        });
    CallOutBox::launchAsynchronously (std::move (panel), settingsBtn.getBounds(), this);
}

Observatory::Observatory (OrbitalisAudioProcessor& p)
    : audioProcessor (p),
      stageView (*this),
      envScopeView (*this),
      voicesHud (*this)
{
    setOpaque (true);
    setLookAndFeel (&skin);

    auto makeBtn = [this] (TextButton& b, String name, int x, int y, int w, int h, std::function<void()> click)
    {
        addAndMakeVisible (b);
        b.setBounds (x, y, w, h);
        b.setButtonText (name);
        b.onClick = std::move (click);
    };

    // --- Top Bar (y = 0..44) — Pure Spatial Motion Effect ---
    makeBtn (zoomBtn, "100%", 244, 12, 50, 20, [this]
    {
        showChoices (zoomBtn, { "75%", "85%", "100%", "115%", "125%" }, [this] (int i)
        {
            constexpr int sizes[] { 75, 85, 100, 115, 125 };
            if (resizePercent)
                resizePercent (sizes[i]);
        });
    });

    makeBtn (prevBtn, String::fromUTF8 ("\xe2\x97\x80"), 320, 8, 26, 28, [this] { stepPreset (-1); });
    makeBtn (presetBtn, currentPresetName, 348, 8, 240, 28, [this] { showPresetMenu(); });
    presetBtn.getProperties().set ("display", true);
    makeBtn (nextBtn, String::fromUTF8 ("\xe2\x96\xb6"), 590, 8, 26, 28, [this] { stepPreset (1); });
    makeBtn (savePresetBtn, "SAVE", 622, 10, 52, 24, [this] { promptSavePreset(); });

    // Pure 2D / 3D toggle
    const char* viewNames[] { "2D", "3D" };
    for (int i = 0; i < 2; ++i)
    {
        makeBtn (viewBtns[size_t (i)], viewNames[i], 706 + i * 48, 10, 46, 24, [this, i]
        {
            dome = (i == 1);
            viewBtns[0].setToggleState (! dome, dontSendNotification);
            viewBtns[1].setToggleState (dome, dontSendNotification);
            for (auto& cb : camModeBtns)
                cb.setVisible (dome);
            invalidateStageBg();
        });
    }
    viewBtns[0].setToggleState (true, dontSendNotification);

    // Input Bus routing (CH1 / SUM / SPLIT)
    const char* inputNames[] { "CH1", "SUM", "SPLIT" };
    const int inputWidths[] { 52, 52, 60 };
    int ix = 830;
    for (int i = 0; i < 3; ++i)
    {
        makeBtn (inputBtns[size_t (i)], inputNames[i], ix, 10, inputWidths[i], 24, [this, i]
        {
            inputAttachment->setValueAsCompleteGesture (float (i));
        });
        ix += inputWidths[i] + 4;
    }
    inputAttachment = std::make_unique<ParameterAttachment> (param ("inputMode"), [this] (float v)
    {
        for (int i = 0; i < 3; ++i)
            inputBtns[size_t (i)].setToggleState (i == roundToInt (v), dontSendNotification);
    });
    inputAttachment->sendInitialUpdate();

    makeBtn (zeroBtn, "ZERO", 1044, 8, 76, 28, [this]
    {
        audioProcessor.requestResetFieldState();
        for (auto& tr : particleTrails) tr.clear();
        stageView.repaint();
    });
    makeBtn (freezeBtn, "FREEZE", 1128, 8, 86, 28, {});
    for (auto* b : { &zeroBtn, &freezeBtn })
        b->getProperties().set ("action", true);
    freezeBtn.setClickingTogglesState (true);
    freezeBinding = std::make_unique<ButtonParameterAttachment> (param ("freeze"), freezeBtn);

    makeBtn (settingsBtn, "", 1284, 8, 34, 28, [this] { openSettingsOverlay(); });
    settingsBtn.getProperties().set ("gear", true);
    settingsBtn.setTooltip ("Settings (Theme, Colours, Grid, Particle IDs, Doppler, MIDI CC)");

    // --- Middle Opaque Stage & Meters Viewport ---
    addAndMakeVisible (stageView);
    stageView.setBounds (6, 50, 1348, 500);

    // 3D View Angle Mode Selector floating inside stageView (visible in 3D mode only)
    const char* camLabels[] { "FREE", "ELEV", "PLAN" };
    const char* camTips[] {
        "Free 3D Perspective (Drag empty space to orbit; Shift-drag handle for Y)",
        "Elevation / Side View (Drag handles directly up/down for Y height)",
        "Plan / Top-Down View (Pure horizontal XZ plane)"
    };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = camModeBtns[size_t (i)];
        stageView.addChildComponent (b);
        b.setButtonText (camLabels[i]);
        b.setTooltip (camTips[i]);
        b.setBounds (stageW - 286 + i * 60, 10, 56, 24);
        b.onClick = [this, i] { set3DCameraMode (static_cast<Camera3DMode> (i)); };
    }
    camModeBtns[0].setToggleState (true, dontSendNotification);

    // FabFilter-style floating Voices HUD inside stageView
    stageView.addAndMakeVisible (voicesHud);
    voicesHud.setBounds (16, 424, 140, 32);

    voicesAttachment = std::make_unique<ParameterAttachment> (param ("particleCount"), [this] (float v)
    {
        voiceCount = roundToInt (v);
        voicesHud.setCount (voiceCount);
    });
    voicesAttachment->sendInitialUpdate();

    // --- Bottom Console: 02 UFI Action Bar ---
    for (int i = 0; i < 5; ++i)
    {
        auto& b = addBtns[size_t (i)];
        const auto kind = kinds[i];
        makeBtn (b, i == 4 ? "+RAND" : "+" + String (modifierTypeSpec (kind).shortName).toUpperCase(),
                 462 + i * 68, 592, 64, 23, [this, kind] { addModifier (kind); });
        b.getProperties().set ("tint", static_cast<int64> (tone (kind).getARGB()));
    }

    makeBtn (appendBtn, String::fromUTF8 ("Presets \xe2\x96\xbe"), 808, 592, 82, 23, [this]
    {
        showFieldPresetMenu();
    });

    makeBtn (fieldAutoBtn, "Field Auto", 896, 592, 88, 23, [this]
    {
        auto panel = std::make_unique<FieldPanel> (audioProcessor);
        panel->panelSkin.apply (settings.theme);
        panel->setLookAndFeel (&panel->panelSkin);
        CallOutBox::launchAsynchronously (std::move (panel), fieldAutoBtn.getBounds(), this);
    });

    makeBtn (backBtn, "<", 462, 621, 20, 32, [this]
    {
        firstSlot = jmax (0, firstSlot - 1);
        invalidateFaceplate();
    });
    makeBtn (forwardBtn, ">", 964, 621, 20, 32, [this]
    {
        firstSlot = jmin (jmax (0, workingStack.count - 4), firstSlot + 1);
        invalidateFaceplate();
    });

    // --- Bottom Console: 03 Acoustics & Env Header (Audio-Native FREE/LEVEL + full TRIG/FOLLOW) ---
    makeBtn (motionTriggerBtn, String::fromUTF8 ("FREE \xe2\x96\xbe"), 1126, 563, 72, 20, [this]
    {
        PopupMenu menu;
        menu.setLookAndFeel (&skin);
        menu.addSectionHeader ("MOTION TRIGGER MODE");
        menu.addItem (1, "Free-Run (Continuous)", true, motionTriggerIndex == 0);
        menu.addItem (2, "Level Trigger (Audio Threshold)", true, motionTriggerIndex == 1);
        menu.addSeparator();
        menu.addItem (10, "Fire Manual Trigger Now", motionTriggerIndex != 0);
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&motionTriggerBtn),
            [safe = Component::SafePointer<Observatory> (this)] (int r)
            {
                if (! safe || r <= 0) return;
                if (r == 10)
                {
                    safe->audioProcessor.requestManualTrigger();
                    return;
                }
                safe->motionTriggerAttachment->setValueAsCompleteGesture (float (r - 1));
            });
    });
    motionTriggerBtn.setTooltip ("Motion Trigger Mode: Free-Run or Audio Level Trigger");

    motionTriggerAttachment = std::make_unique<ParameterAttachment> (param ("motionTrigger"), [this] (float v)
    {
        motionTriggerIndex = jlimit (0, 1, roundToInt (v));
        motionTriggerBtn.setButtonText (String (motionTriggerIndex == 0 ? "FREE" : "LEVEL")
                                        + String::fromUTF8 (" \xe2\x96\xbe"));
        motionTriggerBtn.setToggleState (motionTriggerIndex != 0, dontSendNotification);
        stageView.repaint();
    });
    motionTriggerAttachment->sendInitialUpdate();

    makeBtn (energyModeBtns[0], "TRIG",   1204, 563, 62, 20, [this] { energyAttachment->setValueAsCompleteGesture (0.0f); });
    makeBtn (energyModeBtns[1], "FOLLOW", 1270, 563, 76, 20, [this] { energyAttachment->setValueAsCompleteGesture (1.0f); });

    energyAttachment = std::make_unique<ParameterAttachment> (param ("energyMode"), [this] (float v)
    {
        energyModeBtns[0].setToggleState (v < 0.5f, dontSendNotification);
        energyModeBtns[1].setToggleState (v >= 0.5f, dontSendNotification);
    });
    energyAttachment->sendInitialUpdate();

    // 01 Orbit & Swarm (symmetric 5 x 2) + 03 Acoustics & Env (symmetric 3 x 2)
    const char* ids[] {
        "azimuth", "orbitRate", "centerX", "centerY", "centerZ",
        "radius", "spread", "orbitSpread", "timeSpread", "levelSpread",
        "doppler", "distanceGain", "air", "energyThreshold", "energyAttack", "energyRelease"
    };
    const char* units[] {
        "\xc2\xb0", " Hz", " m", " m", " m",
        " m", " m", "%", " ms", " dB",
        "%", " dB", "%", " dB", " ms", " ms"
    };
    const int digits[] {
        1, 3, 2, 2, 2,
        2, 2, 0, 1, 1,
        0, 2, 0, 1, 1, 0
    };

    for (int i = 0; i < 16; ++i)
    {
        auto& e = knobs[size_t (i)];
        e.bind (param (ids[i]));
        knobParamIndices[size_t (i)] = audioProcessor.findParameterIndexById (ids[i]);
        e.onRightClick = [this, i] { showKnobMidiMenu (knobParamIndices[size_t (i)], knobs[size_t (i)]); };
        e.caption = e.getName().replace ("Energy ", "");
        if (i == kOrbitSpread)  e.caption = "Orbit Sprd";
        if (i == kTimeSpread)   e.caption = "Time Sprd";
        if (i == kLevelSpread)  e.caption = "Level Sprd";
        if (i == kDistanceGain) e.caption = "Dist Gain";
        e.unit = String::fromUTF8 (units[i]);
        e.decimals = digits[i];

        if (i < 10)
        {
            const int col = i % 5;
            const int row = i / 5;
            e.setBounds (16 + col * 84, 595 + row * 122, 82, 113);
        }
        else
        {
            const int idx = i - 10;
            const int col = idx % 3;
            const int row = idx / 3;
            e.setBounds (1012 + col * 112, 591 + row * 100, 106, 96);
        }
        addAndMakeVisible (e);
    }

    // 02 UFI Force Encoders (6 force params + ENV MIX + SLOT)
    for (int i = 0; i < 8; ++i)
    {
        auto& e = force[size_t (i)];
        addChildComponent (e);
        if (i < 7)
        {
            e.onDragStart = [this, i]
            {
                if (selectedModifierIndex < 0 || selectedModifierIndex >= workingStack.count || i >= 6)
                    return;
                const int axis = forceFieldToAxis (workingStack.modifiers[size_t (selectedModifierIndex)].type, i);
                if (axis >= 0)
                    beginForceAxisGesture (selectedModifierIndex, axis);
            };
            e.onValueChange = [this, i]
            {
                if (updatingModifierControls || selectedModifierIndex < 0)
                    return;
                const float v = float (force[size_t (i)].getValue());
                if (i == 6)
                    workingStack.modifiers[size_t (selectedModifierIndex)].energyAmount = v * 0.01f;
                else if (! setModifierFieldValue (i, v))
                    return;
                else
                {
                    const int axis = forceFieldToAxis (workingStack.modifiers[size_t (selectedModifierIndex)].type, i);
                    if (axis >= 0)
                        setForceAxisValue (selectedModifierIndex, axis, v);
                }
                commitStack();
            };
            e.onDragEnd = [this, i]
            {
                if (selectedModifierIndex < 0 || selectedModifierIndex >= workingStack.count || i >= 6)
                    return;
                const int axis = forceFieldToAxis (workingStack.modifiers[size_t (selectedModifierIndex)].type, i);
                if (axis >= 0)
                    endForceAxisGesture (selectedModifierIndex, axis);
            };
        }
        e.onRightClick = [this, i]
        {
            if (selectedModifierIndex < 0 || selectedModifierIndex >= workingStack.count)
                return;
            int pIdx = -1;
            if (i == 7)
            {
                pIdx = audioProcessor.findParameterIndexById (audioProcessor.fieldParameter (5 + selectedModifierIndex).paramID);
            }
            else if (i < 6)
            {
                const int axis = forceFieldToAxis (workingStack.modifiers[size_t (selectedModifierIndex)].type, i);
                if (axis >= 0)
                    if (auto* fp = audioProcessor.forceAxisParameter (selectedModifierIndex, axis))
                        pIdx = audioProcessor.findParameterIndexById (fp->paramID);
            }
            if (pIdx >= 0)
                showKnobMidiMenu (pIdx, force[size_t (i)]);
            else
                force[size_t (i)].openInlineNumericEditor();
        };
    }
    force[6].setRange (0.0, 100.0, 0.1);
    force[6].setDoubleClickReturnValue (true, 0.0);
    force[6].caption = "ENV MIX";
    force[7].caption = "SLOT";
    for (int i : { 6, 7 })
    {
        force[size_t (i)].unit = "%";
        force[size_t (i)].decimals = 1;
    }

    // Opaque Env Scope in 03
    addAndMakeVisible (envScopeView);
    envScopeView.setBounds (1014, 795, 326, 34);

    // Apply persisted settings & start 30 Hz UI update
    applySettings (UserSettings::load(), false);
    setSize (1360, 840);
    loadStackFromProcessor();
    timerCallback();
    startTimerHz (30);
}

Observatory::~Observatory()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

int Observatory::findModifierIndexById (int id) const
{
    for (int i = 0; i < workingStack.count; ++i)
        if (workingStack.modifiers[size_t (i)].id == id)
            return i;
    return -1;
}

void Observatory::loadStackFromProcessor()
{
    int selectedId = -1;
    if (selectedModifierIndex >= 0 && selectedModifierIndex < workingStack.count)
        selectedId = workingStack.modifiers[size_t (selectedModifierIndex)].id;

    workingStack = audioProcessor.getModifierStack();
    lastSeenRevision = audioProcessor.getModifierStackRevision();
    selectedModifierIndex = selectedId > 0 ? findModifierIndexById (selectedId) : -1;

    if (selectedModifierIndex < 0 && workingStack.count > 0)
        selectedModifierIndex = 0;

    updateModifierList();
    updateModifierControls();
}

void Observatory::commitStack()
{
    audioProcessor.setModifierStack (workingStack);
    lastSeenRevision = audioProcessor.getModifierStackRevision();
}

void Observatory::addModifier (orbitalis::ModifierType type)
{
    const int index = workingStack.addModifier (type);
    if (index < 0)
        return;

    selectedModifierIndex = index;
    commitStack();
    updateModifierList();
    updateModifierControls();
}

void Observatory::removeModifier (int index)
{
    if (index < 0 || index >= workingStack.count)
        return;

    workingStack.removeModifier (index);

    if (selectedModifierIndex >= workingStack.count || selectedModifierIndex > index)
        selectedModifierIndex = jmax (-1, selectedModifierIndex - 1);

    if (selectedModifierIndex < 0 && workingStack.count > 0)
        selectedModifierIndex = 0;

    commitStack();
    updateModifierList();
    updateModifierControls();
}

float Observatory::getModifierFieldValue (int fieldIndex, bool defaults) const
{
    if (selectedModifierIndex < 0 || selectedModifierIndex >= workingStack.count)
        return 0.0f;

    auto m = workingStack.modifiers[size_t (selectedModifierIndex)];
    if (defaults)
        m.resetParameters();

    switch (m.type)
    {
        case orbitalis::ModifierType::wind:
        {
            const float values[] { m.velocityX, m.velocityY, m.velocityZ, m.accelerationX, m.accelerationY, m.accelerationZ };
            return isPositiveAndBelow (fieldIndex, 6) ? values[fieldIndex] : 0.0f;
        }
        case orbitalis::ModifierType::vortex:
        {
            const float values[] { m.vortexCenterX, m.vortexCenterZ, m.vortexRadius, m.vortexSpin, m.vortexGrip, m.vortexPull };
            return isPositiveAndBelow (fieldIndex, 6) ? values[fieldIndex] : 0.0f;
        }
        case orbitalis::ModifierType::tether:
        {
            const float values[] { m.tetherAnchorX, m.tetherAnchorY, m.tetherAnchorZ, m.tetherStiffness, m.tetherDamping };
            return isPositiveAndBelow (fieldIndex, 5) ? values[fieldIndex] : 0.0f;
        }
        case orbitalis::ModifierType::turbulence:
            return fieldIndex == 0 ? m.turbulenceAmount : (fieldIndex == 1 ? m.turbulenceRate : 0.0f);
        case orbitalis::ModifierType::random:
            return fieldIndex == 0 ? m.randomAmount : (fieldIndex == 1 ? m.randomRate : 0.0f);
    }
    return 0.0f;
}

bool Observatory::setModifierFieldValue (int fieldIndex, float value)
{
    if (selectedModifierIndex < 0 || selectedModifierIndex >= workingStack.count)
        return false;

    auto& m = workingStack.modifiers[size_t (selectedModifierIndex)];
    float* target = nullptr;

    switch (m.type)
    {
        case orbitalis::ModifierType::wind:
        {
            float* fields[] { &m.velocityX, &m.velocityY, &m.velocityZ, &m.accelerationX, &m.accelerationY, &m.accelerationZ };
            target = isPositiveAndBelow (fieldIndex, 6) ? fields[fieldIndex] : nullptr;
            break;
        }
        case orbitalis::ModifierType::vortex:
        {
            float* fields[] { &m.vortexCenterX, &m.vortexCenterZ, &m.vortexRadius, &m.vortexSpin, &m.vortexGrip, &m.vortexPull };
            target = isPositiveAndBelow (fieldIndex, 6) ? fields[fieldIndex] : nullptr;
            break;
        }
        case orbitalis::ModifierType::tether:
        {
            float* fields[] { &m.tetherAnchorX, &m.tetherAnchorY, &m.tetherAnchorZ, &m.tetherStiffness, &m.tetherDamping };
            target = isPositiveAndBelow (fieldIndex, 5) ? fields[fieldIndex] : nullptr;
            break;
        }
        case orbitalis::ModifierType::turbulence:
            target = fieldIndex == 0 ? &m.turbulenceAmount : (fieldIndex == 1 ? &m.turbulenceRate : nullptr);
            break;
        case orbitalis::ModifierType::random:
            target = fieldIndex == 0 ? &m.randomAmount : (fieldIndex == 1 ? &m.randomRate : nullptr);
            break;
    }

    if (target == nullptr)
        return false;

    *target = value;
    return true;
}

void Observatory::applyModifierAction (int id, int action)
{
    if (audioProcessor.getModifierStackRevision() != lastSeenRevision)
        loadStackFromProcessor();
    const int index = findModifierIndexById (id);
    if (index < 0)
        return;

    auto& modifier = workingStack.modifiers[size_t (index)];
    int selection = index;
    switch (action)
    {
        case toggleEffect:    modifier.enabled = ! modifier.enabled; break;
        case duplicateEffect:
            selection = workingStack.duplicateModifier (index);
            if (selection < 0) return;
            break;
        case restoreDefaults: modifier.resetParameters(); break;
        case resetFields:     audioProcessor.requestResetFieldState(); return;
        default: return;
    }
    selectedModifierIndex = selection;
    commitStack();
    updateModifierList();
    updateModifierControls();
}

void Observatory::showChoices (TextButton& button, const StringArray& items, std::function<void (int)> callback)
{
    PopupMenu menu;
    menu.setLookAndFeel (&skin);
    for (int i = 0; i < items.size(); ++i)
        menu.addItem (i + 1, items[i]);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&button),
        [safe = Component::SafePointer<Observatory> (this), callback] (int result)
        {
            if (safe && result > 0)
                callback (result - 1);
        });
}

void Observatory::updateModifierList()
{
    firstSlot = jlimit (0, jmax (0, workingStack.count - 4),
                        jlimit (selectedModifierIndex - 3, selectedModifierIndex, firstSlot));
    for (auto& b : addBtns)
        b.setEnabled (workingStack.canAdd());
    appendBtn.setEnabled (true);
    invalidateFaceplate();
}

void Observatory::updateModifierControls()
{
    const ScopedValueSetter<bool> guard (updatingModifierControls, true);
    force[7].binding.reset();
    for (auto& e : force)
        e.setVisible (false);

    if (! isPositiveAndBelow (selectedModifierIndex, workingStack.count))
    {
        invalidateFaceplate();
        return;
    }

    const auto& m = workingStack.modifiers[size_t (selectedModifierIndex)];
    const auto& spec = modifierTypeSpec (m.type);
    const int n = spec.parameterCount;

    for (int i = 0; i < n; ++i)
    {
        auto& e = force[size_t (i)];
        const auto& s = spec.parameters[i];
        auto label = String::fromUTF8 (s.label);
        e.caption = label.upToFirstOccurrenceOf (" (", false, false);
        e.unit = " " + label.fromFirstOccurrenceOf ("(", false, false).dropLastCharacters (1);
        e.setName (label);
        e.setRange (s.minimum, s.maximum, s.interval);
        e.setDoubleClickReturnValue (true, getModifierFieldValue (i, true));
        e.setValue (getModifierFieldValue (i), dontSendNotification);

        if (n <= 2)
        {
            e.setBounds (522 + i * 144, 706, 126, 98);
        }
        else
        {
            const int col = i % 3;
            const int row = i / 3;
            e.setBounds (464 + col * 127, 675 + row * 79, 122, 76);
        }
        e.setVisible (true);
    }

    force[6].setValue (m.energyAmount * 100.0, dontSendNotification);
    force[7].bind (audioProcessor.fieldParameter (5 + selectedModifierIndex));
    force[6].setBounds (862, 675, 122, 76);
    force[7].setBounds (862, 754, 122, 76);
    force[6].setVisible (true);
    force[7].setVisible (true);

    refreshKnobMidiBadges();
    invalidateFaceplate();
}

//==============================================================================
// 30 Hz Timer — Isolated Opaque Sub-Views + Zero Idle Full-Window Dirty Unions
//==============================================================================
void Observatory::timerCallback()
{
    audioProcessor.flushMidiCcToHost();

    if (lastSeenRevision != audioProcessor.getModifierStackRevision())
    {
        if (drag >= 0)
            drag = -1;
        loadStackFromProcessor();
    }

    syncAutomatedForceAxesFromProcessor();

    if (lastMidiMapRevision != audioProcessor.getMidiMapRevision()
        || lastMidiLearnParam != audioProcessor.getMidiLearnParamIndex())
    {
        refreshKnobMidiBadges();
    }

    const int previousFormat = visual.outputFormat;
    visual = audioProcessor.getVisualState();
    if (visual.outputFormat != previousFormat)
    {
        invalidateFaceplate();
        invalidateStageBg();
    }

    // Equal compact directional trails for ALL active particles (12 frames)
    for (int i = 0; i < orbitalis::maxParticles; ++i)
    {
        auto& tr = particleTrails[size_t (i)];
        if (i < visual.particleCount)
        {
            tr.push_back (visual.particlePositions[size_t (i)]);
            while (tr.size() > maxParticleTrail)
                tr.pop_front();
        }
        else if (! tr.empty())
        {
            tr.clear();
        }
    }

    // Continuous smooth meters with ballistic decay + peak hold + clip indicator
    for (size_t i = 0; i < 16; ++i)
    {
        const float linear = visual.speakerLevels[i];
        const float v = norm (db (linear));
        if (v >= smoothLevels[i])
            smoothLevels[i] = v;
        else
            smoothLevels[i] = jmax (0.0f, smoothLevels[i] * 0.84f + v * 0.16f);

        if (v >= peaks[i])
        {
            peaks[i] = v;
            hold[i] = 28;
        }
        else if (hold[i] > 0)
        {
            --hold[i];
        }
        else
        {
            peaks[i] = jmax (0.0f, peaks[i] - 0.014f);
        }

        if (linear >= 0.944f)
            clipHold[i] = 45;
        else if (clipHold[i] > 0)
            --clipHold[i];
    }

    const float inNorm = norm (visual.inputLevelDb);
    std::rotate (samples.begin(), samples.begin() + 1, samples.end());
    std::rotate (envelopes.begin(), envelopes.begin() + 1, envelopes.end());
    samples.back() = inNorm;
    envelopes.back() = visual.energyEnvelope;

    if (inNorm > 0.004f || visual.energyEnvelope > 0.004f)
        envActiveHold = 320;
    else if (envActiveHold > 0)
        --envActiveHold;

    if (isPositiveAndBelow (selectedModifierIndex, workingStack.count))
    {
        const bool active = workingStack.modifiers[size_t (selectedModifierIndex)].enabled;
        const float modAmt = active ? visual.energyEnvelope * float (force[6].getValue() * 0.01) : 0.0f;
        for (auto& e : force)
            if (e.isVisible())
                e.setModulation (modAmt);
    }
    knobs[kEnergyThreshold].setModulation (visual.energyEnvelope);

    if (envActiveHold > 0 && (++envScopeTick & 1) == 0)
        envScopeView.repaint();

    stageView.repaint();
}

//==============================================================================
// Cached Static Faceplate — Single 0.1 ms Blit (Zero Flicker!)
//==============================================================================
void Observatory::paint (Graphics& g)
{
    if (faceplateDirty || faceplateCache.isNull())
    {
        if (faceplateCache.isNull() || faceplateCache.getWidth() != 1360 || faceplateCache.getHeight() != 840)
            faceplateCache = Image (Image::RGB, 1360, 840, false);
        Graphics cg (faceplateCache);
        paintFaceplateContent (cg);
        faceplateDirty = false;
    }
    g.drawImageAt (faceplateCache, 0, 0);
}

void Observatory::paintFaceplateContent (Graphics& g)
{
    auto& t = skin.t;

    // Top bar metal
    metal (g, { 0, 0, 1360, 44 }, t);

    // Subtle hardware hex screws
    for (int x : { 14, 1344 })
    {
        g.setColour (t.edge);
        g.fillEllipse (float (x - 8), 15.0f, 16.0f, 16.0f);
        g.setColour (t.base);
        g.fillEllipse (float (x - 8), 14.0f, 16.0f, 16.0f);
        g.setColour (t.cap.brighter (0.3f));
        g.fillEllipse (float (x - 6), 16.0f, 12.0f, 12.0f);
        Path hex;
        hex.addPolygon ({ float (x), 22.0f }, 6, 3.5f);
        g.setColour (rgb (0x090b0d));
        g.fillPath (hex);
    }

    // Top bar section dividers (clean pure-FX spacing)
    for (int x : { 158, 304, 688, 814, 1020, 1246 })
    {
        g.setColour (t.base);
        g.drawVerticalLine (x, 10, 34);
        g.setColour (t.edge);
        g.drawVerticalLine (x + 1, 10, 34);
    }

    // ORBITALIS wordmark (G14 Sound Studio logo resides cleanly in Settings)
    text (g, "ORBITALIS", 28, 2, 124, 40, t.ink, 21.5f, false, Justification::centredLeft);

    // Output layout readout
    well (g, { 168, 12, 68, 20 }, t);
    text (g, orbitalis::getOutputFormatInfo (visual.outputFormat).name, 169, 12, 66, 20, t.mod, 11.5f, true);

    // Middle bezel surrounding opaque stageView
    metal (g, { 0, 44, 1360, 512 }, t);
    g.setColour (t.base);
    g.drawRect (4, 48, 1352, 504, 2);

    // Bottom console
    drawConsole (g);
}

void Observatory::drawConsole (Graphics& g)
{
    auto& t = skin.t;
    metal (g, { 0, 556, 1360, 284 }, t);

    const Rectangle<int> box01 (6,    558, 440, 278);
    const Rectangle<int> box02 (452,  558, 542, 278);
    const Rectangle<int> box03 (1000, 558, 354, 278);

    for (auto box : { box01, box02, box03 })
    {
        metal (g, box, t);
        g.setColour (t.base.withAlpha (0.7f));
        g.drawHorizontalLine (587, float (box.getX()), float (box.getRight()));
        g.setColour (t.edge);
        g.drawHorizontalLine (588, float (box.getX()), float (box.getRight()));
    }
    g.setColour (t.accent);
    g.drawRect (box02, 2);

    // 01 Header & internal symmetric grouping dividers
    text (g, String::fromUTF8 ("01   \xc2\xb7   ORBIT & SWARM"), 18, 558, 220, 29, t.ink, 13.5f, false, Justification::centredLeft);
    text (g, "ORBIT  |  CENTER XYZ", 252, 558, 182, 29, t.ink.withAlpha (0.62f), 10.2f, true, Justification::centredRight);

    g.setColour (t.base.withAlpha (0.55f));
    g.drawHorizontalLine (712, 16.0f, 436.0f);
    g.setColour (t.edge.withAlpha (0.45f));
    g.drawHorizontalLine (713, 16.0f, 436.0f);

    g.setColour (t.base.withAlpha (0.45f));
    g.drawVerticalLine (183, 602, 704);
    g.drawVerticalLine (99,  722, 826);
    g.setColour (t.edge.withAlpha (0.35f));
    g.drawVerticalLine (184, 602, 704);
    g.drawVerticalLine (100, 722, 826);

    // 02 UFI Header & Slot Strip
    text (g, String::fromUTF8 ("02   \xc2\xb7   UNIFIED FORCE INSPECTOR"), 464, 558, 300, 29, t.ink, 13.5f, false, Justification::centredLeft);
    text (g, String (workingStack.count).paddedLeft ('0', 2) + " / 16", 900, 558, 84, 29, t.ink, 11.8f, true, Justification::centredRight);

    well (g, { 485, 620, 476, 34 }, t);
    for (int i = 0; i < 4; ++i)
    {
        const int x = 485 + i * 119;
        const int index = firstSlot + i;
        if (index >= workingStack.count)
        {
            text (g, "--", x, 621, 119, 32, t.digits.withAlpha (0.22f), 12.0f, true);
            continue;
        }
        const auto& m = workingStack.modifiers[size_t (index)];
        const auto colour = m.enabled ? tone (m.type) : rgb (0x737981);
        if (index == selectedModifierIndex)
        {
            g.setColour (colour.withAlpha (0.14f));
            g.fillRect (x, 621, 118, 32);
            g.setColour (colour);
            g.drawRect (x, 621, 118, 32);
        }
        g.setColour (colour);
        g.fillEllipse (float (x + 6), 633.0f, 8.0f, 8.0f);
        const auto strength = audioProcessor.fieldParameter (index + 5).get();
        auto label = String (index + 1) + "." + String (modifierTypeSpec (m.type).shortName).toUpperCase();
        if (std::abs (strength - 100.0f) > 0.004f)
            label += String::fromUTF8 (" \xc3\x97") + String (strength * 0.01f, 2);
        text (g, label, x + 17, 621, 82, 32, colour, 11.2f);
        text (g, String::fromUTF8 ("\xc3\x97"), x + 99, 621, 19, 32, t.digits, 15.0f);
    }

    if (isPositiveAndBelow (selectedModifierIndex, workingStack.count))
    {
        const auto& m = workingStack.modifiers[size_t (selectedModifierIndex)];
        text (g, "SLOT " + String (selectedModifierIndex + 1) + "  /  "
                     + String (modifierTypeSpec (m.type).name).toUpperCase()
                     + (m.enabled ? "   ON" : "   BYPASS"),
              464, 656, 360, 17, t.ink, 11.0f, true, Justification::centredLeft);
        text (g, "MODULATION", 862, 656, 122, 17, t.ink.withAlpha (0.78f), 10.5f, true, Justification::centred);

        g.setColour (t.base.withAlpha (0.65f));
        g.drawVerticalLine (854, 676, 828);
        g.setColour (t.edge.withAlpha (0.5f));
        g.drawVerticalLine (855, 676, 828);
    }
    else
    {
        text (g, "NO ACTIVE FORCE SLOTS", 464, 718, 518, 24, t.ink, 14.5f, true);
        text (g, "Click a force button above or choose a modifier preset",
              464, 744, 518, 22, t.ink.withAlpha (0.68f), 12.5f);
    }

    // 03 Acoustics Header (ample room for FREE/LEVEL + TRIG + full FOLLOW)
    text (g, String::fromUTF8 ("03 \xc2\xb7 ACOUSTICS"), 1008, 558, 114, 29, t.ink, 12.5f, false, Justification::centredLeft);
}

void Observatory::paintEnvScope (Graphics& g)
{
    auto& t = skin.t;
    const auto b = envScopeView.getLocalBounds();
    well (g, b, t);

    for (int j = 0; j < 2; ++j)
    {
        Path path;
        for (size_t i = 0; i < samples.size(); ++i)
        {
            const float v = j ? envelopes[i] : samples[i];
            const Point pt (5.0f + float (i), 31.0f - 28.0f * v);
            if (i == 0) path.startNewSubPath (pt);
            else        path.lineTo (pt);
        }
        g.setColour (j ? t.accent : t.mod);
        g.strokePath (path, PathStrokeType (1.35f));
    }

    const float y = 31.0f - 28.0f * norm (float (knobs[kEnergyThreshold].getValue()));
    g.setColour (t.digits.withAlpha (0.7f));
    const float dash[] { 3.0f, 4.0f };
    g.drawDashedLine ({ 5.0f, y, float (b.getWidth() - 5), y }, dash, 2);
}

//==============================================================================
// Stage + Right Meters (inside opaque StageViewport: 1348 x 500, cached bg)
//==============================================================================
void Observatory::rebuildStageBgCache()
{
    if (stageBgCache.isNull() || stageBgCache.getWidth() != 1348 || stageBgCache.getHeight() != stageH)
        stageBgCache = Image (Image::RGB, 1348, stageH, false);
    Graphics g (stageBgCache);
    g.fillAll (rgb (0x080a0e));
    g.setColour (rgb (0x2f3946));
    g.drawVerticalLine (stageW, 0, stageH);
    drawStageStaticBg (g);
    stageBgDirty = false;
}

void Observatory::paintStageAndMeters (Graphics& g)
{
    if (stageBgDirty || stageBgCache.isNull())
        rebuildStageBgCache();

    g.drawImageAt (stageBgCache, 0, 0);
    drawStage (g);
    drawMeters (g);
}

float Observatory::stageScale3D() const noexcept
{
    if (camMode == Camera3DMode::elevation)
        return 190.0f / range;
    if (camMode == Camera3DMode::plan)
        return stageRadiusPx / range;
    return jmin (252.0f, 220.0f / (1.415f * std::sin (pitch) + 0.375f * std::cos (pitch))) / range;
}

float Observatory::stageFloorOffset3D() const noexcept
{
    if (camMode == Camera3DMode::elevation)
        return 0.25f * range * stageScale3D();
    if (camMode == Camera3DMode::plan)
        return 0.0f;
    return 0.375f * range * stageScale3D() * std::cos (pitch);
}

Observatory::Point Observatory::project (float x, float z, float y) const
{
    if (! dome)
        return { stageCx + stageRadiusPx * x / range, stageCy - stageRadiusPx * z / range };

    const float s = std::sin (yaw);
    const float c = std::cos (yaw);
    const float u = stageScale3D();
    const float sinP = std::sin (pitch);
    const float cosP = std::cos (pitch);
    return {
        stageCx + u * (c * x - s * z),
        stageCy + stageFloorOffset3D() - u * ((s * x + c * z) * sinP + y * cosP)
    };
}

Observatory::Point Observatory::unprojectToPlaneY (Point screenPt, float planeY) const
{
    if (! dome)
    {
        const float x = (screenPt.x - stageCx) * (range / stageRadiusPx);
        const float z = -(screenPt.y - stageCy) * (range / stageRadiusPx);
        return { x, z };
    }

    const float s = std::sin (yaw);
    const float c = std::cos (yaw);
    const float sinP = jmax (0.08f, std::sin (pitch));
    const float cosP = std::cos (pitch);
    const float u = stageScale3D();

    const float dx = (screenPt.x - stageCx) / u;
    const float dy = (stageCy + stageFloorOffset3D() - screenPt.y - u * planeY * cosP) / (u * sinP);

    return { c * dx + s * dy, -s * dx + c * dy };
}

float Observatory::elevationPerPixel() const
{
    if (! dome)
        return range / stageRadiusPx;
    const float cosP = jmax (0.15f, std::cos (pitch));
    return 1.0f / (stageScale3D() * cosP);
}

float Observatory::depthFactor (float x, float y, float z) const
{
    if (dome)
    {
        const float viewZ = (std::sin (yaw) * x + std::cos (yaw) * z) * std::cos (pitch)
                            - y * std::sin (pitch);
        const float normDepth = jlimit (-1.0f, 1.0f, -viewZ / jmax (1.0f, range));
        return jlimit (0.70f, 1.34f, 1.0f + 0.32f * normDepth);
    }
    const float dist = std::hypot (x, z);
    const float nearBoost = 1.0f - 0.24f * jlimit (0.0f, 1.0f, dist / jmax (1.0f, range));
    const float elevBoost = 0.20f * jlimit (-1.0f, 1.0f, y / jmax (1.0f, range));
    return jlimit (0.74f, 1.34f, nearBoost + elevBoost);
}

Observatory::Point Observatory::handle (int i) const
{
    const auto& m = workingStack.modifiers[size_t (i)];
    switch (m.type)
    {
        case MT::wind:   return project (m.velocityX, m.velocityZ, m.velocityY);
        case MT::vortex: return project (m.vortexCenterX, m.vortexCenterZ, 0.0f);
        case MT::tether: return project (m.tetherAnchorX, m.tetherAnchorZ, m.tetherAnchorY);
        case MT::random:
        case MT::turbulence:
            break;
    }
    return { -100.0f, -100.0f };
}

Observatory::Point Observatory::radiusHandlePoint() const
{
    const float cx = float (knobs[kCenterX].getValue());
    const float cy = float (knobs[kCenterY].getValue());
    const float cz = float (knobs[kCenterZ].getValue());
    const float r  = float (knobs[kRadius].getValue());
    return project (cx + r, cz, cy);
}

void Observatory::drawStageStaticBg (Graphics& g)
{
    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (0, 0, stageW, stageH);

    auto circle = [&] (Point p, float r, Colour colour, float stroke = 0.0f)
    {
        g.setColour (colour);
        const auto box = Rectangle<float> (2.0f * r, 2.0f * r).withCentre (p);
        if (stroke > 0.0f) g.drawEllipse (box, stroke);
        else               g.fillEllipse (box);
    };
    auto line = [&] (Point p, Point q, Colour colour, float w = 1.0f)
    {
        g.setColour (colour);
        g.drawLine ({ p, q }, w);
    };
    auto polar = [] (float a, float r) { return Point (r * std::sin (a), r * std::cos (a)); };

    const auto minor = rgb (0x0f161f);
    const auto major = rgb (0x1a2634);
    const auto dim   = rgb (0x7f93a6);
    const Point origin = project (0.0f, 0.0f);

    if (! dome)
    {
        if (settings.gridDensity >= 1)
        {
            const int stepPx = settings.gridDensity == 2 ? 15 : 25;
            const int count = stageW / (2 * stepPx) + 1;
            for (int i = -count; i <= count; ++i)
            {
                const bool isMajor = (i % 4) == 0;
                g.setColour (isMajor ? major : minor);
                g.drawVerticalLine (roundToInt (stageCx) + i * stepPx, 0, stageH);
                g.drawHorizontalLine (roundToInt (stageCy) + i * stepPx, 0, stageW);
            }
        }
        else
        {
            line ({ 0.0f, stageCy }, { float (stageW), stageCy }, major, 1.0f);
            line ({ stageCx, 0.0f }, { stageCx, float (stageH) }, major, 1.0f);
        }

        const int rings = settings.gridDensity == 0 ? 2 : (settings.gridDensity == 2 ? 6 : 4);
        for (int i = 1; i <= rings; ++i)
        {
            const float rr = stageRadiusPx * float (i) / float (rings);
            circle (origin, rr, i == rings ? rgb (0x36485b) : major, 1.0f);
        }

        const int tickStep = settings.gridDensity == 0 ? 30 : 10;
        for (int i = 0; i < 360; i += tickStep)
        {
            auto v = polar (degreesToRadians (float (i)), 1.0f);
            v.y = -v.y;
            line (origin + v * stageRadiusPx, origin + v * (i % 30 ? stageRadiusPx + 4.0f : stageRadiusPx + 9.0f), dim.withAlpha (0.65f));
            if (i % 30 == 0)
            {
                const auto p = origin + v * (stageRadiusPx + 22.0f);
                text (g, String (i) + String::fromUTF8 ("\xc2\xb0"),
                      roundToInt (p.x) - 18, roundToInt (p.y) - 7, 36, 14, dim.withAlpha (0.72f), 10.5f, true);
            }
        }
    }
    else if (camMode == Camera3DMode::elevation)
    {
        // Clean orthographic side/elevation grid with explicit Y height lines!
        const float u = stageScale3D();
        const float floorY = stageCy + stageFloorOffset3D();
        const int stepCount = settings.gridDensity == 0 ? 2 : (settings.gridDensity == 2 ? 8 : 4);
        const float stepM = range / float (stepCount);

        for (int i = -stepCount * 2; i <= stepCount * 2; ++i)
        {
            const float m = float (i) * stepM;
            const float px = stageCx + m * u;
            const float py = floorY - m * u;
            const bool isZero = (i == 0);
            if (px >= 0.0f && px <= float (stageW))
                line ({ px, 0.0f }, { px, float (stageH) }, isZero ? rgb (0x354659) : rgb (0x16202b), isZero ? 1.2f : 1.0f);
            if (py >= 36.0f && py <= float (stageH - 30))
            {
                line ({ 0.0f, py }, { float (stageW), py }, isZero ? rgb (0x445a72) : rgb (0x16202b), isZero ? 1.5f : 1.0f);
                if (i % (settings.gridDensity == 2 ? 2 : 1) == 0)
                {
                    const String label = (m > 0.01f ? "+" : "") + String (m, stepM < 1.0f ? 1 : 0) + "m";
                    text (g, label, 12, roundToInt (py) - 7, 46, 14, isZero ? rgb (0x9bb3c9) : dim.withAlpha (0.68f), 9.8f, true, Justification::centredLeft);
                }
            }
        }
        text (g, "Y ELEVATION", 12, 48, 84, 14, dim.withAlpha (0.7f), 9.6f, true, Justification::centredLeft);
    }
    else
    {
        const int divs = settings.gridDensity == 0 ? 4 : (settings.gridDensity == 2 ? 16 : 10);
        for (int i = -divs; i <= divs; ++i)
        {
            const float v = range * float (i) / float (divs);
            const bool isMajor = (i == 0 || i == -divs || i == divs || (divs >= 10 && i % 5 == 0));
            const auto col = isMajor ? rgb (0x2d3d4f) : rgb (0x16202b);
            line (project (v, -range), project (v, range), col);
            line (project (-range, v), project (range, v), col);
        }
        if (camMode == Camera3DMode::free)
        {
            for (float v : { -range, range })
            {
                const float h = range * 0.75f;
                line (project (v, -range, h), project (v, range, h), rgb (0x364759));
                line (project (-range, v, h), project (range, v, h), rgb (0x364759));
                for (float z : { -range, range })
                    line (project (v, z), project (v, z, h), rgb (0x2a3644));
            }
        }
    }

    // Subtle physical listening-room ring at 5m cached in static bg
    const auto neutralBed = settings.bedSpeakerColour (rgb (0x64788c));
    constexpr float speakerBedRadiusM = 5.0f;
    if (! dome)
    {
        const float roomPx = speakerBedRadiusM * stageRadiusPx / range;
        if (roomPx >= 6.0f && roomPx <= stageW * 1.2f)
        {
            Path roomCircle, dashedRoom;
            roomCircle.addEllipse (origin.x - roomPx, origin.y - roomPx, 2.0f * roomPx, 2.0f * roomPx);
            const float dashPat[] { 3.0f, 5.0f };
            PathStrokeType (1.0f).createDashedStroke (dashedRoom, roomCircle, dashPat, 2);
            g.setColour (neutralBed.withAlpha (0.28f));
            g.fillPath (dashedRoom);
        }
    }
    else if (camMode != Camera3DMode::elevation)
    {
        Path roomRing;
        constexpr int segs = 40;
        for (int k = 0; k <= segs; ++k)
        {
            const float a = float (k) * MathConstants<float>::twoPi / float (segs);
            const auto pt = project (speakerBedRadiusM * std::sin (a), speakerBedRadiusM * std::cos (a), 0.0f);
            if (k == 0) roomRing.startNewSubPath (pt);
            else        roomRing.lineTo (pt);
        }
        g.setColour (neutralBed.withAlpha (0.22f));
        g.strokePath (roomRing, PathStrokeType (1.0f));
    }

    // Footer hints cached in static bg
    String hint;
    if (! dome)
        hint = "2D VIEW (XZ)   /   DRAG HANDLES (SHIFT = Y)   /   WHEEL TO ZOOM";
    else if (camMode == Camera3DMode::elevation)
        hint = "3D ELEVATION   /   DRAG HANDLES DIRECTLY FOR Y HEIGHT   /   DRAG SPACE TO TURN   /   WHEEL TO ZOOM";
    else if (camMode == Camera3DMode::plan)
        hint = "3D PLAN (XZ)   /   DRAG HANDLES ON HORIZONTAL PLANE   /   WHEEL TO ZOOM";
    else
        hint = "3D FREE   /   DRAG HANDLES (SHIFT = Y)   /   DRAG SPACE TO ORBIT   /   WHEEL TO ZOOM";

    text (g, hint, 18, stageH - 28, 700, 20, dim.withAlpha (0.75f), 10.2f, true, Justification::centredLeft);
    text (g, "DBL-CLICK VALUE TO TYPE", stageW - 186, stageH - 28, 172, 20,
          dim.withAlpha (0.62f), 10.0f, true, Justification::centredRight);
}

void Observatory::drawStage (Graphics& g)
{
    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (0, 0, stageW, stageH);

    const auto& t = skin.t;
    auto circle = [&] (Point p, float r, Colour colour, float stroke = 0.0f)
    {
        g.setColour (colour);
        const auto box = Rectangle<float> (2.0f * r, 2.0f * r).withCentre (p);
        if (stroke > 0.0f) g.drawEllipse (box, stroke);
        else               g.fillEllipse (box);
    };
    auto line = [&] (Point p, Point q, Colour colour, float w = 1.0f)
    {
        g.setColour (colour);
        g.drawLine ({ p, q }, w);
    };
    auto polar = [] (float a, float r) { return Point (r * std::sin (a), r * std::cos (a)); };

    const auto dim = rgb (0x7f93a6);
    const Point origin = project (0.0f, 0.0f);

    // 1. Unified 2D & 3D Interactive Orbit Ring, Emitter Anchor (X/Y/Z), & Force Handles
    {
        const float cx = float (knobs[kCenterX].getValue());
        const float cy = float (knobs[kCenterY].getValue());
        const float cz = float (knobs[kCenterZ].getValue());
        const float rad = float (knobs[kRadius].getValue());
        const auto centre = project (cx, cz, cy);
        const auto rHandle = radiusHandlePoint();

        if (! dome)
        {
            circle (centre, rad * stageRadiusPx / range, t.accent.withAlpha (0.48f), 1.25f);
        }
        else
        {
            Path ring3d, shadow3d;
            constexpr int segs = 48;
            for (int k = 0; k <= segs; ++k)
            {
                const float a = float (k) * MathConstants<float>::twoPi / float (segs);
                const float rx = cx + rad * std::cos (a);
                const float rz = cz + rad * std::sin (a);
                const auto pt = project (rx, rz, cy);
                const auto sh = project (rx, rz, 0.0f);
                if (k == 0) { ring3d.startNewSubPath (pt); shadow3d.startNewSubPath (sh); }
                else        { ring3d.lineTo (pt);          shadow3d.lineTo (sh); }
            }
            if (std::abs (cy) > 0.05f && camMode != Camera3DMode::plan)
            {
                g.setColour (t.accent.withAlpha (0.16f));
                g.strokePath (shadow3d, PathStrokeType (1.0f));
                const auto floorCentre = project (cx, cz, 0.0f);
                line (centre, floorCentre, t.accent.withAlpha (0.55f), 1.2f);
                circle (floorCentre, 3.0f, t.accent.withAlpha (0.45f));
            }
            g.setColour (t.accent.withAlpha (0.55f));
            g.strokePath (ring3d, PathStrokeType (1.35f));
        }

        const bool centerHot = (hoveredHandle == -2 || drag == -2);
        if (centerHot)
            circle (centre, 15.0f, t.accent.withAlpha (0.20f));
        line (centre.translated (-10.0f, 0.0f), centre.translated (10.0f, 0.0f),
              centerHot ? Colours::white : t.accent.withAlpha (0.9f), centerHot ? 2.1f : 1.6f);
        line (centre.translated (0.0f, -10.0f), centre.translated (0.0f, 10.0f),
              centerHot ? Colours::white : t.accent.withAlpha (0.9f), centerHot ? 2.1f : 1.6f);
        if ((drag == -2 && (draggingElevation || (dome && camMode == Camera3DMode::elevation)))
            || (dome && std::abs (cy) > 0.05f))
        {
            text (g, "Y " + String (cy, 2) + "m", roundToInt (centre.x) + 12, roundToInt (centre.y) - 18,
                  66, 14, Colours::white.withAlpha (0.9f), 10.2f, true, Justification::centredLeft);
        }

        const bool radiusHot = (hoveredHandle == -3 || drag == -3);
        if (radiusHot)
            circle (rHandle, 12.0f, t.accent.withAlpha (0.22f));
        g.setColour (radiusHot ? Colours::white : t.accent.withAlpha (0.9f));
        g.drawRect (rHandle.x - 4.5f, rHandle.y - 4.5f, 9.0f, 9.0f, radiusHot ? 2.0f : 1.6f);

        for (int i = 0; i < workingStack.count; ++i)
        {
            const auto& m = workingStack.modifiers[size_t (i)];
            if (! m.enabled)
                continue;
            const auto p = handle (i);
            const auto colour = tone (m.type);
            const bool isHot = (hoveredHandle == i || drag == i);
            const bool isSel = (i == selectedModifierIndex);

            if (isHot)
                circle (p, 15.0f, colour.withAlpha (0.22f));

            g.setColour (colour);
            if (m.type == MT::vortex)
            {
                Path contour, dashed;
                if (! dome)
                {
                    const float radiusPx = m.vortexRadius * stageRadiusPx / range;
                    contour.addEllipse (p.x - radiusPx, p.y - radiusPx, 2.0f * radiusPx, 2.0f * radiusPx);
                }
                else
                {
                    constexpr int segs = 36;
                    for (int k = 0; k <= segs; ++k)
                    {
                        const float a = float (k) * MathConstants<float>::twoPi / float (segs);
                        const auto pt = project (m.vortexCenterX + m.vortexRadius * std::cos (a),
                                                 m.vortexCenterZ + m.vortexRadius * std::sin (a), 0.0f);
                        if (k == 0) contour.startNewSubPath (pt);
                        else        contour.lineTo (pt);
                    }
                }
                const float pattern[] { 5.0f, 5.0f };
                PathStrokeType (1.0f).createDashedStroke (dashed, contour, pattern, 2);
                g.setColour (colour.withAlpha (isSel ? 0.65f : 0.42f));
                g.fillPath (dashed);
                circle (p, 7.5f, isHot ? Colours::white : colour, isHot ? 2.2f : 1.8f);
            }
            else if (m.type == MT::wind)
            {
                if (dome && camMode != Camera3DMode::plan && std::abs (m.velocityY) > 0.05f)
                    line (p, project (m.velocityX, m.velocityZ, 0.0f), colour.withAlpha (0.4f), 1.0f);
                if (p != origin)
                    g.drawArrow ({ origin, p }, isHot ? 2.2f : 1.6f, 9.0f, 12.0f);
                circle (p, isHot ? 5.2f : 4.2f, isHot ? Colours::white : colour);
                if (drag == i && (draggingElevation || (dome && camMode == Camera3DMode::elevation)))
                    text (g, "VY " + String (m.velocityY, 1), roundToInt (p.x) + 12, roundToInt (p.y) + 4,
                          58, 14, Colours::white, 10.0f, true, Justification::centredLeft);
            }
            else if (m.type == MT::tether)
            {
                if (dome && camMode != Camera3DMode::plan && std::abs (m.tetherAnchorY) > 0.05f)
                    line (p, project (m.tetherAnchorX, m.tetherAnchorZ, 0.0f), colour.withAlpha (0.45f), 1.0f);
                g.setColour (isHot ? Colours::white : colour);
                g.drawRect (p.x - 11.0f, p.y - 11.0f, 22.0f, 22.0f, isHot ? 2.1f : 1.5f);
                if (drag == i && (draggingElevation || (dome && camMode == Camera3DMode::elevation)))
                    text (g, "Y " + String (m.tetherAnchorY, 2) + "m", roundToInt (p.x) + 14, roundToInt (p.y) + 4,
                          62, 14, Colours::white, 10.0f, true, Justification::centredLeft);
            }
            else
            {
                continue;
            }
            text (g, String (i + 1), roundToInt (p.x) + 10, roundToInt (p.y) - 20, 16, 15, colour, 10.8f, true);
        }
    }

    // 2. Speaker Base Map — Fixed Physical Listening Room Radius (scales naturally with zoom!)
    const auto& fmt = orbitalis::getOutputFormatInfo (visual.outputFormat);
    const auto neutralBed = settings.bedSpeakerColour (rgb (0x64788c));
    const auto neutralHeight = settings.heightSpeakerColour (rgb (0x5d7a94));
    constexpr float speakerBedRadiusM    = 5.0f;
    constexpr float speakerHeightRadiusM = 3.6f;
    constexpr float speakerHeightYM      = 3.4f;

    for (int i = 0; i < fmt.speakerCount; ++i)
    {
        const auto& sp = fmt.speakers[size_t (i)];
        if (sp.isLfe)
            continue;
        const float spRadiusM = sp.isHeight ? speakerHeightRadiusM : speakerBedRadiusM;
        const float spYM      = sp.isHeight ? speakerHeightYM : 0.0f;
        const auto v = polar (degreesToRadians (sp.azimuthDegrees), spRadiusM);
        const auto p = project (v.x, v.y, spYM);
        const auto baseColour = sp.isHeight ? neutralHeight : neutralBed;

        if (dome && sp.isHeight && camMode != Camera3DMode::plan)
            line (project (v.x, v.y, 0.0f), p, neutralHeight.withAlpha (0.22f), 0.9f);

        const float a = smoothLevels[size_t (sp.channel)];
        const float spScale = jlimit (0.55f, 1.25f, 10.0f / range);
        if (a > 0.02f)
        {
            const float glowR = (7.0f + a * 11.0f) * spScale;
            circle (p, glowR, baseColour.brighter (0.35f).withAlpha (0.18f * a));
        }

        const float ringR = 4.0f * spScale;
        circle (p, ringR, baseColour.withAlpha (0.45f + 0.45f * a), 1.15f);
        if (a > 0.03f)
            circle (p, ringR * 0.58f, baseColour.brighter (0.45f).withAlpha (0.85f * a));

        if (range <= 45.0f)
        {
            text (g, sp.label, roundToInt (p.x) - 16, roundToInt (p.y + ringR) + 2, 32, 12,
                  baseColour.withAlpha (0.56f + 0.34f * a), jlimit (8.2f, 10.0f, 9.6f * spScale), true);
        }
    }

    // 3. Equal Peer SpinTracer-Style Pure Solid Blue Particles + Equal Short Trails
    const auto particleCol = settings.primaryParticleColour();

    for (int pIdx = 0; pIdx < visual.particleCount; ++pIdx)
    {
        const auto& tr = particleTrails[size_t (pIdx)];
        if (tr.size() < 2)
            continue;
        Point prev = project (tr[0][0], tr[0][2], tr[0][1]);
        for (size_t k = 1; k < tr.size(); ++k)
        {
            const Point cur = project (tr[k][0], tr[k][2], tr[k][1]);
            const float frac = float (k) / float (tr.size());
            line (prev, cur, particleCol.withAlpha (0.46f * frac * frac), 0.8f + 1.4f * frac);
            prev = cur;
        }
    }

    std::array<int, orbitalis::maxParticles> order {};
    std::iota (order.begin(), order.begin() + visual.particleCount, 0);
    std::sort (order.begin(), order.begin() + visual.particleCount, [this] (int a, int b)
    {
        const auto& pa = visual.particlePositions[size_t (a)];
        const auto& pb = visual.particlePositions[size_t (b)];
        return depthFactor (pa[0], pa[1], pa[2]) < depthFactor (pb[0], pb[1], pb[2]);
    });

    for (int idx = 0; idx < visual.particleCount; ++idx)
    {
        const int i = order[size_t (idx)];
        const auto v = visual.particlePositions[size_t (i)];
        const auto p = project (v[0], v[2], v[1]);
        const float df = depthFactor (v[0], v[1], v[2]);

        if (dome && camMode != Camera3DMode::plan)
        {
            const auto floorPt = project (v[0], v[2], 0.0f);
            line (p, floorPt, particleCol.withAlpha (0.30f), 0.9f);
            g.setColour (particleCol.withAlpha (0.18f));
            const float sr = 4.4f * df;
            g.fillEllipse (floorPt.x - sr, floorPt.y - sr * 0.48f, sr * 2.0f, sr * 0.96f);
        }

        const float coreR = 5.2f * df;
        const float glowR = coreR * 2.1f;

        circle (p, glowR, particleCol.withAlpha (0.14f));
        circle (p, coreR, particleCol);

        if (settings.showParticleLabels)
        {
            text (g, "P" + String (i + 1), roundToInt (p.x + coreR) + 3, roundToInt (p.y - coreR) - 10,
                  24, 13, particleCol.brighter (0.55f), 10.2f, true, Justification::centredLeft);
        }
    }

    // 4. Top-left Telemetry HUD
    const auto v = visual.position;
    auto fmtNum = [] (float n) { return String (n, 2); };
    String lines[] {
        "POS  X " + fmtNum (v[0]) + "  Y " + fmtNum (v[1]) + "  Z " + fmtNum (v[2])
            + " m   |   AZ " + fmtNum (visual.azimuthDegrees) + "  EL " + fmtNum (visual.elevationDegrees)
            + "  DIST " + fmtNum (visual.distance) + " m",
        "DOP " + String (visual.dopplerRatio, 3) + "  DELAY " + fmtNum (visual.dopplerDelayMs)
            + " ms   |   ATT " + fmtNum (orbitalis::acoustics::distanceGainDb (visual.distance, float (knobs[kDistanceGain].getValue())))
            + " dB  AIR " + fmtNum (visual.airCutoffHz * 0.001f) + " kHz  ENV " + String (roundToInt (100.0f * visual.energyEnvelope)) + "%"
    };
    for (int i = 0; i < 2; ++i)
    {
        g.setColour (rgb (0x080a0e).withAlpha (0.86f));
        g.fillRoundedRectangle (12.0f, 10.0f + 17.0f * float (i), 524.0f, 16.0f, 3.0f);
        const auto left  = lines[i].upToFirstOccurrenceOf ("|", false, false);
        const auto right = lines[i].fromFirstOccurrenceOf ("|", false, false).trim();
        text (g, left,         18, 10 + 17 * i, 224, 16, i ? dim : t.digits, 11.4f, true, Justification::centredLeft);
        text (g, "|  " + right, 244, 10 + 17 * i, 288, 16, i ? dim : t.mod,  11.4f, true, Justification::centredLeft);
    }

    // 5. Top-right Status Badge (Armed/Running when in Level Trigger) + Zoom Range Pill
    if (motionTriggerIndex != 0)
    {
        const float trigX = dome ? float (stageW - 384) : float (scalePillBounds.getX() - 96);
        const Rectangle<float> trigPill (trigX, 10.0f, 88.0f, 24.0f);
        const bool active = visual.motionActive;
        g.setColour (rgb (0x0c1118).withAlpha (0.86f));
        g.fillRoundedRectangle (trigPill, 11.0f);
        g.setColour (active ? rgb (0x10b981).withAlpha (0.9f) : rgb (0xf59e0b).withAlpha (0.75f));
        g.drawRoundedRectangle (trigPill, 11.0f, 1.1f);
        g.setColour (active ? rgb (0x10b981) : rgb (0xf59e0b));
        g.fillEllipse (trigPill.getX() + 9.0f, trigPill.getCentreY() - 3.5f, 7.0f, 7.0f);
        text (g, active ? "RUNNING" : "ARMED", roundToInt (trigPill.getX()) + 18, 10, 64, 24,
              active ? rgb (0x6ee7b7) : rgb (0xfcd34d), 10.2f, true);
    }

    g.setColour (rgb (0x0c1118).withAlpha (0.84f));
    g.fillRoundedRectangle (scalePillBounds.toFloat(), 11.0f);
    g.setColour (rgb (0x364454).withAlpha (0.8f));
    g.drawRoundedRectangle (scalePillBounds.toFloat(), 11.0f, 1.0f);
    text (g, String (range, range < 10.0f ? 1 : 0) + " m",
          scalePillBounds.getX() + 4, scalePillBounds.getY(), scalePillBounds.getWidth() - 8, scalePillBounds.getHeight(),
          t.digits, 11.5f, true);
}

//==============================================================================
// Right Panel: Acoustics Curve (explicit m / dB / kHz axes) + Continuous Meter
//==============================================================================
void Observatory::drawMeters (Graphics& g)
{
    auto& t = skin.t;
    using namespace orbitalis::acoustics;
    const auto& fmt = orbitalis::getOutputFormatInfo (visual.outputFormat);
    const auto dim = rgb (0x92a4b8);

    text (g, "DIST (dB)", 1072, 6, 100, 18, t.accent, 10.8f, true, Justification::centredLeft);
    text (g, "AIR (kHz)", 1244, 6, 98, 18, t.mod, 10.8f, true, Justification::centredRight);

    const Rectangle<int> plot (1102, 28, 202, 92);
    g.setColour (rgb (0x0c1016));
    g.fillRect (plot);

    const float ceiling = maximumCutoffForRate (audioProcessor.getSampleRate());
    const float ceilingKHz = ceiling * 0.001f;

    const int dbTicks[] { 0, -20, -40, -60 };
    for (int i = 0; i < 4; ++i)
    {
        const float frac = float (i) / 3.0f;
        const int y = plot.getY() + roundToInt (frac * float (plot.getHeight()));
        g.setColour (rgb (0x1c2530));
        g.drawHorizontalLine (y, float (plot.getX()), float (plot.getRight()));

        text (g, String (dbTicks[i]), 1068, y - 7, 30, 14, t.accent.withAlpha (0.82f), 9.5f, true, Justification::centredRight);

        const float khz = jmax (0.2f, ceilingKHz * (1.0f - frac));
        const String khzLabel = khz >= 10.0f ? String (roundToInt (khz)) + "k"
                                             : String (khz, 1) + "k";
        text (g, khzLabel, plot.getRight() + 4, y - 7, 36, 14, t.mod.withAlpha (0.85f), 9.5f, true, Justification::centredLeft);
    }

    for (int i = 0; i <= 4; ++i)
    {
        const int x = plot.getX() + roundToInt (float (plot.getWidth()) * float (i) / 4.0f);
        g.setColour (rgb (0x1c2530));
        g.drawVerticalLine (x, float (plot.getY()), float (plot.getBottom()));
        text (g, String (i * 10), x - 14, plot.getBottom() + 3, 28, 13, dim, 9.8f, true);
    }
    text (g, "DISTANCE (m)", plot.getX(), plot.getBottom() + 17, plot.getWidth(), 14, dim.withAlpha (0.78f), 9.8f, true);

    g.setColour (rgb (0x2f3b49));
    g.drawRect (plot);

    const float distSlope = float (knobs[kDistanceGain].getValue());
    const float airAmt    = float (knobs[kAir].getValue() * 0.01);

    for (int j = 0; j < 2; ++j)
    {
        Path curve;
        for (int i = 0; i <= plot.getWidth(); ++i)
        {
            const float d = 40.0f * float (i) / float (plot.getWidth());
            const float v = j ? jlimit (0.0f, 1.0f, airCutoffTarget (d, airAmt, ceiling) / ceiling)
                              : norm (distanceGainDb (d, distSlope));
            const Point pt (float (plot.getX() + i), float (plot.getBottom()) - float (plot.getHeight()) * v);
            if (i == 0) curve.startNewSubPath (pt);
            else        curve.lineTo (pt);
        }
        g.setColour (j ? t.mod : t.accent);
        g.strokePath (curve, PathStrokeType (1.7f));
    }

    const float clampedDist = jlimit (0.0f, 40.0f, visual.distance);
    const float cursorX = float (plot.getX()) + (clampedDist / 40.0f) * float (plot.getWidth());
    g.setColour (Colours::white.withAlpha (0.75f));
    g.drawVerticalLine (roundToInt (cursorX), float (plot.getY()), float (plot.getBottom()));

    const float liveDistY = float (plot.getBottom()) - float (plot.getHeight()) * norm (distanceGainDb (clampedDist, distSlope));
    const float liveAirY  = float (plot.getBottom()) - float (plot.getHeight()) * jlimit (0.0f, 1.0f, airCutoffTarget (clampedDist, airAmt, ceiling) / ceiling);
    g.setColour (t.accent);
    g.fillEllipse (cursorX - 3.0f, liveDistY - 3.0f, 6.0f, 6.0f);
    g.setColour (t.mod);
    g.fillEllipse (cursorX - 3.0f, liveAirY - 3.0f, 6.0f, 6.0f);

    g.setColour (rgb (0x2f3946));
    g.drawHorizontalLine (158, float (stageW), 1348.0f);

    text (g, "OUTPUT (dBFS)", 1072, 164, 118, 20, dim, 10.8f, true, Justification::centredLeft);
    text (g, "BED",    1224, 164, 38, 20, rgb (0x34d399), 10.5f, true);
    text (g, "HEIGHT", 1266, 164, 62, 20, rgb (0x38bdf8), 10.5f, true);

    constexpr int meterTop = 192;
    constexpr int meterHeight = 274;
    constexpr int meterBottom = meterTop + meterHeight;

    for (int d : { 0, -6, -12, -18, -36, -60 })
    {
        const float frac = norm (float (d));
        const int y = meterBottom - roundToInt (frac * float (meterHeight));
        g.setColour (rgb (0x18212b));
        g.drawHorizontalLine (y, 1100.0f, 1342.0f);
        text (g, String (d), 1068, y - 6, 28, 12, dim.withAlpha (0.85f), 9.6f, true, Justification::centredRight);
    }

    ColourGradient bedGrad (rgb (0x059669), 0.0f, float (meterBottom),
                            rgb (0xef4444), 0.0f, float (meterTop), false);
    bedGrad.addColour (0.55, rgb (0x10b981));
    bedGrad.addColour (0.80, rgb (0xf59e0b));
    bedGrad.addColour (0.93, rgb (0xf97316));

    ColourGradient heightGrad (rgb (0x0284c7), 0.0f, float (meterBottom),
                               rgb (0xef4444), 0.0f, float (meterTop), false);
    heightGrad.addColour (0.55, rgb (0x38bdf8));
    heightGrad.addColour (0.82, rgb (0xa78bfa));
    heightGrad.addColour (0.93, rgb (0xf97316));

    for (int i = 0; i < 16; ++i)
    {
        const int x = 1102 + i * 15;
        constexpr int barW = 10;

        const orbitalis::OutputSpeaker* sp = nullptr;
        for (int n = 0; n < fmt.speakerCount; ++n)
            if (fmt.speakers[size_t (n)].channel == i)
                sp = &fmt.speakers[size_t (n)];

        g.setColour (sp != nullptr ? rgb (0x121922) : rgb (0x0b0f15));
        g.fillRoundedRectangle (float (x), float (meterTop), float (barW), float (meterHeight), 2.0f);

        if (sp == nullptr)
            continue;

        const float level = jlimit (0.0f, 1.0f, smoothLevels[size_t (i)]);
        const int fillH = roundToInt (level * float (meterHeight));
        if (fillH > 0)
        {
            Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (x, meterBottom - fillH, barW, fillH);
            g.setGradientFill (sp->isHeight ? heightGrad : bedGrad);
            g.fillRoundedRectangle (float (x), float (meterTop), float (barW), float (meterHeight), 2.0f);
        }

        if (peaks[size_t (i)] > 0.01f)
        {
            const int peakY = meterBottom - roundToInt (jlimit (0.0f, 1.0f, peaks[size_t (i)]) * float (meterHeight));
            g.setColour (Colours::white.withAlpha (0.92f));
            g.fillRect (x, jmax (meterTop, peakY - 1), barW, 2);
        }

        if (clipHold[size_t (i)] > 0)
        {
            g.setColour (rgb (0xff3b30));
            g.fillRect (x, meterTop, barW, 4);
        }

        const auto labelCol = sp->isHeight ? rgb (0x7dd3fc) : rgb (0x6ee7b7);
        text (g, sp->label, x - 7, meterBottom + 4 + (i % 2) * 11, 24, 11, labelCol.withAlpha (0.92f), 9.4f, true);
    }
}

//==============================================================================
// Stage Mouse & Wheel Interactions (Fixed 3D Orbit + FREE / ELEV / PLAN Drag)
//==============================================================================
void Observatory::stageMouseWheel (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (e.x >= stageW)
        return;
    if (std::abs (w.deltaY) < 1.0e-5f)
        return;

    const float factor = std::pow (0.88f, w.deltaY * 4.5f);
    range = jlimit (2.0f, 100.0f, range * factor);
    invalidateStageBg();
}

void Observatory::stageMouseDoubleClick (const MouseEvent& e)
{
    if (scalePillBounds.contains (e.getPosition()))
    {
        range = 10.0f;
        invalidateStageBg();
    }
}

int Observatory::hitTestStageHandle (Point p) const
{
    const auto centre = project (float (knobs[kCenterX].getValue()),
                                 float (knobs[kCenterZ].getValue()),
                                 float (knobs[kCenterY].getValue()));
    const auto rHandle = radiusHandlePoint();

    float best = 24.0f;
    int hit = -1;
    auto candidate = [&] (int target, float d)
    {
        if (d < best)
        {
            best = d;
            hit = target;
        }
    };

    candidate (-2, p.getDistanceFrom (centre));
    candidate (-3, p.getDistanceFrom (rHandle));

    for (int i = 0; i < workingStack.count; ++i)
    {
        const auto& m = workingStack.modifiers[size_t (i)];
        if (! m.enabled || m.type == MT::random || m.type == MT::turbulence)
            continue;
        const auto hp = handle (i);
        const auto delta = p - hp;
        float d = delta.getDistanceFromOrigin();
        if (m.type == MT::tether) d = jmin (d, std::abs (jmax (std::abs (delta.x), std::abs (delta.y)) - 11.0f));
        if (m.type == MT::vortex) d = jmin (d, std::abs (d - 7.5f));
        if (i == selectedModifierIndex) d -= 0.25f;
        candidate (i, d);
    }

    return hit;
}

void Observatory::stageMouseMove (const MouseEvent& e)
{
    if (e.x >= stageW)
    {
        if (hoveredHandle != -1)
        {
            hoveredHandle = -1;
            stageView.setMouseCursor (MouseCursor::NormalCursor);
            stageView.repaint();
        }
        return;
    }

    const int nextHover = hitTestStageHandle (e.position);
    if (nextHover != hoveredHandle)
    {
        hoveredHandle = nextHover;
        stageView.setMouseCursor (hoveredHandle != -1 ? MouseCursor::DraggingHandCursor
                                                      : MouseCursor::NormalCursor);
        stageView.repaint();
    }
}

void Observatory::stageMouseDown (const MouseEvent& e)
{
    if (e.x >= stageW)
        return;

    drag = hitTestStageHandle (e.position);
    draggingElevation = e.mods.isShiftDown();
    dragStartMouse = e.position;

    // Empty space in 3D orbits camera (Free: yaw+pitch; Elev: horizontal yaw only; Plan: locked top-down)
    if (drag == -1 && dome)
    {
        if (camMode != Camera3DMode::plan)
        {
            drag = -4;
            oldYaw = yaw;
            oldPitch = pitch;
        }
        return;
    }

    if (drag >= 0 && drag < workingStack.count)
    {
        selectedModifierIndex = drag;
        updateModifierList();
        updateModifierControls();

        const auto& m = workingStack.modifiers[size_t (drag)];
        if (m.type == MT::wind)
        {
            dragStartX = m.velocityX;
            dragStartY = dragPlaneY = m.velocityY;
            dragStartZ = m.velocityZ;
            beginForceAxisGesture (drag, 0);
            beginForceAxisGesture (drag, 1);
            beginForceAxisGesture (drag, 2);
        }
        else if (m.type == MT::vortex)
        {
            dragStartX = m.vortexCenterX;
            dragStartY = dragPlaneY = 0.0f;
            dragStartZ = m.vortexCenterZ;
            beginForceAxisGesture (drag, 0);
            beginForceAxisGesture (drag, 2);
        }
        else if (m.type == MT::tether)
        {
            dragStartX = m.tetherAnchorX;
            dragStartY = dragPlaneY = m.tetherAnchorY;
            dragStartZ = m.tetherAnchorZ;
            beginForceAxisGesture (drag, 0);
            beginForceAxisGesture (drag, 1);
            beginForceAxisGesture (drag, 2);
        }
    }
    else if (drag == -2)
    {
        dragStartX = float (knobs[kCenterX].getValue());
        dragStartY = dragPlaneY = float (knobs[kCenterY].getValue());
        dragStartZ = float (knobs[kCenterZ].getValue());
        param ("centerX").beginChangeGesture();
        param ("centerY").beginChangeGesture();
        param ("centerZ").beginChangeGesture();
    }
    else if (drag == -3)
    {
        dragPlaneY = float (knobs[kCenterY].getValue());
        param ("radius").beginChangeGesture();
    }
}

void Observatory::stageMouseDrag (const MouseEvent& e)
{
    if (drag == -1)
        return;

    if (drag == -4)
    {
        // Natural non-inverted horizontal orbit: dragging right rotates scene right!
        yaw = oldYaw - float (e.getDistanceFromDragStartX()) * 0.009f;
        if (camMode == Camera3DMode::free)
        {
            pitch = jlimit (0.08f, 1.35f, oldPitch - float (e.getDistanceFromDragStartY()) * 0.007f);
            savedFreeYaw = yaw;
            savedFreePitch = pitch;
        }
        invalidateStageBg();
        return;
    }

    const bool shiftNow = e.mods.isShiftDown();
    if (shiftNow != draggingElevation)
    {
        draggingElevation = shiftNow;
        dragStartMouse = e.position;
        if (drag == -2)
        {
            dragStartX = float (knobs[kCenterX].getValue());
            dragStartY = dragPlaneY = float (knobs[kCenterY].getValue());
            dragStartZ = float (knobs[kCenterZ].getValue());
        }
        else if (drag >= 0 && drag < workingStack.count)
        {
            const auto& m = workingStack.modifiers[size_t (drag)];
            dragStartX = (m.type == MT::wind ? m.velocityX : (m.type == MT::tether ? m.tetherAnchorX : m.vortexCenterX));
            dragStartY = dragPlaneY = (m.type == MT::wind ? m.velocityY : (m.type == MT::tether ? m.tetherAnchorY : 0.0f));
            dragStartZ = (m.type == MT::wind ? m.velocityZ : (m.type == MT::tether ? m.tetherAnchorZ : m.vortexCenterZ));
        }
    }

    auto setParamValue = [this] (const char* id, float value)
    {
        auto& p = param (id);
        p.setValueNotifyingHost (p.convertTo0to1 (value));
    };

    // Dedicated 1:1 Elevation View dragging (up/down = Y height, left/right = screen horizontal axis)
    const bool inElevMode = (dome && camMode == Camera3DMode::elevation);
    const float u3d = stageScale3D();
    const float cYaw = std::cos (yaw);
    const float sYaw = std::sin (yaw);

    if (drag == -2)
    {
        if (inElevMode)
        {
            const float dH = (e.position.x - dragStartMouse.x) / u3d;
            const float dY = -(e.position.y - dragStartMouse.y) / u3d;
            setParamValue ("centerX", jlimit (-20.0f, 20.0f, dragStartX + cYaw * dH));
            setParamValue ("centerY", jlimit (-20.0f, 20.0f, dragStartY + dY));
            setParamValue ("centerZ", jlimit (-20.0f, 20.0f, dragStartZ - sYaw * dH));
        }
        else if (draggingElevation)
        {
            const float nextY = jlimit (-20.0f, 20.0f, dragStartY - (e.position.y - dragStartMouse.y) * elevationPerPixel());
            dragPlaneY = nextY;
            setParamValue ("centerY", nextY);
        }
        else
        {
            const auto xz = unprojectToPlaneY (e.position, dragPlaneY);
            setParamValue ("centerX", jlimit (-20.0f, 20.0f, xz.x));
            setParamValue ("centerZ", jlimit (-20.0f, 20.0f, xz.y));
        }
    }
    else if (drag == -3)
    {
        if (inElevMode)
        {
            const auto centreScreen = project (float (knobs[kCenterX].getValue()),
                                               float (knobs[kCenterZ].getValue()),
                                               float (knobs[kCenterY].getValue()));
            const float r = std::abs (e.position.x - centreScreen.x) / u3d;
            setParamValue ("radius", jlimit (0.0f, 20.0f, r));
        }
        else
        {
            const auto xz = unprojectToPlaneY (e.position, dragPlaneY);
            const float r = xz.getDistanceFrom ({ float (knobs[kCenterX].getValue()), float (knobs[kCenterZ].getValue()) });
            setParamValue ("radius", jlimit (0.0f, 20.0f, r));
        }
    }
    else if (drag >= 0 && drag < workingStack.count)
    {
        auto& m = workingStack.modifiers[size_t (drag)];
        const float maxValue = (m.type == MT::wind) ? 50.0f : 20.0f;

        if (inElevMode)
        {
            const float dH = (e.position.x - dragStartMouse.x) / u3d;
            const float dY = -(e.position.y - dragStartMouse.y) / u3d;
            const float nx = jlimit (-maxValue, maxValue, dragStartX + cYaw * dH);
            const float nz = jlimit (-maxValue, maxValue, dragStartZ - sYaw * dH);
            setModifierFieldValue (0, nx);
            setModifierFieldValue (m.type == MT::vortex ? 1 : 2, nz);
            setForceAxisValue (drag, 0, nx);
            setForceAxisValue (drag, 2, nz);
            if (m.type == MT::wind || m.type == MT::tether)
            {
                const float ny = jlimit (-maxValue, maxValue, dragStartY + dY);
                setModifierFieldValue (1, ny);
                setForceAxisValue (drag, 1, ny);
            }
        }
        else if (draggingElevation && (m.type == MT::wind || m.type == MT::tether))
        {
            const float nextY = jlimit (-maxValue, maxValue, dragStartY - (e.position.y - dragStartMouse.y) * elevationPerPixel());
            dragPlaneY = nextY;
            setModifierFieldValue (1, nextY);
            setForceAxisValue (drag, 1, nextY);
        }
        else
        {
            const auto xz = unprojectToPlaneY (e.position, dragPlaneY);
            const float nx = jlimit (-maxValue, maxValue, xz.x);
            const float nz = jlimit (-maxValue, maxValue, xz.y);
            setModifierFieldValue (0, nx);
            setModifierFieldValue (m.type == MT::vortex ? 1 : 2, nz);
            setForceAxisValue (drag, 0, nx);
            setForceAxisValue (drag, 2, nz);
        }

        commitStack();
        const ScopedValueSetter<bool> guard (updatingModifierControls, true);
        for (int i : { 0, 1, 2 })
            if (force[size_t (i)].isVisible())
                force[size_t (i)].setValue (getModifierFieldValue (i), dontSendNotification);
    }

    stageView.repaint();
}

void Observatory::stageMouseUp (const MouseEvent&)
{
    if (drag == -2)
    {
        param ("centerX").endChangeGesture();
        param ("centerY").endChangeGesture();
        param ("centerZ").endChangeGesture();
    }
    else if (drag == -3)
    {
        param ("radius").endChangeGesture();
    }
    else if (drag >= 0 && drag < workingStack.count)
    {
        const auto type = workingStack.modifiers[size_t (drag)].type;
        if (type == MT::wind || type == MT::tether)
        {
            endForceAxisGesture (drag, 0);
            endForceAxisGesture (drag, 1);
            endForceAxisGesture (drag, 2);
        }
        else if (type == MT::vortex)
        {
            endForceAxisGesture (drag, 0);
            endForceAxisGesture (drag, 2);
        }
    }
    drag = -1;
    draggingElevation = false;
}

//==============================================================================
// Console Mouse & Wheel Interactions (UFI Slot Strip)
//==============================================================================
void Observatory::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (Rectangle<int> (462, 618, 522, 38).contains (e.getPosition()))
    {
        firstSlot = jlimit (0, jmax (0, workingStack.count - 4), firstSlot + (w.deltaX + w.deltaY < 0.0f ? 1 : -1));
        invalidateFaceplate();
    }
}

void Observatory::mouseDown (const MouseEvent& e)
{
    if (Rectangle<int> (485, 620, 476, 34).contains (e.getPosition()))
    {
        const int i = firstSlot + (e.x - 485) / 119;
        if (i >= workingStack.count)
            return;
        const int x = (e.x - 485) % 119;
        auto& m = workingStack.modifiers[size_t (i)];
        if (e.mods.isPopupMenu())
        {
            PopupMenu menu;
            menu.setLookAndFeel (&skin);
            menu.addItem (toggleEffect,    m.enabled ? "Bypass" : "Enable");
            menu.addItem (duplicateEffect, "Duplicate", workingStack.canAdd());
            menu.addItem (restoreDefaults, "Restore Defaults");
            menu.addItem (resetFields,     "Reset All Fields");
            menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                [safe = Component::SafePointer<Observatory> (this), id = m.id] (int action)
                {
                    if (safe && action)
                        safe->applyModifierAction (id, action);
                });
        }
        else if (x < 18)
            applyModifierAction (m.id, toggleEffect);
        else if (x >= 99)
            removeModifier (i);
        else
        {
            selectedModifierIndex = i;
            updateModifierControls();
            invalidateFaceplate();
        }
    }
}

void Observatory::mouseDrag (const MouseEvent&) {}
void Observatory::mouseUp (const MouseEvent&) {}
void Observatory::mouseDoubleClick (const MouseEvent&) {}

//==============================================================================
// OrbitalisAudioProcessorEditor — Flicker-Free Scaling Wrapper
//==============================================================================
OrbitalisAudioProcessorEditor::OrbitalisAudioProcessorEditor (OrbitalisAudioProcessor& p)
    : AudioProcessorEditor (&p), panel (p)
{
    setOpaque (true);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, 1360, 840);

    setResizable (true, true);
    setResizeLimits (1020, 630, 1700, 1050);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (1360.0 / 840.0);

    panel.resizePercent = [this] (int n)
    {
        const int targetW = 1360 * n / 100;
        const int targetH = 840 * n / 100;
        if (getWidth() != targetW || getHeight() != targetH)
            setSize (targetW, targetH);
    };

    int initial = 100;
    if (auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
        if (display->userBounds.getHeight() < 915 || display->userBounds.getWidth() < 1400)
            initial = display->userBounds.getHeight() < 790 ? 75 : 85;
    panel.resizePercent (initial);
}

void OrbitalisAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (rgb (0x14171d));
}

void OrbitalisAudioProcessorEditor::resized()
{
    const float scale = std::min (float (getWidth()) / 1360.0f, float (getHeight()) / 840.0f);
    if (scale <= 0.0f)
        return;

    if (std::abs (scale - appliedScale) > 0.002f)
    {
        appliedScale = scale;
        if (std::abs (scale - 1.0f) < 0.002f)
            panel.setTransform (AffineTransform {});
        else
            panel.setTransform (AffineTransform::scale (scale));
    }

    const int pct = roundToInt (scale * 100.0f);
    if (pct != appliedPercent)
    {
        appliedPercent = pct;
        panel.showScale (pct);
    }
}
