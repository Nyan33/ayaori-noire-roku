// SPDX-License-Identifier: AGPL-3.0-only
#include "events.hpp"
#include <numbers>
#include <complex>
using namespace demo;
double measure(const std::vector<float>& audio,double key){
    constexpr int width=4000;
    auto bin=[&](int pos){
        auto step=std::polar(1.,-2.*std::numbers::pi*hz(key)/48000.);
        auto phase=std::pow(step,pos);
        std::complex<double> sum{};
        for(int i=0;i<width;++i){
            double win=.5-.5*std::cos(2.*std::numbers::pi*i/width);
            sum+=phase*(win*audio[2*(pos+i)]);phase*=step;
        }
        check(std::abs(sum)>1,"missing fundamental");return sum;
    };
    double freq=hz(key)+std::arg(bin(5200)/bin(1200))*48000./(2.*std::numbers::pi*width);
    check(std::abs(std::log2(freq/hz(key))*1200.)<2.,"PCM pitch mismatch");
    return freq;
}
int main()try{
    Engine e;direct(e);e.set(Strum,0);
    auto before=play(e,{on(0,7,74,112,0),on(0,7,59,80,1)},10000);
    auto m=e.meters();
    check(m.strings[5].fret==10&&m.strings[4].fret==0,"D5+B3 assignment");
    std::cout<<"S1/10 + S2/0: "<<measure(before,74)<<" / "<<measure(before,59)<<" Hz; ";
    play(e,{glide(0,7,76,12000)},6000);
    m=e.meters();
    check(std::abs(m.strings[5].bend-1)<.00001 && m.strings[5].fret==10 && m.strings[4].bend==0,"glide midpoint");
    play(e,{},6000);
    auto after=play(e,{},9800);
    m=e.meters();
    check(m.strings[5].fret==10 && m.strings[5].attack==1 && m.strings[5].bend==2,"bend moved contact");
    std::cout<<"+2 st: "<<measure(after,76)<<" / "<<measure(after,59)<<" Hz; ";
    play(e,{glide(0,7,74,6000)},6000);
    auto back=play(e,{},9800);
    m=e.meters();check(m.strings[5].attack==1 && m.strings[5].bend==0,"bend return");
    std::cout<<"return: "<<measure(back,74)<<" / "<<measure(back,59)<<" Hz\n";
    play(e,{off(0,7,1)},15000);
    check(!e.meters().strings[4].active && e.meters().strings[5].active,"cross-lane release");
    e.reset();e.set(Legato,1);
    play(e,{on(10,1,40),on(41,2,43),off(42,1)},15000,47);
    m=e.meters();
    check(active(m)==1 && m.strings[0].legato && m.strings[0].midi==43 &&
        m.strings[0].fret==3 && m.strings[0].attack==1,"overlap not hammered");
    play(e,{on(0,3,44),on(0,4,50)},50);
    m=e.meters();
    check(active(m)==2&&!m.strings[0].legato && m.strings[0].attack==2,"chord legato");
    e.reset();e.set(Legato,0);
    play(e,{on(1,1,40),off(3,1),on(3,2,41),off(64,1)},16000);
    check(e.meters().strings[0].attack==2 && e.meters().strings[0].active,"stale gate");
    e.reset();play(e,{on(1,2,40),on(1,3,15),glide(3,2,42,12)},16);
    m=e.meters();
    for(int i=0;i<3;++i)check(m.strings[i].bend==2 && m.strings[i].attack==1,"chord bend");
    auto end=play(e,{panic(8)},256);
    check(active(e.meters())==0 && std::all_of(end.begin()+16,end.end(),[](float f){return f==0;}),"panic gate");
    std::cout<<"Per-lane note ID isolation, stale Note Off, legato, same-frame reattack, Power bends and panic OK\n";
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
