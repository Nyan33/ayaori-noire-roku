// SPDX-License-Identifier: AGPL-3.0-only
#include "events.hpp"
#include <numbers>
#include <complex>
#include <fstream>
using namespace demo;
int main(int argc,char** argv)try{
    // At 1251 cycles/8192 samples, order four and up fold back.
    // Compare alias-only bins relative to the fundamental, not total energy.
    constexpr int n=8192,k=1251,N=16;
    constexpr double twoPi=2*std::numbers::pi;
    Preamp amp;
    std::array<std::complex<double>,14> raw{},smooth{},high{};
    for(int i=-256;i<n;++i){
        double t=twoPi*k*i/n;
        double input=.55*std::sin(t);
        double value=amp.process(input,13.2,3.9);
        if(i<0)continue;
        for(int h=1;h<=13;++h){
            auto rot=std::polar(1.,-h*t);
            raw[h]+=Preamp::naive(input,13.2,3.9)*rot;
            smooth[h]+=value*rot;
        }
    }
    for(int i=0;i<n*N;++i){
        double t=twoPi*k*i/(n*N);
        for(int h=1;h<=13;++h){
            const int bin=(k*h+n/2)%n-n/2;
            high[h]+=Preamp::naive(.55*std::sin(t),13.2,3.9)*std::polar(1.,-twoPi*bin*i/(n*N));
        }
    }
    auto folded=[](const auto& buf){
        double energy=0;
        for(int i=4;i<=13;++i)energy+=std::norm(buf[i]);
        return 10.*std::log10(energy/std::norm(buf[1]));
    };
    std::cout<<"Fold-only bins relative to fundamental: naive "<<folded(raw)<<" dBc, 2x ADAA "<<folded(smooth)
        <<" dBc, 16x reference "<<folded(high)<<" dBc\n";
    check(folded(smooth)<folded(raw)-4,"antialiasing");
    Rig rig;Values p=defaults();p[Amp]=p[Cab]=0;p[Time]=40;p[Mix]=40;
    check(rig.prepare(48000,p),"prepare");
    for(int i=0;i<=3840;++i){
        const auto y=rig.run(i==0?1.f:0.f);
        const auto expected=i==0?.6f:i==1920?.4f:i==3840?.096f:0.f;
        check(std::abs(y-expected)<1e-6f,"delay, dry or echo time");
    }
    rig.reset();
    for(int i=0;i<=3840;++i)check(rig.run(0)==0,"delay not cleared");
    p[Amp]=1;p[Cab]=1;p[Mix]=0;rig.update(p);
    for(int i=0;i<2000;++i)check(rig.run(0)==0,"amp gave DC on silence");
    int first=-1,maxAt=0;float highest=0;
    for(int i=0;i<1024;++i){
        auto v=std::abs(rig.run(i?0:.1f));
        if(first<0&&v>1e-9f)first=i;
        if(v>highest){maxAt=i;highest=v;}
    }
    std::cout<<"Amp+Cab 48k impulse: first nonzero "<<first<<", peak "<<maxAt<<"; delay hits 1920 + 3840\n";
    Engine e;direct(e);auto score=riff();
    auto dry=play(e,score,192000);
    e.reset();e.set(Cab,1);auto speaker=play(e,score,192000);
    e.reset();e.set(Amp,1);auto clean=play(e,score,192000);
    e.reset();e.set(Gain,86);auto heavy=play(e,score,192000);
    check(dry!=speaker&&speaker!=clean&&clean!=heavy,"inactive signal control");
    check(peak(heavy)<1 && peak(heavy)>.05,"overload");
    for(auto i:{Bass,Mid,Treble}){
        e.reset();e.set(i,13);auto low=play(e,score,192000);
        e.reset();e.set(i,86);auto highEQ=play(e,score,192000);
        check(low!=highEQ&&highEQ!=heavy&&low!=heavy,"inactive EQ");
        e.set(i,50);
    }
    e.reset();e.set(Time,265);e.set(Mix,21);auto echo=play(e,score,240000);
    check(!std::equal(heavy.begin(),heavy.end(),echo.begin()),"inactive echo");
    e.reset();check(echo==play(e,score,240000,53),"amp block equivalence");
    std::cout<<"Riff peaks DI "<<peak(dry)<<", cabinet "<<peak(speaker)<<", low drive "<<peak(clean)
        <<", high drive "<<peak(heavy)<<", echo "<<peak(echo)<<'\n';
    if(argc==2){
        std::ofstream out(argv[1],std::ios::binary);
        for(const auto* item:{&dry,&clean,&heavy,&echo})
            out.write(reinterpret_cast<const char*>(item->data()),std::streamsize(item->size()*4));
        check(bool(out),"write");
    }
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
