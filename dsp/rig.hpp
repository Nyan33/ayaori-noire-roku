// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "controls.hpp"
#include <algorithm>
#include <array>
#include <memory>

namespace noire {
// f(x) = x / sqrt(1+x*x). Difference of its antiderivative, rationalised
// to stay well-conditioned when adjacent inputs are identical.
class Stage {
    double previous=0,norm=1,center=0,offset=0;
public:
    explicit Stage(double bias=0) noexcept:center(bias){reset();}
    void reset() noexcept{
        previous=center;norm=std::sqrt(1.+center*center);offset=center/norm;
    }
    double process(double input) noexcept{
        auto x=input+center;
        auto r=std::sqrt(1.+x*x);
        auto y=(x+previous)/(r+norm)-offset;
        previous=x;norm=r;return y;
    }
    static double transfer(double input,double bias) noexcept{
        auto x=input+bias;
        return x/std::sqrt(1.+x*x)-bias/std::sqrt(1.+bias*bias);
    }
};
class Preamp {
    Stage first{.118},second{-.067};
    double previous=0;
    std::array<double,5> taps{};
public:
    void reset() noexcept{first.reset();second.reset();taps={};previous=0;}
    double process(double x,double drive,double finish) noexcept{
        auto half=[&](double v){
            auto y=second.process(first.process(v*drive)*finish);
            taps={y,taps[0],taps[1],taps[2],taps[3]};
        };
        half(.5*(x+previous));half(x);previous=x;
        return .0625*(taps[0]+taps[4])+ .25*(taps[1]+taps[3])+.375*taps[2];
    }
    static double naive(double x,double drive,double finish) noexcept{
        return Stage::transfer(Stage::transfer(x*drive,.118)*finish,-.067);
    }
};
class Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0,x=0,y=0;
public:
    enum Type{HighPass,LowPass,Peak};
    void configure(Type kind,double rate,double freq,double q,double db=0) noexcept;
    void reset() noexcept{x=y=0;}
    double process(double input) noexcept{
        const double v=b0*input+x;
        x=b1*input-a1*v+y;y=b2*input-a2*v;
        if(std::abs(x)+std::abs(y)<1e-25)x=y=0;
        return v;
    }
};
class Rig {
    std::array<Biquad,6> amp{};
    std::array<Biquad,7> box{};
    Preamp valve;
    double drive=1,finish=1;
    std::unique_ptr<float[]> delay;
    uint32_t rate=0,capacity=0,write=0,filled=0,time=0;
    float mix=0;
    bool enabled=false,cab=false;
public:
    bool prepare(uint32_t sampleRate,const Values& settings) noexcept;
    void update(const Values& settings) noexcept;
    void reset() noexcept;
    float run(float input) noexcept;
};
}
