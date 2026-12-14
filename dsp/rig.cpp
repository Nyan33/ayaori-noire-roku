// SPDX-License-Identifier: AGPL-3.0-only
#include "rig.hpp"
#include <numbers>
#include <new>
namespace noire {
void Biquad::configure(Type kind,double rate,double freq,double q,double db) noexcept{
    double omega=2.*std::numbers::pi*std::min(.425,freq/rate);
    double c=std::cos(omega),a=std::sin(omega)/(2.*q);
    double k=std::pow(10.,db/40.);
    const double r=1./(1.+a/k);
    a1=-2.*c*r;a2=(1.-a/k)*r;
    if(kind==Peak){b0=(1.+a*k)*r;b1=a1;b2=(1.-a*k)*r;}
    else{
        const double high=kind==HighPass?1.:-1.;
        b0=b2=(1.+high*c)*.5*r;b1=-2.*high*b0;
    }
}
bool Rig::prepare(uint32_t sampleRate,const Values& p) noexcept{
    if(sampleRate<8000||sampleRate>192000)return false;
    const auto size=sampleRate*65u/100+2;
    auto buffer=std::unique_ptr<float[]>(new(std::nothrow) float[size]{});
    if(!buffer)return false;
    delay=std::move(buffer);capacity=size;rate=sampleRate;
    amp[0].configure(Biquad::HighPass,rate,78,.71);
    amp[1].configure(Biquad::Peak,rate,1460,.69,3.8);
    amp[2].configure(Biquad::HighPass,rate,32,.7);
    // Original open-backed cabinet contour. No downloaded IR or cabinet data.
    box[0].configure(Biquad::HighPass,rate,73,.78);
    box[1].configure(Biquad::Peak,rate,118,1.34,2.1);
    box[2].configure(Biquad::Peak,rate,540,.95,-3.4);
    box[3].configure(Biquad::Peak,rate,1660,1.25,2.6);
    box[4].configure(Biquad::Peak,rate,3180,1.88,2.3);
    box[5].configure(Biquad::LowPass,rate,4630,.70);
    box[6].configure(Biquad::LowPass,rate,6100,.59);
    update(p);reset();return true;
}
void Rig::update(const Values& p) noexcept{
    if(!rate)return;
    const bool active=p[Amp]!=0,speaker=p[Cab]!=0;
    if(active!=enabled){for(auto& x:amp)x.reset();valve.reset();}
    if(speaker!=cab)for(auto& x:box)x.reset();
    enabled=active;cab=speaker;
    drive=1.22*std::exp2(.063*p[Gain]);finish=2.1+.024*p[Gain];
    amp[3].configure(Biquad::Peak,rate,135,.62,(p[Bass]-50.)*.18);
    amp[4].configure(Biquad::Peak,rate,820,.66,(p[Mid]-50.)*.24);
    amp[5].configure(Biquad::Peak,rate,3400,.68,(p[Treble]-50.)*.18);
    time=std::min(capacity-1,uint32_t(std::lround(.001*rate*p[Time])));
    mix=.01f*p[Mix];
    if(mix<=0)write=filled=0;
}
void Rig::reset() noexcept{
    for(auto& x:amp)x.reset();
    for(auto& x:box)x.reset();
    valve.reset();write=filled=0; // never clear a 650 ms array in a callback
}
float Rig::run(float input) noexcept{
    double x=input;
    if(enabled){
        x=amp[1].process(amp[0].process(x));
        x=.32*valve.process(x,drive,finish);
        for(unsigned i=2;i<amp.size();++i)x=amp[i].process(x);
    }
    if(cab)for(auto& b:box)x=b.process(x);
    if(mix>0){
        auto y=filled>=time?delay[(write+capacity-time)%capacity]:0.f;
        delay[write]=float(x)+.24f*y;
        if(std::abs(delay[write])<1e-18f)delay[write]=0;
        if(++write==capacity)write=0;
        if(filled<capacity)++filled;
        x=(1.-mix)*x+mix*y;
    }
    return float(x);
}
}
