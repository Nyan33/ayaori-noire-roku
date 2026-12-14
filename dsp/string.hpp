// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "controls.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace noire {
// A pickup observes the same freely evolving string at two positions.
// No recorded input, look-up waveforms or heap allocation in this layer.
class StringVoice {
    static constexpr int maxModes=80;
    struct Mode {
        double x=0,y=0,c=0,s=0,ratio=0,loss=0;
        double bridge=0,neck=0,band=0;
    };
    std::array<Mode,maxModes> modes{};
    int count=0,index=0,fret=0,kind=0;
    float velocity=0,origin=0;
    double midi=0,step=0,goal=0,rate=48000;
    uint32_t remaining=0,tick=0,seed=1;
    double body=0,bodyGain=0,fade=0,releaseGain=0;
    double contact=0,pickLoss=0,oldNoise=0,hiss=0,filter=0,previous=0;
    double loudness=0,attack=0,attackRise=0,envelope=0,tonePole=0;
    bool running=false,lifted=false,up=false,hammer=false;
    void tune() noexcept;
    double random() noexcept;
public:
    void start(int string,float pitch,float force,bool upward,int technique,uint32_t serial,
               uint32_t sampleRate,const Values& settings) noexcept;
    void legato(float pitch,uint32_t duration) noexcept;
    void glide(float pitch,uint32_t duration) noexcept;
    void release() noexcept { lifted=true; }
    void stop() noexcept {running=false; fade=0; envelope=0;}
    void tone(float percent) noexcept;
    float sample(float pickup) noexcept;
    bool active() const noexcept {return running;}
    bool held() const noexcept {return running&&!lifted;}
    Reading meter(uint32_t serial) const noexcept;
};
inline double hz(double midi) noexcept{return 440.*std::exp2((midi-69.)/12.);}
}
