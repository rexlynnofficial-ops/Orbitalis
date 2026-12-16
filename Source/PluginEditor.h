#pragma once
#include "OrbitalisLookAndFeel.h"
#include "PluginProcessor.h"
#include <deque>

class Observatory final : public juce::Component, private juce::Timer
{
public:
    explicit Observatory(OrbitalisAudioProcessor&);
    ~Observatory() override;
    std::function<void(int)> resizePercent;
    void showScale(int n){ zoom.setButtonText(juce::String(n)+"%"); }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&,const juce::MouseWheelDetails&) override;
    void setTheme(int,bool save=true);
private:
    using Button=juce::TextButton;
    using Point=juce::Point<float>;
    using Param=juce::RangedAudioParameter;
    OrbitalisAudioProcessor& audioProcessor;
    orbitalis::ui::Skin skin;
    int theme=0,preset=-1,voiceCount=1,firstSlot=0;
    Button factory,prev,next,zoom,zero,freeze,themeName,less,more,append,fieldAuto,back,forward;
    std::array<Button,4> dots;
    std::array<Button,3> views,inputs;
    std::array<Button,2> modes;
    std::array<Button,5> ranges,add;
    std::array<orbitalis::ui::Encoder,16> knobs;
    std::array<orbitalis::ui::Encoder,8> force;
    std::unique_ptr<juce::ButtonParameterAttachment> freezeBinding;
    std::unique_ptr<juce::ParameterAttachment> voices,input,energy;
    Param& param(const juce::String&);
    void load(int);
    void showChoices(Button&,const juce::StringArray&,std::function<void(int)>);
    void timerCallback() override;
    void drawStage(juce::Graphics&);
    void drawMeters(juce::Graphics&);
    void drawConsole(juce::Graphics&);
    float range=10,yaw=.62f,pitch=.47f,oldYaw=0,oldPitch=0;
    bool dome=false;
    int drag=-1;
    Point project(float x,float z,float y=0) const;
    Point handle(int) const;
    struct Wave { Point centre; double time; };
    std::deque<Wave> waves;
    std::deque<std::array<float,3>> history;
    std::array<float,16> peaks{};
    std::array<int,16> hold{};
    std::array<float,310> samples{},envelopes{};
    OrbitalisAudioProcessor::VisualState visual;
    orbitalis::MotionStack workingStack;
    int selectedModifierIndex=-1;
    std::uint32_t lastSeenRevision=0;
    bool updatingModifierControls=false;
    void loadStackFromProcessor();
    void commitStack();
    void updateModifierList();
    void updateModifierControls();
    void addModifier(orbitalis::ModifierType);
    void removeModifier(int);
    void applyModifierAction(int,int);
    int findModifierIndexById(int) const;
    float getModifierFieldValue(int,bool=false) const;
    bool setModifierFieldValue(int,float);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Observatory)
};
class OrbitalisAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit OrbitalisAudioProcessorEditor (OrbitalisAudioProcessor&);
    void resized() override;
private:
    Observatory panel;
};
