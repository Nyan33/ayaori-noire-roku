// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "dsp/engine.hpp"
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <iostream>
namespace demo {
using namespace noire;
inline void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline AyEvent on(uint32_t frame,uint32_t id,float midi,int v=112,uint32_t lane=0){
    return {frame,AY_ON,lane,id,0,midi,v/127.f,0};
}
inline AyEvent off(uint32_t frame,uint32_t id,uint32_t lane=0){return {frame,AY_OFF,lane,id,0,0,0,0};}
inline AyEvent glide(uint32_t f,uint32_t id,float to,uint32_t duration,uint32_t lane=0){
    return {f,AY_GLIDE,lane,id,duration,to,0,0};
}
inline AyEvent set(uint32_t f,Control index,float v){return {f,AY_PARAMETER,AY_GLOBAL,firstID+index,0,v,0,0};}
inline AyEvent panic(uint32_t f){return {f,AY_PANIC,AY_GLOBAL,0,0,0,0,0};}
using Score=std::vector<AyEvent>;
inline void order(Score& score){
    std::stable_sort(score.begin(),score.end(),[](auto a,auto b){return a.frame<b.frame;});
}
inline Score riff(bool reversed=false){
    Score score;
    unsigned id=0;
    auto hit=[&](uint32_t t,int key,int pitch,int v,uint32_t gate){
        auto technique=[&]{
            if(key<0)return;
            score.push_back(on(t*25,++id,float(key),reversed?1:120));
            score.push_back(off((t+240)*25,id));
        };
        if(!reversed)technique();
        if(pitch>=0){
            score.push_back(on(t*25,++id,float(pitch),v));
            if(pitch==74){
                score.push_back(glide(5760*25,id,76,480*25));
                score.push_back(glide(6720*25,id,74,240*25));
            }
            score.push_back(off((t+gate)*25,id));
        }
        if(reversed)technique();
    };
    hit(0,13,40,108,240);hit(480,-1,40,82,240);hit(960,12,43,110,480);
    hit(1440,13,40,113,240);hit(1920,16,40,118,480);hit(2400,-1,40,99,240);
    hit(2880,15,43,110,720);hit(3840,17,45,112,720);hit(4560,14,45,100,720);
    hit(5280,12,74,112,1920);hit(5280,-1,59,79,1920);
    hit(6240,13,-1,0,240);hit(7200,-1,40,111,240);
    order(score);return score;
}
template<class Render>
inline std::vector<float> play(const Score& score,unsigned frames,unsigned chunk,Render render){
    std::vector<float> out(2*frames);
    size_t cursor=0;
    for(unsigned start=0;start<frames;){
        unsigned n=std::min(chunk?chunk:(start*31u+49u)%256u+1u,frames-start);
        std::array<AyEvent,256> events;size_t count=0;
        while(cursor<score.size()&&score[cursor].frame<start+n){
            check(count<events.size(),"too many events");
            auto e=score[cursor++];check(e.frame>=start,"unsorted events");e.frame-=start;events[count++]=e;
        }
        render(start,out.data()+2*start,n,std::span<const AyEvent>{events.data(),count});
        start+=n;
    }
    return out;
}
inline std::vector<float> play(Engine& device,const Score& score,unsigned frames,unsigned chunk=256){
    return play(score,frames,chunk,[&](auto,float* out,auto n,auto events){device.process(out,n,events);});
}
inline int active(Meters m){
    int n=0;for(auto& s:m.strings)n+=s.active;return n;
}
inline float peak(const std::vector<float>& audio){
    float p=0;for(auto sample:audio){check(std::isfinite(sample),"non-finite sample");p=std::max(p,std::abs(sample));}
    return p;
}
inline void direct(Engine& e){
    check(e.prepare(48000),"rate");e.set(Amp,0);e.set(Cab,0);e.set(Mix,0);
}
}
