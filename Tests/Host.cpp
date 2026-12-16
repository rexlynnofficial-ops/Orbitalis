#include <juce_audio_processors/juce_audio_processors.h>
#include "OutputFormats.h"
#include <iostream>
#include <fstream>
#include <random>
#include <chrono>
#include <cmath>

static void check(bool ok, juce::String message)
{
    if (!ok) { std::cerr << "FAIL " << message << std::endl; std::exit(1); }
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    check(argc == 2 || argc == 3, "pass absolute VST3 path");
    std::ofstream render;
    if (argc == 3) render.open(argv[2], std::ios::binary);
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, juce::String::fromUTF8 (argv[1]));
    check(types.size() == 1, "scan");
    juce::String error;
    auto p = format.createInstanceFromDescription(*types[0], 48000, 256, error);
    check(p != nullptr, error);
    check (p->getName()=="Orbitalis", "formal product name");
    std::cout << types[0]->name << " " << types[0]->version << std::endl;
    juce::AudioProcessorParameter* mode = nullptr;
    for (auto* param : p->getParameters())
        if (param->getName(64) == "Input Mode") mode = param;
    check(mode != nullptr, "input mode");
    std::vector<juce::AudioProcessorParameter*> controls;
    for (auto* param : p->getParameters())
    {
        const auto name = param->getName (64);
        if (name.startsWith ("Slot ") || name.startsWith ("Field ") || name=="Directional Mix")
        {
            controls.push_back (param);
            param->setValueNotifyingHost (0.5f);
        }
    }
    check (controls.size()==21, "field controls");
    mode->setValueNotifyingHost(1);
    juce::MemoryBlock saved;
    p->getStateInformation(saved);
    for (auto* param : controls) param->setValueNotifyingHost (0);
    mode->setValueNotifyingHost(0);
    p->setStateInformation(saved.getData(), (int)saved.getSize());
    for (auto* param : controls)
    {
        check (std::abs (param->getValue()-0.5f)<0.001f, param->getName(64)+" restore");
        param->setValueNotifyingHost (param->getDefaultValue());
    }
    check(mode->getValue() > 0.99f, "state restore");
    std::cout << "State OK, editor supported " << p->hasEditor() << std::endl;
    check(p->hasEditor(), "editor");
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(p->createEditorIfNeeded());
        check(editor && editor->getWidth()>0 && editor->getHeight()>0, "create editor");
        std::cout << "Editor " << editor->getWidth() << " x " << editor->getHeight() << std::endl;
    }
    for (int i = 0; i < orbitalis::numOutputFormats; ++i)
    {
        auto set = orbitalis::outputChannelSetForFormat(i);
        auto layout = p->getBusesLayout();
        layout.inputBuses.getReference(0) = set;
        layout.outputBuses.getReference(0) = set;
        const auto& info = orbitalis::getOutputFormatInfo(i);
        check(p->setBusesLayout(layout), juce::String(info.name)+" layout");
        check(p->getTotalNumOutputChannels()==info.speakerCount, "output count");
        for (int m=0; m<3; ++m)
        {
            mode->setValueNotifyingHost(0.5f*m);
            const int block = m==0 ? 64 : m==1 ? 256 : 512;
            const double rate = m==0 ? 44100 : m==1 ? 48000 : 96000;
            p->setRateAndBufferSizeDetails(rate, block);
            p->prepareToPlay(rate, block);
            juce::AudioBuffer<float> b(set.size(),block);
            juce::MidiBuffer midi;
            double power=0;
            const bool preview = render.is_open() && i==0 && m==1;
            for (int n=0; n<(preview ? rate*6 : rate/4); n+=block)
            {
                b.clear();
                for (int k=0;k<block;++k)
                    b.setSample(m==0 ? 0 : 1,k,0.1f*std::sin(2764.6*(n+k)/rate));
                p->processBlock(b,midi);
                if (preview)
                    for (int k=0;k<block;++k)
                        for (int c=0;c<2;++c)
                        {
                            const auto sample = b.getSample(c,k);
                            render.write(reinterpret_cast<const char*>(&sample), sizeof(sample));
                        }
                for (int c=0;c<set.size();++c)
                    for (int k=0;k<block;++k)
                    {
                        auto v=b.getSample(c,k);
                        if (c==3 && set.size()>=6) check(v==0,"LFE");
                        power+=v*v;
                    }
            }
            check(std::isfinite(power) && power>0.001,juce::String(info.name)+" mode "+juce::String(m));
            p->releaseResources();
        }
        std::cout << info.name << " OK" << std::endl;
    }

    // The last layout is 9.1.6. Exercise the full voice budget before
    // switching to the isolated odd-count stereo test.
    for (auto* param : p->getParameters())
        if (param->getName(64) == "Particles") param->setValueNotifyingHost (1);
    check (p->getTotalNumOutputChannels()==16, "16-channel stress layout");
    p->setRateAndBufferSizeDetails (48000,256);
    p->prepareToPlay (48000,256);
    {
        juce::AudioBuffer<float> buf (16,256);
        juce::MidiBuffer events;
        std::array<double,16> energy {};
        using Clock = std::chrono::steady_clock;
        double elapsed=0;
        for (int block=0; block<1900; ++block)
        {
            buf.clear();
            for (int j=0; j<256; ++j)
            {
                buf.setSample (0,j,0.025f*std::sin (float(block*256+j)*0.035f));
                buf.setSample (1,j,0.025f*std::sin (float(block*256+j)*0.059f));
            }
            const auto begin = Clock::now();
            p->processBlock (buf,events);
            if (block>=25) elapsed += std::chrono::duration<double> (Clock::now()-begin).count();
            for (int ch=0; ch<16; ++ch)
                for (int j=0; j<256; ++j)
                {
                    const double sample = buf.getSample (ch,j);
                    energy[(size_t)ch] += sample * sample;
                }
        }
        double total = 0;
        for (auto e : energy) total += e;
        check (std::isfinite(total) && total > 0 && energy[3]==0, "16 voice audio");
        std::cout<<"16 voices 9.1.6 / 48 kHz / 256 / 10s, processBlock wall time "
                 <<elapsed<<" s, "<<elapsed*10<<"% real-time budget"<<std::endl;
    }
    p->releaseResources();
    auto stereo = p->getBusesLayout();
    stereo.inputBuses.getReference (0) = stereo.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
    check (p->setBusesLayout (stereo), "stereo split layout");
    auto set = [&] (juce::String name, float normal)
    {
        for (auto* param : p->getParameters())
            if (param->getName(64)==name)
            {
                param->setValueNotifyingHost (normal);
                check (std::abs (param->getValue()-normal)<0.001f, name+" readback");
                return;
            }
        check (false, "missing "+name);
    };
    // Hold the sources at x = +/-0.2, z = 0.35 (near the stereo speaker axes).
    // Time spread decorrelates repeated reads of each input. No level spread or motion.
    set ("Input Mode",1); set ("Particles",2.f/15);
    set ("Spread",0); set ("Orbit Spread",0); set ("Level Spread",0); set ("Time Spread",1);
    set ("Radius",0); set ("Center Z",20.35f/40); set ("Orbit Rate",0.5f);
    set ("Air",0); set ("Doppler",0); set ("Distance Gain",0);
    constexpr int blockSize=251;
    for (int test : {0,3,5,7})
    {
        const bool filtered = test == 0;
        const int count = filtered ? 3 : test;
        set ("Particles",float(count-1)/15);
        p->setRateAndBufferSizeDetails (48000,blockSize);
        p->prepareToPlay (48000,blockSize);
        juce::AudioBuffer<float> buffer (2,blockSize);
        juce::MidiBuffer events;
        std::mt19937 rng (12345);
        double power[2]{}, cross=0, samples=0;
        float last[2]{};
        for (int n=0; n<2000; ++n)
        {
            for(int j=0;j<blockSize;++j)
            {
                for(int c=0;c<2;++c)
                {
                    const float x=(rng()&1u) ? 0.1f : -0.1f;
                    buffer.setSample (c,j,filtered ? 0.5f*(x+last[c]) : x);
                    last[c]=x;
                }
                cross+=buffer.getSample(0,j)*buffer.getSample(1,j);
            }
            p->processBlock (buffer,events);
            if (n<100) continue;
            samples+=blockSize;
            for(int c=0;c<2;++c)
                for(int j=0;j<blockSize;++j)
                {
                    const double y=buffer.getSample(c,j);
                    power[c]+=y*y;
                }
        }
        const double diff=std::abs (10*std::log10(power[0]/power[1]));
        const double correlation = cross / (2000*blockSize*(filtered ? 0.005 : 0.01));
        check (std::abs (correlation)<0.01, "uncorrelated input");
        std::cout<<"Split N="<<count<<(filtered ? " filtered" : " equal RMS")<<", L/R RMS "<<std::sqrt(power[0]/samples)<<" "<<std::sqrt(power[1]/samples)
                 <<", delta "<<diff<<" dB, input correlation ~"<<correlation<<std::endl;
        check (diff<0.2, "split balance");
        p->releaseResources();
    }
}
