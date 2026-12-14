// SPDX-License-Identifier: AGPL-3.0-only
#include "engine.hpp"
#include <algorithm>
#include <limits>
#include <bit>
namespace noire {
namespace {
struct Shape {
    std::array<signed char,6> note{-1,-1,-1,-1,-1,-1};
    std::array<signed char,6> interval{};
    int played=0,stolen=0,cost=0;
};
// Chord search over six strings in pitch order (the distance constraints
// are monotone). A free playable alternate wins over a stolen open string.
// Bound: 924 leaves for six notes even if all the contacts were legal.
Shape singleNotes(std::span<const AyEvent> a,unsigned occupied) noexcept{
    Shape best{},now{};
    auto search=[&](auto&& self,int i,int first,int low,int high)->void{
        if(i==int(a.size())){
            const auto width=std::max(0,high-low);
            const int cost=now.cost+width*width*2;
            if(now.played>best.played || (now.played==best.played &&
               (now.stolen<best.stolen || (now.stolen==best.stolen&&cost<best.cost)))){
                best=now;best.cost=cost;
            }
            return;
        }
        if(now.played+std::min(6-first,int(a.size())-i)<best.played)return;
        const int pitch=int(std::lround(a[i].value));
        for(int s=first;s<6;++s)if(fits(s,pitch)){
            int fret=pitch-openMidi[s],steal=(occupied>>s)&1u;
            now.note[s]=static_cast<signed char>(i);now.cost+=fret;now.stolen+=steal;++now.played;
            self(self,i+1,s+1,fret?std::min(low,fret):low,std::max(high,fret));
            now.note[s]=-1;now.cost-=fret;now.stolen-=steal;--now.played;
        }
        self(self,i+1,first,low,high);
    };
    search(search,0,0,24,0);
    return best;
}
Shape powerNotes(std::span<const AyEvent> a,unsigned occupied) noexcept{
    Shape result;unsigned used=0;
    constexpr int steps[]{0,7,12};
    for(size_t i=0;i<a.size();++i){
        int root=int(std::lround(a[i].value));
        int start=-1,width=0;
        for(int n=3;n>=1&&start<0;--n){
            int best=std::numeric_limits<int>::max();
            for(int s=0;s+n<=6;++s){
                unsigned mask=((1u<<n)-1)<<s;
                if(mask&used)continue;
                int score=100*std::popcount(mask&occupied);
                bool legal=true;
                for(int j=0;j<n;++j){
                    if(!fits(s+j,root+steps[j])){legal=false;break;}
                    score+=root+steps[j]-openMidi[s+j];
                }
                if(legal&&score<best){start=s;best=score;width=n;}
            }
        }
        for(int j=0;j<width;++j){
            result.note[start+j]=static_cast<signed char>(i);
            result.interval[start+j]=static_cast<signed char>(steps[j]);
            ++result.played;
            used|=1u<<(start+j);
        }
    }
    return result;
}
}
bool Engine::prepare(uint32_t sr) noexcept{
    if(sr<8000||sr>192000||!rig.prepare(sr,p))return false;
    rate=sr;edgeLoss=std::exp(-1.f/(.00125f*rate));
    controls();reset();return true;
}
void Engine::controls() noexcept{
    gain=p[Output]<=-60?0.f:std::pow(10.f,p[Output]*.05f);
}
void Engine::reset() noexcept{
    rig.reset();
    for(auto& s:strings){
        s.voice.stop();s.lane=0;s.id=0;s.serial=0;s.next.id=0;s.last=s.edge=0;
    }
    lastSwitch=-1;technique=int(p[Articulation]);alternate=false;reduced=false;conflict=false;peak=0;
}
bool Engine::set(uint32_t i,float value) noexcept{
    if(!valid(i,value))return false;
    p[i]=value;
    if(i==Output)controls();
    if(i>=Amp)rig.update(p);
    if(i==Tone)for(auto& s:strings)if(s.voice.active())s.voice.tone(value);
    if(i==Articulation){technique=int(value);lastSwitch=-1;conflict=false;}
    return true;
}
Meters Engine::meters() const noexcept{
    Meters m;
    for(int i=0;i<6;++i)m.strings[i]=strings[i].voice.meter(strings[i].serial);
    m.articulation=uint32_t(technique);m.lastSwitch=lastSwitch;m.warnings=(reduced?1u:0u)|(conflict?2u:0u);m.outputPeak=peak;
    return m;
}
void Engine::strike(int i) noexcept{
    auto& s=strings[i];auto& next=s.next;
    s.id=next.id;s.lane=next.lane;s.offset=next.offset;
    s.edge=s.last;
    if(!++s.serial)++s.serial;
    s.voice.start(i,next.pitch,next.velocity,next.up,next.technique,s.serial,rate,next.settings);
    s.voice.tone(p[Tone]);
    if(next.glideTime)s.voice.glide(next.glideTo,next.glideTime);
    next.id=0;
}
void Engine::chord(std::span<const AyEvent> notes) noexcept{
    if(notes.empty())return;
    unsigned busy=0;
    for(int i=0;i<6;++i)if(strings[i].busy())busy|=1u<<i;
    if(p[Legato]!=0 && notes.size()==1 && technique==0 && std::popcount(busy)==1){
        const auto& n=notes[0];const int i=std::countr_zero(busy);
        auto& s=strings[i];
        auto m=s.voice.meter(s.serial);
        if(s.voice.held() && !s.next.id && s.lane==n.lane && m.articulation==0 &&
           fits(i,int(std::lround(n.value))) && std::abs(n.value-m.midi)<=4.f && std::abs(n.value-m.midi)>.001f){
            s.id=n.id;s.voice.legato(n.value,std::max(1u,rate/125));return;
        }
    }
    const bool power=technique>=3;
    auto shape=power?powerNotes(notes,busy):singleNotes(notes,busy);
    if(!shape.played)return;
    reduced=power&&shape.played<int(notes.size())*3;
    bool up=p[Direction]==1||(p[Direction]==2&&alternate);
    if(p[Direction]==2)alternate=!alternate;
    int first=-1;
    for(int j=0;j<6;++j){
        int i=up?5-j:j;
        if(shape.note[i]<0)continue;
        if(first<0)first=i;
        const auto& n=notes[shape.note[i]];
        const auto wait=uint32_t(std::lround(std::abs(i-first)*rate*.001*p[Strum]));
        float interval=float(shape.interval[i]);
        strings[i].next={n.id,n.lane,wait,n.value+interval,interval,n.velocity,technique,up,p,0.f,0};
        if(!wait)strike(i);
    }
}
void Engine::batch(std::span<const AyEvent> events) noexcept{
    // An input buffer may order audible notes before silent switches.
    // Resolve the latter once for this *sample*; never edit a held attack.
    for(const auto& e:events)if(e.kind==AY_PANIC)reset();
    for(const auto& e:events)if(e.kind==AY_OFF){
        for(auto& s:strings){
            if(e.id==s.id&&e.lane==s.lane)s.voice.release();
            if(e.id==s.next.id&&e.lane==s.next.lane)s.next.id=0;
        }
    }
    int pick=-1;bool tie=false;
    std::array<AyEvent,6> on{};
    size_t count=0;
    auto earlier=[](const AyEvent& a,const AyEvent& b){
        return a.value!=b.value ? a.value<b.value : a.lane!=b.lane ? a.lane<b.lane : a.id<b.id;
    };
    for(const auto& e:events){
        if(e.kind==AY_PARAMETER){set(e.id-firstID,e.value);continue;}
        if(e.kind!=AY_ON)continue;
        if(isSwitch(e.value)){
            tie|=pick>=0&&pick!=int(e.value);
            pick=std::max(pick,int(e.value));continue;
        }
        if(!playable(e.value))continue;
        // Six physical strings: retain lowest six roots deterministically.
        size_t pos=count;
        while(pos && earlier(e,on[pos-1])){
            if(pos<on.size())on[pos]=on[pos-1];
            --pos;
        }
        if(pos<on.size()){on[pos]=e;count=std::min(on.size(),count+1);}
    }
    if(pick>=0){conflict=tie;lastSwitch=pick;technique=pick-int(switchRoot);}
    chord({on.data(),count});
    for(const auto& e:events)if(e.kind==AY_GLIDE){
        for(auto& s:strings){
            if(e.id==s.id&&e.lane==s.lane)s.voice.glide(e.value+s.offset,e.duration);
            if(e.id==s.next.id&&e.lane==s.next.lane){
                s.next.glideTo=e.value+s.next.offset;s.next.glideTime=e.duration;
            }
        }
    }
}
void Engine::render(float* out,uint32_t frames) noexcept{
    for(uint32_t k=0;k<frames;++k){
        float sum=0;
        for(int i=0;i<6;++i){
            auto& s=strings[i];
            if(s.next.id){
                if(!s.next.wait)strike(i);
                else --s.next.wait;
            }
            if(!s.voice.active() && !s.edge){s.last=0;continue;}
            s.last=s.voice.sample(p[Pickup])+s.edge;
            s.edge*=edgeLoss;
            if(std::abs(s.edge)<1e-8f)s.edge=0;
            sum+=s.last;
        }
        auto x=std::clamp(rig.run(sum)*gain,-1.f,1.f);
        out[k*2]=out[k*2+1]=x;
        peak=std::max(std::abs(x),peak*(1.f-20.f/rate));
        if(peak<1e-7f)peak=0;
    }
}
void Engine::process(float* out,uint32_t frames,std::span<const AyEvent> events) noexcept{
    uint32_t k=0;
    while(!events.empty()){
        auto frame=events.front().frame;
        if(frame>k)render(out+2*k,frame-k);
        size_t n=1;
        while(n<events.size()&&events[n].frame==frame)++n;
        batch(events.first(n));events=events.subspan(n);k=frame;
    }
    if(k<frames)render(out+2*k,frames-k);
}
}
