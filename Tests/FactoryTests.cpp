#include "PluginProcessor.h"
#include <iostream>
#include <cmath>

static void require(bool ok, const char* what)
{
    if (!ok) { std::cerr << "FAIL " << what << std::endl; std::exit(1); }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    OrbitalisAudioProcessor p;
    juce::MidiBuffer midi;
    p.setPlayConfigDetails(2,2,48000,256);
    p.prepareToPlay(48000,256);
    juce::AudioBuffer<float> b(2,256);
    const int counts[]{1,1,16,4,1,10};
    for(int n : {5,4,3,2,1,0})
    {
        p.loadFactory(n);
        const int fields = n<2 ? 0 : 2;
        require(p.getModifierStack().count==fields,"stack");
        double energy=0;
        for(int k=0;k<400;++k)
        {
            if(k>=200)
                for(int j=0;j<21;++j)
                    p.fieldParameter(j).setValueNotifyingHost(float((k+j*7)%100)/99.f);
            for(int i=0;i<256;++i)
                for(int c=0;c<2;++c)
                    b.setSample(c,i,0.1f*std::sin((256*k+i)*(c?0.17f:0.08f)));
            p.processBlock(b,midi);
            for(int c=0;c<2;++c)
                for(int i=0;i<256;++i)
                {
                    const float x=b.getSample(c,i);
                    require(std::isfinite(x),"finite output");
                    if(k>250) energy+=x*x;
                }
        }
        std::cout<<p.factoryNames()[n]<<" particles="<<p.getVisualState().particleCount<<" fields="<<fields<<" RMS="<<std::sqrt(energy/(149*512))<<std::endl;
        require(energy>0.0001 && p.getVisualState().particleCount==counts[n],"render");
        juce::MemoryBlock state;
        p.getStateInformation(state);
        OrbitalisAudioProcessor q;
        q.setStateInformation(state.getData(),int(state.getSize()));
        q.prepareToPlay(96000,128);
        require(q.getModifierStack().count==fields,"restore stack");
        for(int j=0;j<21;++j)
            require(std::abs(p.fieldParameter(j).get()-q.fieldParameter(j).get())<0.0001f,"restore automation");
        q.releaseResources();
    }
    p.releaseResources();
    std::cout<<"PASS"<<std::endl;
}
