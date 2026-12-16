#include "MotionEngine.h"
#include "AcousticProcessor.h"
#include <cmath>
#include <iostream>
#include <cstdlib>

using namespace orbitalis;

static void require(bool pass, const char* message)
{
    if (!pass) { std::cerr << message << '\n'; std::exit(1); }
}

int main()
{
    AcousticProcessor audio;
    double previousDb = 0;
    for (int hz : {100, 250, 500, 1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000,
                   10000, 11000, 12000, 13000, 14000, 15000, 16000, 18000, 20000})
    {
        audio.prepare (48000);
        double in = 0, out = 0;
        for (int i=0; i<24000; ++i)
        {
            if (i%16 == 0) audio.beginRamp (0,30,0,0,0,0.5f,16);
            const auto x = float (std::sin (6.283185307179586 * hz * i / 48000.));
            audio.push (x,0,InputMode::mono);
            const float y = audio.read (0);
            if (i>=4800) { in += x*x; out += y*y; }
        }
        const double db = 10 * std::log10 (out/in);
        require (std::isfinite (db) && db <= previousDb + 0.001, "monotone Air response");
        if (hz <= 1000) require (db > -0.15, "Air passband");
        if (hz == 15000) require (db < -8, "Air 50% at 30 m");
        if (hz==100 || hz==1000 || hz==15000)
            std::cout << "Air 50%, 30 m, " << hz << " Hz: " << db << " dB\n";
        previousDb = db;
    }
    for (double rate : {44100.,48000.,96000.})
    {
        audio.prepare(rate);
        for (int i=0;i<12000;++i)
        {
            audio.push(1,-1,InputMode::split);
            const float d=3.f+float(i*10/rate);
            audio.process(0,d,1,0,0,0);
            audio.process(1,8-d,1,0,0,0);
            if (i==0) require(std::abs(audio.meter(0).delay-3*rate/343)<1e-6,"physical delay");
            if (i>0) require(audio.meter(0).ratio<1 && audio.meter(1).ratio>1,"pitch direction");
        }
        require(std::abs(audio.meter(0).ratio-(1-10./343))<0.0001,"read rate");
    }
    audio.prepare(48000);
    audio.push(1,0,InputMode::mono);
    audio.process(0,0,1,0,0,0);
    audio.process(0,150,2,0,0,0);
    require(audio.meter(0).ratio>0 && audio.meter(0).ratio<1,"large delay jump");
    audio.prepare(48000);
    auto read=[&](int i){return audio.process(i,0,0,0,0,0);};
    audio.push(1,-1,InputMode::split);
    require(read(0)==1 && read(1)==-1,"split isolation");
    for (int channels : {1, 2, 6, 12, 16})
    {
        const auto mono = effectiveInputMode (0, channels);
        const auto sum = effectiveInputMode (1, channels);
        const auto split = effectiveInputMode (2, channels);
        audio.push (1, 0, mono);
        require (read(0)==1 && read(1)==1, "channel one unity");
        require (audio.push (0, 1, mono)==0 && read(0)==0, "ignore channel two");
        audio.push (1, 1, sum);
        require (read(0)==1 && read(1)==1, "coherent unity");
        audio.push (0, 1, sum);
        require (read(0)==(channels==1 ? 0.f : 0.5f), "sum right only");
        audio.push (1, -1, sum);
        require (read(0)==(channels==1 ? 1.f : 0.f), "anti-phase sum");
        audio.push (1, -1, split);
        require (read(0)==1 && read(1)==(channels==1 ? 1.f : -1.f), "split fallback");
    }
    audio.prepare(48000);
    for(int i=0;i<=5;++i)
    {
        audio.push(float(i*i*i),0,InputMode::mono);
        float y=audio.process(0,0,0,1.5f,0,0);
        if(i==5) require(std::abs(y-42.875f)<1e-5,"cubic interpolation");
    }
    // Verify Linear and 6-tap High Doppler interpolation modes
    audio.prepare(48000);
    audio.setInterpolationQuality(DopplerQuality::linear);
    for(int i=0;i<=4;++i)
    {
        audio.push(float(i*2),0,InputMode::mono);
        float y=audio.process(0,0,0,1.5f,0,0);
        if(i==4) require(std::abs(y-5.0f)<1e-5,"linear interpolation");
    }
    audio.prepare(48000);
    audio.setInterpolationQuality(DopplerQuality::high);
    for(int i=0;i<=8;++i)
    {
        audio.push(float(i*i*i),0,InputMode::mono);
        float y=audio.process(0,0,0,2.5f,0,0);
        if(i==8) require(std::abs(y-166.375f)<1e-4,"high 6-tap interpolation");
    }
    audio.setInterpolationQuality(DopplerQuality::cubic);
    MotionEngine motion;
    motion.prepare(48000);
    motion.updateVoiceOffsets(16,0,0,0,0,false);
    MotionStack stack;
    stack.count=1;
    auto& wind=stack.modifiers[0];
    wind.id=1;
    wind.velocityX=10;
    motion.applyModifierStackSnapshot(stack);
    auto step=[&](bool frozen){return motion.tick(0,{},1,1,frozen);};
    auto pos=step(false).position;
    require(pos[0]>0 && step(true).position==pos,"freeze wind");
    float previous = pos[0];
    for (int i=0; i<500; ++i)
    {
        const float next = step(false).position[0];
        require (next > previous, "wind displacement must accumulate");
        previous = next;
    }
    motion.resetFieldState();
    require (step(false).position==pos, "reset returns to one wind step");
    motion.prepare (96000);
    motion.applyModifierStackSnapshot (stack);
    motion.finishBlock();
    motion.updateVoiceOffsets (16,0,0,0,0,false);
    require (step(false).position[0]==pos[0]*0.5f, "wind after sample rate change");
    wind.enabled=false;
    motion.applyModifierStackSnapshot(stack);
    require(step(false).position[0]==0,"disabled field");
    motion.updateVoiceOffsets(16,5,1,80,12,false);
    auto first=step(false);
    for(int i=0;i<10000;++i) step(false);
    auto settled=step(false);
    require(first.timeOffsetSamples>0 && first.timeOffsetSamples<0.01f*settled.timeOffsetSamples
        && std::abs(first.levelGain-1)<0.01f*std::abs(settled.levelGain-1)
        && std::abs(first.position[0])<0.01f*std::abs(settled.position[0]),"spread smoothing");
}
