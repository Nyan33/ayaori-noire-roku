// SPDX-License-Identifier: AGPL-3.0-only
#include "dsp/string.hpp"
#include <iostream>
#include <vector>
#include <numbers>
#include <complex>
#include <cmath>
#include <fstream>
using namespace noire;
static double rms(const std::vector<float>& audio,int a,int b){
    double energy=0;
    for(int i=a;i<b;++i)energy+=audio[i]*audio[i];
    return std::sqrt(energy/(b-a));
}
static std::complex<double> detect(const std::vector<float>& signal,int rate,double f,int start,int width){
    std::complex<double> bin{};
    const auto step=std::polar(1.,-2.*std::numbers::pi*f/rate);
    auto phase=std::pow(step,start);
    for(int i=0;i<width;++i){
        double win=.5-.5*std::cos(2.*std::numbers::pi*i/width);
        bin+=phase*(signal[start+i]*win);phase*=step;
    }
    return bin*(4./width);
}
int main(int argc,char** argv){
    auto p=defaults();p[Amp]=p[Cab]=0;
    StringVoice voice;
    for(int rate:{8000,44100,48000,96000}){
        double worst=0,weak=1,maxPeak=0;
        std::vector<float> signal(rate*32/100);
        for(int i=0;i<6;++i)for(int fret=0;fret<=24;++fret){
            const auto pitch=openMidi[i]+fret;
            voice.start(i,float(pitch),.87f,false,0,1,rate,p);
            for(auto& q:signal){
                q=voice.sample(p[Pickup]);
                if(!std::isfinite(q))return 1;
                maxPeak=std::max(maxPeak,double(std::abs(q)));
            }
            auto f=hz(pitch);
            auto first=detect(signal,rate,f,rate*5/100,rate*12/100);
            auto second=detect(signal,rate,f,rate*17/100,rate*12/100);
            auto measured=f+std::arg(second/first)/(.12*2.*std::numbers::pi);
            double cents=1200*std::log2(measured/f);
            weak=std::min(weak,std::abs(second));worst=std::max(worst,std::abs(cents));
            if(voice.meter(1).fret!=fret || std::abs(cents)>5 || std::abs(first)<.0008)return 2;
        }
        std::cout<<rate<<" Hz: 150 frets, max "<<worst<<" cents, weakest fundamental "<<weak<<", peak "<<maxPeak<<'\n';
    }
    constexpr int rate=48000;
    std::vector<float> signal(rate);
    for(int type:{0,1,2})for(int strength:{32,80,120}){
        voice.start(0,40,strength/127.f,false,type,1,rate,p);
        for(float& q:signal)q=voice.sample(p[Pickup]);
        auto attack=rms(signal,0,3840),body=rms(signal,14400,19200);
        std::cout<<techniques[type]<<' '<<strength<<" attack "<<attack<<", body "<<body<<'\n';
        if(attack<.001 || (type==0&&body<attack*.25) || (type==1&&body>attack*.08) || (type==2&&body>1e-5))return 3;
    }
    if(argc==2){
        std::ofstream out(argv[1],std::ios::binary);
        p[Pickup]=0;
        for(int string:{0,1,5})for(int index=0;index<3;++index){
            voice.start(string,float(openMidi[string]),index==2?.48f:.91f,index==1,0,index+1,rate,p);
            for(float& q:signal)q=voice.sample(p[Pickup]);
            out.write(reinterpret_cast<const char*>(signal.data()),std::streamsize(4*signal.size()));
        }
        if(!out)return 4;
    }
}
