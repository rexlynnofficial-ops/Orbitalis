#include "PluginEditor.h"
#include "AcousticModel.h"

using namespace juce;
using namespace orbitalis::ui;
using MT=orbitalis::ModifierType;
namespace
{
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
        static const ModifierTypeSpec wind { "Wind", "Wind", windParameterSpecs.data(), 6 };
        static const ModifierTypeSpec vortex { "Vortex", "Vortex", vortexParameterSpecs.data(), 6 };
        static const ModifierTypeSpec tether { "Tether", "Tether", tetherParameterSpecs.data(), 5 };
        static const ModifierTypeSpec turbulence { "Turbulence", "Turb", turbulenceParameterSpecs.data(), 2 };
        static const ModifierTypeSpec random { "Random", "Random", randomParameterSpecs.data(), 2 };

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

constexpr MT kinds[]{MT::vortex,MT::wind,MT::tether,MT::turbulence,MT::random};
Colour tone(MT m)
{
    switch(m)
    {
        case MT::vortex:return rgb(0xb8a0ff);
        case MT::wind:return rgb(0x56d6ff);
        case MT::tether:return rgb(0xffb954);
        case MT::turbulence:return rgb(0x69e2b2);
        case MT::random:return rgb(0xff8693);
    }
    return Colours::white;
}
PropertiesFile::Options options()
{
    PropertiesFile::Options o;
    o.applicationName="Orbitalis";o.folderName="CaLog Audio";
    o.filenameSuffix="settings";o.osxLibrarySubFolder="Application Support";
    return o;
}
struct FieldPanel final : Component
{
    std::array<Encoder,5> enc;
    explicit FieldPanel(OrbitalisAudioProcessor& p)
    {
        const char* labels[]={"Range","Direction","Focus","Drag","Speed"};
        for(size_t i=0;i<enc.size();++i)
        {
            auto& e=enc[i];auto& par=p.fieldParameter(int(i));
            e.caption=labels[i];e.bind(par);e.unit=" "+par.getLabel();
            addAndMakeVisible(e);e.setBounds(6+int(i)*94,10,94,114);
        }
        setSize(482,134);
    }
    Skin panelSkin;
    ~FieldPanel() override {setLookAndFeel(nullptr);}
    void paint(Graphics& g) override {metal(g,getLocalBounds(),panelSkin.t);}
};
float db(float v){return Decibels::gainToDecibels(v,-60.f);}
float norm(float v){return jlimit(0.f,1.f,1.f+v/60.f);}
}
Observatory::Param& Observatory::param(const String& id)
{
    for(auto* p:audioProcessor.getParameters())
        if(auto* r=dynamic_cast<Param*>(p);r&&r->paramID==id)return *r;
    jassertfalse;std::terminate();
}
void Observatory::setTheme(int i,bool save)
{
    theme=jlimit(0,3,i);skin.apply(theme);
    themeName.setButtonText(skin.t.name);
    for(int n=0;n<4;++n)dots[size_t(n)].setToggleState(theme==n,dontSendNotification);
    sendLookAndFeelChange();repaint();
    if(save)
    {
        PropertiesFile settings(options());
        settings.setValue("theme",theme);settings.saveIfNeeded();
    }
}
void Observatory::load(int i)
{
    preset=(i+6)%6;
    audioProcessor.loadFactory(preset);
    factory.setButtonText(audioProcessor.factoryNames()[preset]);
    selectedModifierIndex=-1;loadStackFromProcessor();history.clear();waves.clear();
}
Observatory::Observatory(OrbitalisAudioProcessor& p):audioProcessor(p)
{
    setOpaque(true);setLookAndFeel(&skin);
    auto button=[this](TextButton& b,String name,int x,int y,int w,int h,std::function<void()> click)
    {
        addAndMakeVisible(b);b.setBounds(x,y,w,h);b.setButtonText(name);b.onClick=std::move(click);
    };
    button(zoom,"100%",249,12,47,20,[this]{
        showChoices(zoom,{"75%","85%","100%","115%","125%"},[this](int i){
            constexpr int sizes[]{75,85,100,115,125};if(resizePercent)resizePercent(sizes[i]);});
    });
    button(prev,String::fromUTF8("◀"),316,8,26,28,[this]{load(preset<0?5:preset-1);});
    button(factory,"Factory Presets",342,8,204,28,[this]{
        showChoices(factory,audioProcessor.factoryNames(),[this](int i){load(i);});
    });
    factory.getProperties().set("display",true);
    button(next,String::fromUTF8("▶"),546,8,26,28,[this]{load(preset+1);});
    const char* viewNames[]{"2D CAD","3D DOME","WAVE"};
    const char* inputNames[]{"CH1","SUM","SPLIT"};
    for(int i=0;i<3;++i)
    {
        button(views[size_t(i)],viewNames[i],592+58*i,12,58,20,[this,i]{
            if(i==2){waves.clear();return;}
            dome=i==1;views[0].setToggleState(!dome,dontSendNotification);views[1].setToggleState(dome,dontSendNotification);
        });
        button(inputs[size_t(i)],inputNames[i],786+43*i,12,43,20,[this,i]{input->setValueAsCompleteGesture(float(i));});
    }
    views[0].setToggleState(true,dontSendNotification);
    views[2].setClickingTogglesState(true);views[2].setToggleState(true,dontSendNotification);
    input=std::make_unique<ParameterAttachment>(param("inputMode"),[this](float v){
        for(int i=0;i<3;++i)inputs[size_t(i)].setToggleState(i==roundToInt(v),dontSendNotification);
    });input->sendInitialUpdate();
    button(zero,"ZERO",935,8,70,28,[this]{audioProcessor.requestResetFieldState();history.clear();waves.clear();});
    button(freeze,"FREEZE",1011,8,82,28,{});
    for(auto* b:{&zero,&freeze})b->getProperties().set("action",true);
    freeze.setClickingTogglesState(true);
    freezeBinding=std::make_unique<ButtonParameterAttachment>(param("freeze"),freeze);
    button(themeName,"",1113,9,111,26,[this]{setTheme((theme+1)%4);});
    for(int i=0;i<4;++i)
    {
        auto& b=dots[size_t(i)];button(b,"",1227+i*23,9,23,26,[this,i]{setTheme(i);});
        b.getProperties().set("dot",i);b.setName(themes[i].name);b.setTooltip(themes[i].name);
    }
    for(int i=0;i<5;++i)
    {
        constexpr int scales[]{5,10,20,50,100};
        button(ranges[size_t(i)],String(scales[i])+"m",870+40*i,65,40,20,[this,i]{
            constexpr int values[]{5,10,20,50,100};range=float(values[i]);
            for(int j=0;j<5;++j)ranges[size_t(j)].setToggleState(i==j,dontSendNotification);
        });
        auto& b=add[size_t(i)];const auto kind=kinds[i];
        button(b,i==4?"+RAND":"+"+String(modifierTypeSpec(kind).shortName).toUpperCase(),455+i*69,594,66,23,[this,kind]{addModifier(kind);});
        b.getProperties().set("tint",(int64)tone(kind).getARGB());
    }
    ranges[1].setToggleState(true,dontSendNotification);
    button(less,"-",328,563,24,21,[this]{voices->setValueAsCompleteGesture(float(jmax(1,voiceCount-1)));});
    button(more,"+",397,563,24,21,[this]{voices->setValueAsCompleteGesture(float(jmin(16,voiceCount+1)));});
    voices=std::make_unique<ParameterAttachment>(param("particleCount"),[this](float v){
        voiceCount=roundToInt(v);less.setEnabled(voiceCount>1);more.setEnabled(voiceCount<16);repaint();
    });voices->sendInitialUpdate();
    button(append,String::fromUTF8("Presets ▾"),804,594,82,23,[this]{
        showChoices(append,{"Crosswind","Whirlpool","Buffeting","Jitter"},[this](int i){
            if(workingStack.appendPreset(i)){selectedModifierIndex=workingStack.count-2;commitStack();updateModifierList();updateModifierControls();}
        });
    });
    button(fieldAuto,"Field Auto",890,594,89,23,[this]{
        auto panel=std::make_unique<FieldPanel>(audioProcessor);
        panel->panelSkin.apply(theme);panel->setLookAndFeel(&panel->panelSkin);
        CallOutBox::launchAsynchronously(std::move(panel),fieldAuto.getBounds(),this);
    });
    button(back,"<",455,627,20,32,[this]{firstSlot=jmax(0,firstSlot-1);repaint();});
    button(forward,">",959,627,20,32,[this]{firstSlot=jmin(jmax(0,workingStack.count-4),firstSlot+1);repaint();});
    for(int i=0;i<2;++i)button(modes[size_t(i)],i?"FOLLOW":"TRIG",1216+59*i,563,59,20,[this,i]{energy->setValueAsCompleteGesture(float(i));});
    energy=std::make_unique<ParameterAttachment>(param("energyMode"),[this](float v){
        modes[0].setToggleState(v<.5f,dontSendNotification);modes[1].setToggleState(v>=.5f,dontSendNotification);
    });energy->sendInitialUpdate();
    const char* ids[]{"azimuth","orbitRate","radius","centerX","centerY","centerZ","spread","orbitSpread","timeSpread","levelSpread",
                      "doppler","distanceGain","air","energyThreshold","energyAttack","energyRelease"};
    const char* units[]{"°"," Hz"," m"," m"," m"," m"," m","%"," ms"," dB","%"," dB","%"," dB"," ms"," ms"};
    const int digits[]{1,3,2,2,2,2,2,0,1,1,0,2,0,1,1,0};
    for(int i=0;i<16;++i)
    {
        auto& e=knobs[size_t(i)];e.bind(param(ids[i]));
        e.caption=e.getName().replace("Energy ","");e.unit=String::fromUTF8(units[i]);e.decimals=digits[i];
        if(i<10)e.setBounds(12+i%5*84,591+i/5*122,83,115);
        else e.setBounds(1013+(i-10)%3*110,590+(i-10)/3*102,108,99);
        addAndMakeVisible(e);
    }
    for(int i=0;i<8;++i)
    {
        auto& e=force[size_t(i)];addChildComponent(e);
        if(i<7)e.onValueChange=[this,i]{
            if(updatingModifierControls||selectedModifierIndex<0)return;
            const float v=float(force[size_t(i)].getValue());
            if(i==6)workingStack.modifiers[size_t(selectedModifierIndex)].energyAmount=v*.01f;
            else if(!setModifierFieldValue(i,v))return;
            commitStack();
        };
    }
    force[6].setRange(0,100,.1);force[6].setDoubleClickReturnValue(true,0);
    force[6].caption="ENV MIX";force[7].caption="SLOT";
    for(int i:{6,7}){force[size_t(i)].unit="%";force[size_t(i)].decimals=1;}
    setTheme(PropertiesFile(options()).getIntValue("theme",0),false);
    setSize(1360,840);loadStackFromProcessor();timerCallback();startTimerHz(30);
}
Observatory::~Observatory(){stopTimer();setLookAndFeel(nullptr);}
int Observatory::findModifierIndexById (int id) const
{
    for (int i = 0; i < workingStack.count; ++i)
        if (workingStack.modifiers[(size_t) i].id == id)
            return i;

    return -1;
}

