#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>

namespace orbitalis::ui
{
using namespace juce;
struct Theme
{
    const char* name;
    Colour top, bottom, edge, ink, cap, base, accent, mod, lcd, digits;
};
inline Colour rgb(unsigned x) { return Colour(0xff000000u | x); }
inline const Theme themes[] {
    {"Titanium",rgb(0x30353f),rgb(0x1f232a),rgb(0x434a57),rgb(0xe4e9ef),rgb(0x39404d),rgb(0x151920),rgb(0xf59e0b),rgb(0x38bdf8),rgb(0x0f1217),rgb(0xffffff)},
    {"Silver CNC",rgb(0xe7ebf0),rgb(0xc6ccd6),rgb(0xffffff),rgb(0x232933),rgb(0x404753),rgb(0x171a21),rgb(0x0284c7),rgb(0x38bdf8),rgb(0x10141b),rgb(0x7ddaff)},
    {"Graphite",rgb(0x19191c),rgb(0x141416),rgb(0x343438),rgb(0xd8d8d6),rgb(0x29292c),rgb(0x080809),rgb(0xf59e0b),rgb(0x10b981),rgb(0x0b0b0d),rgb(0xfcd34d)},
    {"Champagne",rgb(0xe1ddd3),rgb(0xc1bcb0),rgb(0xfffaeb),rgb(0x282420),rgb(0x38342f),rgb(0x171513),rgb(0xd97706),rgb(0xfbbf24),rgb(0x151311),rgb(0xfde68a)}
};
inline Font font(float h,bool mono=false)
{
    return Font(FontOptions(mono?"Menlo":"Helvetica Neue",h,mono?Font::plain:Font::bold));
}
inline void text(Graphics& g,String s,int x,int y,int w,int h,Colour colour,float size=12,bool mono=false,int align=Justification::centred)
{
    g.setColour(colour); g.setFont(font(size,mono));
    g.drawFittedText(s,x,y,w,h,align,1,0.65f);
}
inline void metal(Graphics& g,Rectangle<int> b,const Theme& t)
{
    g.setGradientFill(ColourGradient(t.top,0,float(b.getY()),t.bottom,0,float(b.getBottom()),false));
    g.fillRect(b);
    g.setColour(Colours::white.withAlpha(0.023f));
    for(int i=b.getY()+2;i<b.getBottom();i+=3) g.drawHorizontalLine(i,float(b.getX()),float(b.getRight()));
    g.setColour(t.edge);g.drawRect(b);
    g.setColour(Colours::black.withAlpha(.55f));g.drawHorizontalLine(b.getBottom()-1,float(b.getX()),float(b.getRight()));
}
inline void well(Graphics& g,Rectangle<int> b,const Theme& t)
{
    g.setColour(t.edge);g.fillRect(b.translated(0,1));
    g.setColour(Colours::black);g.fillRect(b);
    g.setColour(t.lcd);g.fillRect(b.reduced(1));
}
struct Encoder final : Slider
{
    String caption,unit;
    int decimals=2;
    float modulation=0;
    std::unique_ptr<SliderParameterAttachment> binding;
    Encoder()
    {
        setSliderStyle(RotaryHorizontalVerticalDrag);
        setTextBoxStyle(NoTextBox,false,0,0);
        setRotaryParameters(1.25f*MathConstants<float>::pi,2.75f*MathConstants<float>::pi,true);
        setScrollWheelEnabled(false);
    }
    void bind(RangedAudioParameter& p)
    {
        binding.reset();
        binding=std::make_unique<SliderParameterAttachment>(p,*this);
        setDoubleClickReturnValue(true,p.convertFrom0to1(p.getDefaultValue()));
        setName(p.getName(64));
    }
};
struct Skin final : LookAndFeel_V4
{
    Theme t=themes[0];
    void apply(int index)
    {
        t=themes[index];
        setColour(PopupMenu::backgroundColourId,t.lcd);
        setColour(PopupMenu::textColourId,t.digits);
        setColour(PopupMenu::highlightedBackgroundColourId,t.accent);
        setColour(PopupMenu::highlightedTextColourId,t.accent.contrasting());
    }
    void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool over,bool down) override
    {
        auto box=b.getLocalBounds();
        if(b.getProperties().contains("dot"))
        {
            const auto& swatch=themes[int(b.getProperties()["dot"])];
            auto r=box.toFloat().withSizeKeepingCentre(15,15);
            g.setColour(b.getToggleState()?t.ink:t.base);g.fillEllipse(r);
            g.setColour(swatch.top);g.fillEllipse(r.reduced(1.5f));
            g.setColour(swatch.accent);g.fillEllipse(r.reduced(over?3.f:4.f));return;
        }
        if(b.getProperties().contains("action")&&!down)
        {
            metal(g,box.reduced(1),t);
            g.setColour(t.base);g.drawRect(box);
        }
        else well(g,box,t);
        if(b.getToggleState()||over||down)
        {
            g.setColour(t.accent.withAlpha(b.getToggleState()?.95f:.28f));g.fillRect(box.reduced(2));
            g.setColour(t.accent);g.drawRect(box);
        }
    }
    void drawButtonText(Graphics& g,TextButton& b,bool,bool down) override
    {
        const bool action=b.getProperties().contains("action");
        const bool display=b.getProperties().contains("display");
        auto colour=action&&!down?t.ink:t.digits;
        if(b.getProperties().contains("tint"))colour=Colour((uint32)(int64)b.getProperties()["tint"]);
        if(b.getToggleState())colour=t.accent.contrasting();
        text(g,b.getButtonText(),1,down?1:0,b.getWidth()-2,b.getHeight(),colour.withMultipliedAlpha(b.isEnabled()?1.f:.4f),action?14.f:display?13.f:11.6f,display);
    }
    void drawRotarySlider(Graphics& g,int,int,int,int,float value,float start,float end,Slider& slider) override
    {
        auto& e=static_cast<Encoder&>(slider);
        const int w=e.getWidth(),h=e.getHeight();
        text(g,e.caption.toUpperCase(),0,0,w,15,t.ink,11.5f);
        const float x=w*.5f,y=(h-4)*.5f,r=jmin(39.f,x-3.f,(h-37)*.5f);
        auto at=[=](float a,float d){return Point<float>(x+d*std::sin(a),y-d*std::cos(a));};
        auto ring=[&](float d,float a,float b,float thickness,Colour colour)
        {
            Path p;p.addCentredArc(x,y,d,d,0,jmin(a,b),jmax(a,b),true);
            g.setColour(colour);g.strokePath(p,PathStrokeType(thickness));
        };
        const float angle=start+(end-start)*value;
        const bool bipolar=e.getMinimum()<0&&e.getMaximum()>0;
        const float zero=bipolar?start+(end-start)*float(e.valueToProportionOfLength(0)):start;
        for(int i=0;i<=20;++i)
        {
            const float a=start+(end-start)*i/20;
            g.setColour(i==10&&bipolar?t.accent:t.ink.withAlpha(i%5?.42f:.9f));
            g.drawLine({at(a,r-1),at(a,r-(i%5?3:5))},i%5?1.f:1.6f);
        }
        ring(r-8,start,end,4,rgb(0x090b0e));
        ring(r-8,zero,angle,2.4f,t.accent);
        if(e.modulation>0)ring(r, start,start+(end-start)*e.modulation,1.8f,t.mod);
        const auto cap=Rectangle<float>(0,0,2*(r-11),2*(r-11)).withCentre({x,y});
        for(int i=3;i>0;--i){g.setColour(Colours::black.withAlpha(.18f));g.fillEllipse(cap.translated(0,2).expanded(float(i)));}
        g.setGradientFill(ColourGradient(t.cap.brighter(.18f),x,cap.getY(),t.base,x,cap.getBottom(),false));
        g.fillEllipse(cap);g.setColour(Colours::black);g.drawEllipse(cap,1);
        g.setColour(Colours::white.withAlpha(.13f));g.drawEllipse(cap.reduced(1.5f),.8f);
        g.setColour(Colours::black);g.drawLine({at(angle,r-13),at(angle,(r-11)*.38f)},4);
        g.setColour(t.accent);g.drawLine({at(angle,r-13),at(angle,(r-11)*.38f)},2.3f);
        const int width=jmin(w-4,82);
        well(g,{(w-width)/2,h-20,width,19},t);
        const double readout=std::abs(e.getValue())<.5*std::pow(10.,-e.decimals)?0.:e.getValue();
        text(g,String(readout,e.decimals)+e.unit,2,h-20,w-4,19,t.digits,12.5f,true);
    }
};
}
