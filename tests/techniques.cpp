// SPDX-License-Identifier: AGPL-3.0-only
#include "events.hpp"
using namespace demo;
int main()try{
    Engine e;direct(e);
    for(int key=0;key<40;++key){
        e.reset();
        auto silence=play(e,{on(0,1,float(key)),off(111,1)},1000,53);
        check(peak(silence)==0&&active(e.meters())==0,"low command made sound");
        check(e.meters().lastSwitch==(key>=12&&key<=17?key:-1),"wrong switch address");
    }
    for(int k=0;k<6;++k){
        e.reset();
        play(e,{on(0,10,40),on(0,11,float(k+12),1),off(1,11)},480);
        auto m=e.meters();
        check(m.articulation==uint32_t(k)&&m.strings[0].articulation==uint32_t(k),"lost technique");
        check(active(m)==(k>=3?2:1),"strum started too early");
        play(e,{},1);
        m=e.meters();check(active(m)==(k>=3?3:1),"strum missed member");
        if(k>=3)check(m.strings[0].fret==0&&m.strings[1].fret==2&&m.strings[2].fret==2,"E2 power");
        check(e.parameters()[Articulation]==0,"latch changed patch");
    }
    e.reset();play(e,{on(0,1,16),on(0,2,12),on(0,3,42),set(0,Articulation,2)},500);
    auto m=e.meters();
    check(m.articulation==4&&m.warnings==2&&m.strings[0].fret==2&&m.strings[1].fret==4&&m.strings[2].fret==4,"switch tie");
    e.reset();check(e.meters().articulation==2&&e.meters().lastSwitch==-1,"stored technique");
    e.set(Articulation,0);
    e.reset();auto ring=play(e,{on(31,1,45)},32000);
    e.reset();check(ring==play(e,{on(31,1,45),on(121,2,13),off(275,2)},32000),"rearticulated held note");
    e.reset();e.set(Strum,0);
    for(int pitch=40;pitch<=88;++pitch){
        e.reset();play(e,{on(0,1,15),on(0,2,float(pitch))},4);
        auto state=e.meters();int n=pitch<=76?3:pitch<=81?2:1;
        check(active(state)==n&&state.warnings==uint32_t(n<3),"upper Power reduction");
        int j=0;
        for(int i=0;i<6;++i)if(state.strings[i].active){
            const auto fret=state.strings[i].fret;
            check(fret>=0&&fret<=24&&openMidi[i]+fret==pitch+(j==0?0:j==1?7:12),"Power pitch");
            ++j;
        }
    }
    e.reset();Score chord;for(int i=5;i>=0;--i)chord.push_back(on(0,i+1,float(openMidi[i])));
    play(e,chord,18);m=e.meters();check(active(m)==6,"six open strings");
    for(auto& s:m.strings)check(s.fret==0&&s.attack==1,"chord assignment");
    e.reset();play(e,{on(0,1,59),on(1,2,59)},64);
    check(active(e.meters())==2,"open string stolen despite valid alternative");
    e.set(Direction,1);e.set(Strum,5);e.reset();
    play(e,{on(0,1,15),on(0,2,40)},1);
    check(e.meters().strings[2].active&&e.meters().strings[2].up,"upstroke");
    play(e,{off(1,2)},780);check(e.meters().strings[0].attack==0,"released pending voice");
    e.set(Direction,2);e.reset();auto ref=play(e,riff(),192000);
    check(peak(ref)>.04f&&peak(ref)<1.f,"dry level");
    for(unsigned n:{0u,1u,53u,256u}){
        e.reset();check(ref==play(e,riff(true),192000,n),"block boundary changed score");
    }
    std::cout<<"40 low keys, 6 silent latches, 49 Power roots, overlapped voices, per-string strum and two-bar riff OK\n";
    std::cout<<"192000 stereo frames equal for reversed switch/attack order, velocity 1 vs 120, chunks 1/53/256/variable; peak "<<peak(ref)<<'\n';
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
