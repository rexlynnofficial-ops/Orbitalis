#pragma once

#include "OrbitalisLookAndFeel.h"
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "SettingsOverlay.h"
#include "UserSettings.h"
#include <array>
#include <deque>
#include <functional>
#include <memory>

class Observatory final : public juce::Component, private juce::Timer
{
public:
    explicit Observatory (OrbitalisAudioProcessor&);
    ~Observatory() override;

    std::function<void (int)> resizePercent;
    void showScale (int n);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void applySettings (const orbitalis::ui::UserSettings&, bool save = true);

private:
    using Button = juce::TextButton;
    using Point = juce::Point<float>;
    using Param = juce::RangedAudioParameter;

    enum class Camera3DMode : int
    {
        free = 0,
        elevation = 1,
        plan = 2
    };

    class StageViewport final : public juce::Component
    {
    public:
        explicit StageViewport (Observatory& o) : owner (o) { setOpaque (true); }
        void paint (juce::Graphics& g) override { owner.paintStageAndMeters (g); }
        void mouseDown (const juce::MouseEvent& e) override { owner.stageMouseDown (e); }
        void mouseMove (const juce::MouseEvent& e) override { owner.stageMouseMove (e); }
        void mouseDrag (const juce::MouseEvent& e) override { owner.stageMouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { owner.stageMouseUp (e); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { owner.stageMouseDoubleClick (e); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { owner.stageMouseWheel (e, w); }
    private:
        Observatory& owner;
    };

    class EnvScopeView final : public juce::Component
    {
    public:
        explicit EnvScopeView (Observatory& o) : owner (o) { setOpaque (true); }
        void paint (juce::Graphics& g) override { owner.paintEnvScope (g); }
    private:
        Observatory& owner;
    };

    class FloatingVoicesHud final : public juce::Component
    {
    public:
        explicit FloatingVoicesHud (Observatory& o);
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
        void setCount (int c);
    private:
        Observatory& owner;
        int count = 1;
        int dragStartCount = 1;
        bool dragging = false;
    };

    OrbitalisAudioProcessor& audioProcessor;
    orbitalis::ui::UserSettings settings;
    orbitalis::ui::Skin skin;

    // Animated opaque sub-views
    StageViewport stageView;
    EnvScopeView envScopeView;
    FloatingVoicesHud voicesHud;

    // Offscreen caches for < 1.5 ms flicker-free rendering across all UI scales
    juce::Image faceplateCache;
    bool faceplateDirty = true;
    juce::Image stageBgCache;
    bool stageBgDirty = true;
    int envScopeTick = 0;
    int envActiveHold = 0;

    // State
    int currentPresetFlatIndex = -1;
    juce::String currentPresetName { "Init Orbit" };
    juce::File currentUserPresetFile;
    int voiceCount = 1;
    int firstSlot = 0;

    // Top bar controls (pure real-time spatial FX)
    Button zoomBtn, prevBtn, presetBtn, nextBtn, savePresetBtn;
    std::array<Button, 2> viewBtns;     // 2D, 3D
    std::array<Button, 3> inputBtns;    // CH1, SUM, SPLIT
    Button zeroBtn, freezeBtn, settingsBtn;

    // 3D viewport camera angle mode buttons (floating inside stageView when in 3D mode)
    std::array<Button, 3> camModeBtns;  // FREE, ELEV, PLAN

    // Bottom console controls
    std::array<Button, 5> addBtns;
    Button appendBtn, fieldAutoBtn, backBtn, forwardBtn;
    Button motionTriggerBtn;
    std::array<Button, 2> energyModeBtns; // TRIG, FOLLOW
    std::array<orbitalis::ui::Encoder, 16> knobs;
    std::array<orbitalis::ui::Encoder, 8> force;
    std::array<int, 16> knobParamIndices {};

    std::unique_ptr<juce::ButtonParameterAttachment> freezeBinding;
    std::unique_ptr<juce::ParameterAttachment> voicesAttachment, inputAttachment, energyAttachment, motionTriggerAttachment;
    int motionTriggerIndex = 0;
    std::uint32_t lastMidiMapRevision = 0xffffffffu;
    int lastMidiLearnParam = -2;

    Param& param (const juce::String&);
    void invalidateFaceplate() { faceplateDirty = true; repaint(); }
    void invalidateStageBg() { stageBgDirty = true; stageView.repaint(); }
    void set3DCameraMode (Camera3DMode mode);
    void setVoiceCountFromUi (int newCount);
    void showKnobMidiMenu (int paramIndex, orbitalis::ui::Encoder& enc);
    void refreshKnobMidiBadges();
    void syncAutomatedForceAxesFromProcessor();
    int forceFieldToAxis (orbitalis::ModifierType type, int fieldIndex) const noexcept;
    void beginForceAxisGesture (int slot, int axis);
    void setForceAxisValue (int slot, int axis, float value);
    void endForceAxisGesture (int slot, int axis);

    // Preset operations
    void loadFactoryPreset (int index);
    void loadUserPresetFile (const juce::File& file);
    void stepPreset (int delta);
    void showPresetMenu();
    void promptSavePreset();
    void showFieldPresetMenu();
    void promptSaveFieldPreset();

    void showChoices (Button&, const juce::StringArray&, std::function<void (int)>);
    void openSettingsOverlay();

    void timerCallback() override;
    void paintFaceplateContent (juce::Graphics&);
    void rebuildStageBgCache();
    void paintStageAndMeters (juce::Graphics&);
    void drawStageStaticBg (juce::Graphics&);
    void drawStage (juce::Graphics&);
    void drawMeters (juce::Graphics&);
    void drawConsole (juce::Graphics&);
    void paintEnvScope (juce::Graphics&);

    // Stage interactions (in StageViewport local coordinates: 0..1348, 0..500)
    void stageMouseDown (const juce::MouseEvent&);
    void stageMouseMove (const juce::MouseEvent&);
    void stageMouseDrag (const juce::MouseEvent&);
    void stageMouseUp (const juce::MouseEvent&);
    void stageMouseDoubleClick (const juce::MouseEvent&);
    void stageMouseWheel (const juce::MouseEvent&, const juce::MouseWheelDetails&);
    int hitTestStageHandle (Point p) const;

    float range = 10.0f;
    float yaw = 0.62f, pitch = 0.47f, oldYaw = 0.0f, oldPitch = 0.0f;
    float savedFreeYaw = 0.62f, savedFreePitch = 0.47f;
    bool dome = false;
    Camera3DMode camMode = Camera3DMode::free;
    int drag = -1;
    int hoveredHandle = -1;
    bool draggingElevation = false;
    float dragStartX = 0.0f, dragStartY = 0.0f, dragStartZ = 0.0f;
    Point dragStartMouse {};
    float dragPlaneY = 0.0f;

    float stageScale3D() const noexcept;
    float stageFloorOffset3D() const noexcept;
    Point project (float x, float z, float y = 0.0f) const;
    Point unprojectToPlaneY (Point screenPt, float planeY) const;
    float elevationPerPixel() const;
    float depthFactor (float x, float y, float z) const;
    Point handle (int) const;
    Point radiusHandlePoint() const;

    // Equal compact directional trails for ALL active particles (12 frames)
    static constexpr size_t maxParticleTrail = 12;
    std::array<std::deque<std::array<float, 3>>, orbitalis::maxParticles> particleTrails;

    // Output meters (smoothed continuous level + peak hold + clip timer)
    std::array<float, 16> smoothLevels {};
    std::array<float, 16> peaks {};
    std::array<int, 16> hold {};
    std::array<int, 16> clipHold {};

    std::array<float, 316> samples {}, envelopes {};
    OrbitalisAudioProcessor::VisualState visual;
    orbitalis::MotionStack workingStack;
    int selectedModifierIndex = -1;
    std::uint32_t lastSeenRevision = 0;
    bool updatingModifierControls = false;

    void loadStackFromProcessor();
    void commitStack();
    void updateModifierList();
    void updateModifierControls();
    void addModifier (orbitalis::ModifierType);
    void removeModifier (int);
    void applyModifierAction (int, int);
    int findModifierIndexById (int) const;
    float getModifierFieldValue (int, bool = false) const;
    bool setModifierFieldValue (int, float);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Observatory)
};

class OrbitalisAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit OrbitalisAudioProcessorEditor (OrbitalisAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Observatory panel;
    float appliedScale = -1.0f;
    int appliedPercent = -1;
};