void Observatory::loadStackFromProcessor()
{
    int selectedId = -1;

    if (selectedModifierIndex >= 0 && selectedModifierIndex < workingStack.count)
        selectedId = workingStack.modifiers[(size_t) selectedModifierIndex].id;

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
        selectedModifierIndex = juce::jmax (-1, selectedModifierIndex - 1);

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

    auto m = workingStack.modifiers[(size_t) selectedModifierIndex];
    if (defaults) m.resetParameters();

    switch (m.type)
    {
        case orbitalis::ModifierType::wind:
        {
            const float values[] = { m.velocityX, m.velocityY, m.velocityZ, m.accelerationX, m.accelerationY, m.accelerationZ };
            return juce::isPositiveAndBelow (fieldIndex, 6) ? values[fieldIndex] : 0.0f;
        }
        case orbitalis::ModifierType::vortex:
        {
            const float values[] = { m.vortexCenterX, m.vortexCenterZ, m.vortexRadius, m.vortexSpin, m.vortexGrip, m.vortexPull };
            return juce::isPositiveAndBelow (fieldIndex, 6) ? values[fieldIndex] : 0.0f;
        }
        case orbitalis::ModifierType::tether:
        {
            const float values[] = { m.tetherAnchorX, m.tetherAnchorY, m.tetherAnchorZ, m.tetherStiffness, m.tetherDamping };
            return juce::isPositiveAndBelow (fieldIndex, 5) ? values[fieldIndex] : 0.0f;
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

    auto& m = workingStack.modifiers[(size_t) selectedModifierIndex];
    float* target = nullptr;

    switch (m.type)
    {
        case orbitalis::ModifierType::wind:
        {
            float* fields[] = { &m.velocityX, &m.velocityY, &m.velocityZ, &m.accelerationX, &m.accelerationY, &m.accelerationZ };
            target = juce::isPositiveAndBelow (fieldIndex, 6) ? fields[fieldIndex] : nullptr;
            break;
        }
        case orbitalis::ModifierType::vortex:
        {
            float* fields[] = { &m.vortexCenterX, &m.vortexCenterZ, &m.vortexRadius, &m.vortexSpin, &m.vortexGrip, &m.vortexPull };
            target = juce::isPositiveAndBelow (fieldIndex, 6) ? fields[fieldIndex] : nullptr;
            break;
        }
        case orbitalis::ModifierType::tether:
        {
            float* fields[] = { &m.tetherAnchorX, &m.tetherAnchorY, &m.tetherAnchorZ, &m.tetherStiffness, &m.tetherDamping };
            target = juce::isPositiveAndBelow (fieldIndex, 5) ? fields[fieldIndex] : nullptr;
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
namespace
{
    enum ModifierAction { toggleEffect = 1, duplicateEffect, restoreDefaults, resetFields };
}

void Observatory::applyModifierAction (int id, int action)
{
    if (audioProcessor.getModifierStackRevision() != lastSeenRevision)
        loadStackFromProcessor();
    const int index = findModifierIndexById (id);
    if (index < 0)
        return;
    auto& modifier = workingStack.modifiers[(size_t) index];
    int selection = index;
    switch (action)
    {
        case toggleEffect: modifier.enabled = ! modifier.enabled; break;
        case duplicateEffect:
            selection = workingStack.duplicateModifier (index);
            if (selection < 0) return;
            break;
        case restoreDefaults: modifier.resetParameters(); break;
        case resetFields: audioProcessor.requestResetFieldState(); return;
        default: return;
    }
    selectedModifierIndex = selection;
    commitStack();
    updateModifierList();
    updateModifierControls();
}

void Observatory::showChoices (juce::TextButton& button, const juce::StringArray& items,
                               std::function<void(int)> callback)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&skin);
    for (int i=0; i<items.size(); ++i) menu.addItem (i+1, items[i]);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&button),
        [safe = juce::Component::SafePointer<Observatory> (this), callback] (int result)
        {
            if (safe && result > 0) callback (result-1);
        });
}

OrbitalisAudioProcessorEditor::OrbitalisAudioProcessorEditor (OrbitalisAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (1020,630,1700,1050);
    getConstrainer()->setFixedAspectRatio (1360.0 / 840);
    panel.resizePercent = [this] (int n) { setSize (1360*n/100,840*n/100); };
    int initial = 100;
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        if (display->userArea.getHeight() < 915 || display->userArea.getWidth() < 1400)
            initial = display->userArea.getHeight() < 790 ? 75 : 85;
    panel.resizePercent (initial);
}

void OrbitalisAudioProcessorEditor::resized()
{
    const float scale = std::min (getWidth()/1360.f, getHeight()/840.f);
    if (scale <= 0) return;
    panel.setTransform (juce::AffineTransform::scale (scale));
    panel.showScale (juce::roundToInt (scale*100));
}

void Observatory::updateModifierList()
{
    firstSlot=jlimit(0,jmax(0,workingStack.count-4),jlimit(selectedModifierIndex-3,selectedModifierIndex,firstSlot));
    for(auto& b:add)b.setEnabled(workingStack.canAdd());
    append.setEnabled(workingStack.count<=14);repaint();
}
void Observatory::updateModifierControls()
{
    const ScopedValueSetter<bool> guard(updatingModifierControls,true);
    force[7].binding.reset();
    for(auto& e:force)e.setVisible(false);
    if(!isPositiveAndBelow(selectedModifierIndex,workingStack.count))return;
    const auto& m=workingStack.modifiers[size_t(selectedModifierIndex)];
    const auto& spec=modifierTypeSpec(m.type);
    const int n=spec.parameterCount;
    force[6].setValue(m.energyAmount*100,dontSendNotification);
    force[7].bind(audioProcessor.fieldParameter(5+selectedModifierIndex));
    for(int i=0;i<n+2;++i)
    {
        auto& e=force[size_t(i<n?i:i+6-n)];
        if(i<n)
        {
            const auto& s=spec.parameters[i];auto label=String::fromUTF8(s.label);
            e.caption=label.upToFirstOccurrenceOf(" (",false,false);
            e.unit=" "+label.fromFirstOccurrenceOf("(",false,false).dropLastCharacters(1);
            e.setName(label);e.setRange(s.minimum,s.maximum,s.interval);
            e.setDoubleClickReturnValue(true,getModifierFieldValue(i,true));
            e.setValue(getModifierFieldValue(i),dontSendNotification);
        }
        const int w=528/(n+2);
        e.setBounds(453+w*i,696,w,121);e.setVisible(true);
    }
}

void Observatory::timerCallback()
{
    if(lastSeenRevision!=audioProcessor.getModifierStackRevision()){if(drag>=0)drag=-1;loadStackFromProcessor();}
    visual=audioProcessor.getVisualState();
    history.push_back(visual.position);
    if(history.size()>100)history.pop_front();
    const double now=Time::getMillisecondCounterHiRes()*.001;
    // Keep emission centres fixed in world space. Time is slowed 32x for display.
    while(!waves.empty()&&(now-waves.front().time)*343/32>range*3)waves.pop_front();
    if(!dome&&views[2].getToggleState()&&(waves.empty()||now-waves.back().time>range*32/343/4))
        waves.push_back({{visual.position[0],visual.position[2]},now});
    for(size_t i=0;i<16;++i)
    {
        const float v=norm(db(visual.speakerLevels[i]));
        if(v>=peaks[i]){peaks[i]=v;hold[i]=30;}
        else if(hold[i]>0)--hold[i];
        else peaks[i]=jmax(0.f,peaks[i]-.015f);
    }
    std::rotate(samples.begin(),samples.begin()+1,samples.end());
    std::rotate(envelopes.begin(),envelopes.begin()+1,envelopes.end());
    samples.back()=norm(visual.inputLevelDb);envelopes.back()=visual.energyEnvelope;
    for(auto& e:force)if(e.isVisible())
    {
        e.modulation=workingStack.modifiers[size_t(selectedModifierIndex)].enabled?visual.energyEnvelope*float(force[6].getValue()*.01):0.f;e.repaint();
    }
    knobs[13].modulation=visual.energyEnvelope;knobs[13].repaint();
    repaint(5,49,1350,502);repaint(453,622,530,43);repaint(1010,791,335,41);
}
void Observatory::paint(Graphics& g)
{
    auto& t=skin.t;
    metal(g,{0,0,1360,44},t);
    for(int x:{18,1341})
    {
        g.setColour(t.edge);g.fillEllipse(float(x-9),14,18,18);
        g.setColour(t.base);g.fillEllipse(float(x-9),13,18,18);
        g.setColour(t.cap.brighter(.3f));g.fillEllipse(float(x-7),15,14,14);
        Path hex;hex.addPolygon({float(x),22},6,4);g.setColour(rgb(0x090b0d));g.fillPath(hex);
    }
    for(int x:{161,306,582,776,925,1103})
    {
        g.setColour(t.base);g.drawVerticalLine(x,11,33);
        g.setColour(t.edge);g.drawVerticalLine(x+1,11,33);
    }
    text(g,"ORBITALIS",32,2,121,40,t.ink,22);
    well(g,{172,12,73,20},t);
    text(g,orbitalis::getOutputFormatInfo(visual.outputFormat).name,173,12,71,20,t.mod,12,true);
    metal(g,{0,44,1360,512},t);
    g.setColour(t.base);g.drawRect(4,48,1352,504,2);
    g.setColour(rgb(0x080a0e));g.fillRect(6,50,1348,500);
    g.setColour(rgb(0x363e48));g.drawVerticalLine(1093,50,550);
    drawStage(g);drawMeters(g);drawConsole(g);
}
void Observatory::drawConsole(Graphics& g)
{
    auto& t=skin.t;
    metal(g,{0,556,1360,284},t);
    for(auto box:{Rectangle<int>(6,557,436,281),Rectangle<int>(442,557,552,281),Rectangle<int>(1000,557,340,281)})
    {
        metal(g,box,t);
        g.setColour(t.base.withAlpha(.7f));g.drawHorizontalLine(588,float(box.getX()),float(box.getRight()));
        g.setColour(t.edge);g.drawHorizontalLine(589,float(box.getX()),float(box.getRight()));
    }
    g.setColour(t.accent);g.drawRect(442,557,552,281,2);
    text(g,String::fromUTF8("01   ·   ORBIT & SWARM"),20,557,230,31,t.ink,14,false,Justification::centredLeft);
    text(g,"VOICES",263,558,62,30,t.ink,11);
    well(g,{352,563,45,21},t);text(g,String(voiceCount)+"V",352,563,45,21,t.digits,13,true);
    text(g,String::fromUTF8("02   ·   UNIFIED FORCE INSPECTOR"),456,557,300,31,t.ink,14,false,Justification::centredLeft);
    text(g,String(workingStack.count).paddedLeft('0',2)+" / 16",892,557,86,31,t.ink,12,true,Justification::centredRight);
    text(g,String::fromUTF8("03   ·   ACOUSTICS & ENV"),1013,557,206,31,t.ink,14,false,Justification::centredLeft);
    well(g,{477,626,480,34},t);
    for(int i=0;i<4;++i)
    {
        int x=477+i*120,index=firstSlot+i;
        if(index>=workingStack.count){text(g,"--",x,627,120,32,t.digits.withAlpha(.22f),12,true);continue;}
        const auto& m=workingStack.modifiers[size_t(index)];
        auto colour=m.enabled?tone(m.type):rgb(0x737981);
        if(index==selectedModifierIndex)
        {
            g.setColour(colour.withAlpha(.14f));g.fillRect(x,627,119,32);
            g.setColour(colour);g.drawRect(x,627,119,32);
        }
        g.setColour(colour);g.fillEllipse(float(x+6),639,8,8);
        auto strength=audioProcessor.fieldParameter(index+5).get();
        auto label=String(index+1)+"."+String(modifierTypeSpec(m.type).shortName).toUpperCase();
        if(std::abs(strength-100)>.004f)label+=String::fromUTF8(" ×")+String(strength*.01f,2);
        text(g,label,x+17,627,82,32,colour,11.5f);
        text(g,String::fromUTF8("×"),x+99,627,20,32,t.digits,16);
    }
    if(selectedModifierIndex>=0)
    {
        const auto& m=workingStack.modifiers[size_t(selectedModifierIndex)];
        text(g,"SLOT "+String(selectedModifierIndex+1)+"   /   "+String(modifierTypeSpec(m.type).name).toUpperCase()+(m.enabled?"    ON":"    BYPASS"),456,662,240,31,t.ink,12,true,Justification::centredLeft);
        text(g,"ENVELOPE    /    STRENGTH",751,662,225,31,t.ink,11,true,Justification::centredRight);
    }
    else
    {
        text(g,"NO ACTIVE SLOTS",460,709,516,24,t.ink,15,true);
        text(g,"Add a force or choose a modifier preset",460,735,516,24,t.ink.withAlpha(.72f),13);
    }
    well(g,{1017,795,320,34},t);
    for(int j=0;j<2;++j)
    {
        Path path;
        for(size_t i=0;i<samples.size();++i)
        {
            float v=j?envelopes[i]:samples[i];
            Point pt(1022.f+float(i),826-28*v);
            if(i==0)path.startNewSubPath(pt);else path.lineTo(pt);
        }
        g.setColour(j?t.accent:t.mod);g.strokePath(path,PathStrokeType(1.3f));
    }
    float y=826-28*norm(float(knobs[13].getValue()));
    g.setColour(t.digits.withAlpha(.7f));const float dash[]{3,4};
    g.drawDashedLine({1022,y,1332,y},dash,2);
}
void Observatory::drawMeters(Graphics& g)
{
    auto& t=skin.t;
    using namespace orbitalis::acoustics;
    const auto& fmt=orbitalis::getOutputFormatInfo(visual.outputFormat);
    const auto dim=rgb(0x9aaaba);
    text(g,"DISTANCE   /   dB",1103,56,118,20,t.accent,11,true);
    text(g,"AIR   /   kHz",1222,56,120,20,t.mod,11,true);
    const auto ceiling=maximumCutoffForRate(audioProcessor.getSampleRate());
    for(int i=0;i<5;++i)
    {
        g.setColour(rgb(0x202933));g.drawVerticalLine(1116+54*i,80,163);g.drawHorizontalLine(82+20*i,1116,1332);
        text(g,String(i*10)+(i==4?"m":""),1100+i*54,164,32,16,dim,10.5f,true);
    }
    for(int j=0;j<2;++j)
    {
        Path curve;
        for(int i=0;i<=216;++i)
        {
            const float d=40.f*i/216;
            const float v=j?airCutoffTarget(d,float(knobs[12].getValue()*.01),ceiling)/ceiling:norm(distanceGainDb(d,float(knobs[11].getValue())));
            Point pt(1116.f+i,162-80*v);
            if(i)curve.lineTo(pt);else curve.startNewSubPath(pt);
        }
        g.setColour(j?t.mod:t.accent);g.strokePath(curve,PathStrokeType(1.7f));
    }
    g.setColour(Colours::white);g.drawVerticalLine(1116+roundToInt(jlimit(0.f,40.f,visual.distance)*5.4f),80,163);
    g.setColour(rgb(0x35404d));g.drawHorizontalLine(189,1094,1354);
    text(g,"OUTPUT   /   dBFS",1104,194,121,22,dim,11,true);
    text(g,"BED",1236,194,39,22,t.accent,11,true);text(g,"HEIGHT",1279,194,59,22,t.mod,11,true);
    for(int d:{0,-6,-18,-36,-60})text(g,String(d),1096,222-5*d,26,14,dim,10.5f,true);
    for(int i=0;i<16;++i)
    {
        const int x=1125+14*i;
        const orbitalis::OutputSpeaker* sp=nullptr;
        for(int n=0;n<fmt.speakerCount;++n)if(fmt.speakers[size_t(n)].channel==i)sp=&fmt.speakers[size_t(n)];
        Colour colour=sp&&sp->isHeight?t.mod:t.accent;
        float v=norm(db(visual.speakerLevels[size_t(i)]));
        for(int led=0;led<20;++led)
        {
            const bool lit=sp&&20*v>float(led);
            g.setColour(lit?(led==19?rgb(0xff6354):colour):rgb(sp?0x1b232e:0x10151b));
            g.fillRect(x,516-led*15,11,12);
        }
        if(!sp)continue;
        if(peaks[size_t(i)]>0){g.setColour(Colours::white);g.fillRect(x,527-roundToInt(peaks[size_t(i)]*298),11,2);}
        text(g,sp->label,x-7,528+(i%2)*10,25,11,colour,10,true);
    }
}

Observatory::Point Observatory::project(float x,float z,float y) const
{
    if(!dome)return {549+210*x/range,300-210*z/range};
    const float s=std::sin(yaw),c=std::cos(yaw);
    const float u=jmin(260.f,225.f/(1.415f*std::sin(pitch)+.375f*std::cos(pitch)))/range;
    return {549+u*(c*x-s*z),300+.375f*range*u*std::cos(pitch)-u*((s*x+c*z)*std::sin(pitch)+y*std::cos(pitch))};
}
Observatory::Point Observatory::handle(int i) const
{
    const auto& m=workingStack.modifiers[size_t(i)];
    switch(m.type)
    {
        case MT::wind:return project(m.velocityX,m.velocityZ);
        case MT::vortex:return project(m.vortexCenterX,m.vortexCenterZ);
        case MT::tether:return project(m.tetherAnchorX,m.tetherAnchorZ);
        case MT::random:case MT::turbulence:break;
    }
    return {-100,-100};
}
void Observatory::drawStage(Graphics& g)
{
    Graphics::ScopedSaveState save(g);g.reduceClipRegion(6,50,1087,500);
    const auto& t=skin.t;
    auto circle=[&](Point p,float r,Colour colour,float stroke=0.f)
    {
        g.setColour(colour);auto box=Rectangle<float>(2*r,2*r).withCentre(p);
        if(stroke>0)g.drawEllipse(box,stroke);else g.fillEllipse(box);
    };
    auto line=[&](Point p,Point q,Colour colour,float w=1.f){g.setColour(colour);g.drawLine({p,q},w);};
    auto polar=[](float a,float r){return Point(r*std::sin(a),r*std::cos(a));};
    const auto minor=rgb(0x10171f),major=rgb(0x1b2a37),dim=rgb(0x899ead);
    const Point origin=project(0,0);
    if(!dome)
    {
        for(int i=-25;i<=25;++i)
        {
            g.setColour(i%5?minor:major);g.drawVerticalLine(549+i*21,50,550);
            g.drawHorizontalLine(300+i*21,6,1093);
        }
        for(int i=1;i<=4;++i)circle(origin,52.5f*i,i==4?rgb(0x405263):major,1);
        for(int i=0;i<360;i+=10)
        {
            auto v=polar(degreesToRadians(float(i)),1);
            v.y=-v.y;
            line(origin+v*210.f,origin+v*(i%30?215.f:220.f),dim);
            if(i%30==0)
            {
                auto p=origin+v*235.f;
                text(g,String(i)+String::fromUTF8("°"),roundToInt(p.x)-18,roundToInt(p.y)-7,36,14,dim,11,true);
            }
        }
        if(views[2].getToggleState())
        {
            const auto now=Time::getMillisecondCounterHiRes()*.001;
            for(const auto& wave:waves)
            {
                float r=float((now-wave.time)*343/32)*210/range;
                circle(project(wave.centre.x,wave.centre.y),r,t.mod.withAlpha(jlimit(0.f,.24f,.24f-r/2500)),1);
            }
        }
        auto centre=project(float(knobs[3].getValue()),float(knobs[5].getValue()));
        float r=float(knobs[2].getValue())*210/range;
        circle(centre,r,t.accent.withAlpha(.65f),1.3f);
        line(centre.translated(-11,0),centre.translated(11,0),t.accent,2);
        line(centre.translated(0,-11),centre.translated(0,11),t.accent,2);
        g.setColour(t.accent);g.drawRect(centre.x+r-5,centre.y-5,10.f,10.f,2.f);
        for(int i=0;i<workingStack.count;++i)
        {
            auto& m=workingStack.modifiers[size_t(i)];if(!m.enabled)continue;
            auto p=handle(i);auto colour=tone(m.type);
            g.setColour(colour);
            if(m.type==MT::vortex)
            {
                Path contour,dashed;
                float radius=m.vortexRadius*210/range;
                contour.addEllipse(p.x-radius,p.y-radius,2*radius,2*radius);
                const float pattern[]{5,5};PathStrokeType(1).createDashedStroke(dashed,contour,pattern,2);
                g.fillPath(dashed);circle(p,8,colour,2);
            }
            else if(m.type==MT::wind)
            {
                if(p!=origin)g.drawArrow({origin,p},1.8f,10,13);
                circle(p,4,colour);
            }
            else if(m.type==MT::tether)g.drawRect(p.x-13,p.y-13,26.f,26.f,1.6f);
            else continue;
            text(g,String(i+1),roundToInt(p.x)+10,roundToInt(p.y)-22,16,15,colour,11,true);
        }
    }
    else
    {
        for(int i=-10;i<=10;++i)
        {
            float v=range*i/10;
            line(project(v,-range),project(v,range),i%5?major:rgb(0x35465b));
            line(project(-range,v),project(range,v),i%5?major:rgb(0x35465b));
        }
        for(float v:{-range,range})
        {
            float h=range*.75f;
            line(project(v,-range,h),project(v,range,h),dim);
            line(project(-range,v,h),project(range,v,h),dim);
            for(float z:{-range,range})line(project(v,z),project(v,z,h),rgb(0x374556));
        }
    }
    const auto& fmt=orbitalis::getOutputFormatInfo(visual.outputFormat);
    for(int i=0;i<fmt.speakerCount;++i)
    {
        const auto& sp=fmt.speakers[size_t(i)];if(sp.isLfe)continue;
        auto v=polar(degreesToRadians(sp.azimuthDegrees),range*(sp.isHeight?.66f:.9f));
        auto p=project(v.x,v.y,sp.isHeight?range*.66f:0.f);
        const auto colour=sp.isHeight?t.mod:t.accent;
        if(dome&&sp.isHeight)line(project(v.x,v.y,range*.75f),p,dim);
        float a=norm(db(visual.speakerLevels[size_t(sp.channel)]));
        for(int j=1;j<=4;++j)circle(p,6+float(j)*a*6,colour.withAlpha(.10f*a));
        circle(p,5,colour,1.4f);circle(p,3,colour.withAlpha(a));
        text(g,sp.label,roundToInt(p.x)-15,roundToInt(p.y)+6,30,13,colour,11,true);
    }
    Point last;
    for(size_t i=0;i<history.size();++i)
    {
        auto v=history[i];auto p=project(v[0],v[2],v[1]);
        if(i)line(last,p,t.accent.withAlpha(.75f*float(i)/float(history.size())),1.6f);
        last=p;
    }
    for(int i=visual.particleCount-1;i>=0;--i)
    {
        auto v=visual.particlePositions[size_t(i)];auto p=project(v[0],v[2],v[1]);auto colour=i?t.mod:t.accent;
        if(dome)
        {
            auto floorPoint=project(v[0],v[2]);line(p,floorPoint,colour.withAlpha(.45f));
            g.setColour(colour.withAlpha(.22f));g.fillEllipse(floorPoint.x-6,floorPoint.y-3,12,6);
        }
        circle(p,i?7.f:14.f,colour.withAlpha(.16f));circle(p,i?3.f:6.f,colour);
        if(!i){circle(p,2,Colours::white);text(g,"P1",roundToInt(p.x)+6,roundToInt(p.y)-19,24,14,Colours::white,12,true);}
    }
    auto v=visual.position;
    auto f=[](float n){return String(n,2);};
    String lines[]{
        "P1   X "+f(v[0])+"   Y "+f(v[1])+"   Z "+f(v[2])+" m    |    AZ "+f(visual.azimuthDegrees)+"   EL "+f(visual.elevationDegrees)+"   DIST "+f(visual.distance)+" m",
        "DOP "+String(visual.dopplerRatio,3)+"   DELAY "+f(visual.dopplerDelayMs)+" ms   |   ATT "+f(orbitalis::acoustics::distanceGainDb(visual.distance,float(knobs[11].getValue())))+" dB   AIR "+f(visual.airCutoffHz*.001f)+" kHz   ENV "+String(roundToInt(100*visual.energyEnvelope))+"%"};
    for(int i=0;i<2;++i)
    {
        g.setColour(rgb(0x080a0e).withAlpha(.87f));g.fillRect(18,60+17*i,520,17);
        auto left=lines[i].upToFirstOccurrenceOf("|",false,false);
        auto right=lines[i].fromFirstOccurrenceOf("|",false,false).trim();
        text(g,left,24,60+17*i,222,17,i?dim:t.digits,11.8f,true,Justification::centredLeft);
        text(g,"|  "+right,250,60+17*i,288,17,i?dim:t.mod,11.8f,true,Justification::centredLeft);
    }
    text(g,dome?"DOME    /    DRAG TO ROTATE":"XZ    /    FRONT +Z      RIGHT +X",24,510,280,22,dim,11,true,Justification::centredLeft);
    text(g,dome?"Y    /    ELEVATION":views[2].getToggleState()?"WAVE    343 m/s    /    1:32":"WAVE    OFF",825,510,245,22,dim,11,true,Justification::centredRight);
}

void Observatory::mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)
{
    if(Rectangle<int>(454,625,526,37).contains(e.getPosition()))
    {
        firstSlot=jlimit(0,jmax(0,workingStack.count-4),firstSlot+(w.deltaX+w.deltaY<0?1:-1));
        repaint();
    }
}
void Observatory::mouseDown(const MouseEvent& e)
{
    if(Rectangle<int>(477,626,480,34).contains(e.getPosition()))
    {
        const int i=firstSlot+(e.x-477)/120;
        if(i>=workingStack.count)return;
        const int x=(e.x-477)%120;
        auto& m=workingStack.modifiers[size_t(i)];
        if(e.mods.isPopupMenu())
        {
            PopupMenu menu;menu.setLookAndFeel(&skin);
            menu.addItem(toggleEffect,m.enabled?"Bypass":"Enable");
            menu.addItem(duplicateEffect,"Duplicate",workingStack.canAdd());
            menu.addItem(restoreDefaults,"Restore Defaults");
            menu.addItem(resetFields,"Reset All Fields");
            menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea({e.getScreenX(),e.getScreenY(),1,1}),
                [safe=Component::SafePointer<Observatory>(this),id=m.id](int action){if(safe&&action)safe->applyModifierAction(id,action);});
        }
        else if(x<18)applyModifierAction(m.id,toggleEffect);
        else if(x>=99)removeModifier(i);
        else {selectedModifierIndex=i;updateModifierControls();repaint();}
        return;
    }
    if(!Rectangle<int>(6,50,1087,500).contains(e.getPosition()))return;
    if(dome){drag=-4;oldYaw=yaw;oldPitch=pitch;return;}
    auto centre=project(float(knobs[3].getValue()),float(knobs[5].getValue()));
    const auto p=e.position;
    // Separate coincident targets by their drawn contours.
    float best=9;
    drag=-1;
    auto candidate=[&](int target,float d){if(d<best){best=d;drag=target;}};
    candidate(-2,p.getDistanceFrom(centre));
    candidate(-3,p.getDistanceFrom(centre.translated(float(knobs[2].getValue())*210/range,0)));
    for(int i=0;i<workingStack.count;++i)
    {
        auto& m=workingStack.modifiers[size_t(i)];
        if(!m.enabled||m.type==MT::random||m.type==MT::turbulence)continue;
        auto delta=p-handle(i);float d=delta.getDistanceFromOrigin();
        if(m.type==MT::tether)d=std::abs(jmax(std::abs(delta.x),std::abs(delta.y))-13);
        if(m.type==MT::vortex)d=std::abs(d-8);
        if(m.type==MT::wind)d=std::abs(d-3);
        if(i==selectedModifierIndex)d-=.1f;
        if(handle(i).getDistanceFrom(centre)>16.f && delta.getDistanceFromOrigin()<6.f)
            d=jmin(d,delta.getDistanceFromOrigin());
        candidate(i,d);
    }
    if(drag>=0){selectedModifierIndex=drag;updateModifierList();updateModifierControls();}
    if(drag==-2){param("centerX").beginChangeGesture();param("centerZ").beginChangeGesture();}
    if(drag==-3)param("radius").beginChangeGesture();
}
void Observatory::mouseDrag(const MouseEvent& e)
{
    if(drag==-1)return;
    if(drag==-4)
    {
        yaw=oldYaw+float(e.getDistanceFromDragStartX())*.009f;
        pitch=jlimit(.08f,1.25f,oldPitch-float(e.getDistanceFromDragStartY())*.007f);
    }
    const auto v=(e.position-Point(549,300))*(range/210);
    auto set=[this](const char* id,float value){auto& p=param(id);p.setValueNotifyingHost(p.convertTo0to1(value));};
    if(drag==-2){set("centerX",v.x);set("centerZ",-v.y);}
    if(drag==-3)set("radius",v.getDistanceFrom({float(knobs[3].getValue()),-float(knobs[5].getValue())}));
    if(drag>=0&&drag<workingStack.count)
    {
        auto& m=workingStack.modifiers[size_t(drag)];
        float maxValue=m.type==MT::wind?50.f:20.f;
        setModifierFieldValue(0,jlimit(-maxValue,maxValue,v.x));
        setModifierFieldValue(m.type==MT::vortex?1:2,jlimit(-maxValue,maxValue,-v.y));
        commitStack();
        for(int i:{0,1,2})force[size_t(i)].setValue(getModifierFieldValue(i),dontSendNotification);
    }
    repaint();
}
void Observatory::mouseUp(const MouseEvent&)
{
    if(drag==-2){param("centerX").endChangeGesture();param("centerZ").endChangeGesture();}
    if(drag==-3)param("radius").endChangeGesture();
    drag=-1;
}
