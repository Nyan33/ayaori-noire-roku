// SPDX-License-Identifier: AGPL-3.0-only
#include "string.hpp"
#include <numbers>
namespace noire {
namespace {
constexpr double pi=std::numbers::pi_v<double>;
constexpr double sq(double x){return x*x;}
constexpr double unit(double x){return std::clamp(x,0.,1.);}
}
double StringVoice::random() noexcept{
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    return double(seed)*(2./4294967296.)-1.;
}
void StringVoice::tone(float percent) noexcept{
    const double cut=std::min(.455*rate,500.+9000.*sq(.01*percent));
    tonePole=1.-std::exp(-2.*pi*cut/rate);
}
void StringVoice::tune() noexcept{
    const double f=hz(midi);
    for(int k=0;k<count;++k){
        auto& m=modes[k];
        const double cycles=f*m.ratio/rate;
        const double phase=2.*pi*cycles;
        m.c=m.loss*std::cos(phase);m.s=m.loss*std::sin(phase);
        m.band=unit((.452-cycles)/.073);
    }
}
void StringVoice::start(int string,float pitch,float force,bool upward,int technique,
                        uint32_t serial,uint32_t sampleRate,const Values& p) noexcept{
    rate=sampleRate;index=string;velocity=force;kind=technique;up=upward;
    fret=int(std::lround(pitch))-openMidi[index];
    midi=origin=pitch;goal=pitch;step=0;remaining=0;tick=0;
    running=true;lifted=false;hammer=false;
    seed=0x9e3779b9u*(serial+11u)+0x846ca68bu*uint32_t(1+index);
    if(!seed)seed=1;
    const bool palm=kind%3==1;
    const double depth=p[Mute]*.01;
    const double pick=std::clamp(p[Pick]*.01+.0035*random()+(up?.0018:-.0018),.035,.295);
    const double shortening=std::exp2((pitch-openMidi[index])/12.);
    const double bridge=.040*shortening,neck=.218*shortening;
    const double fundamental=hz(midi);
    const double stiffness=std::array<double,6>{.000043,.000029,.000016,.000027,.000015,.000011}[index]*shortening;
    const double jitter=.997+.003*random();
    const double stiffnessLoss=.24+.037*index;
    const double palmLoss=palm?7.2+32.*depth:0.;
    const double hard=unit((force-.43)/.48);
    const double brightness=280.+(3950.+index*200.)*hard;
    const double softCorner=(2.18+.08*index)*fundamental;
    const double lowerStrings=unit(1.-index*.23);
    const double sweep=up?-1.:1.;
    const double phaseJitter=.012*random();
    double energy=0;
    count=0;
    for(int n=1;n<=maxModes;++n){
        const double ratio=n*std::sqrt(1.+stiffness*(n*n-1));
        const double f=fundamental*ratio;
        if(f>std::min(.51*rate,12800.))break;
        auto& m=modes[count++];
        // A triangular displacement differentiated by the magnetic pickup.
        // The finite pickup aperture damps partials rather than the string.
        const double aperture=.011*n*shortening*pi;
        const double observation=std::sin(aperture)/aperture;
        m.bridge=std::sin(pi*n*bridge)*observation;
        m.neck=std::sin(pi*n*neck)*observation*.46;
        const double edge=std::sin(pi*pick*n)/(n*std::sqrt(1.+sq(f/brightness)));
        const double padding=1./std::sqrt(1.+sq(sq(f/softCorner)));
        const double touch=padding+(1.-padding)*sq(hard);
        const double slope=.12+.33*lowerStrings;
        const double tension=(n==1?1.12:1.)*edge*touch/std::pow(double(n),slope);
        const double amount=tension*sweep*(1.+.017*random());
        const double phase=phaseJitter*n+.007*random();
        m.x=amount*std::sin(phase);m.y=amount*std::cos(phase);
        m.ratio=ratio;
        const double loss=stiffnessLoss+.00015*f+.00000024*f*f+
            .012*(n-1)+palmLoss*(.83+.08*n+.00019*f);
        m.loss=std::exp(-loss/rate);
        energy+=amount*amount*(sq(m.bridge)*.70+sq(m.neck)*.30);
    }
    const double energyTap=std::sqrt(std::max(.00001,energy));
    // Faster transverse motion decays into a slower coupled component.
    loudness=.20*jitter*std::pow(force,1.18)/energyTap;
    body=1.;bodyGain=std::exp(-1./(rate*(.105+.018*index)));
    releaseGain=std::exp(-1./(rate*(palm?.008:.017)));
    fade=1;filter=0;previous=0;envelope=0;attack=0;
    attackRise=1.-std::exp(-1./(rate*(.0012+.0017*(1.-force))));
    contact=(.005+.053*force)*force;
    pickLoss=std::exp(-1./(rate*(.0028+.0012*random())));
    oldNoise=0;hiss=0;tone(p[Tone]);tune();
}
void StringVoice::glide(float target,uint32_t duration) noexcept{
    if(!running||!duration)return;
    goal=std::clamp(double(target),double(openMidi[index])-2.,double(openMidi[index])+26.);
    remaining=duration;step=(goal-midi)/duration;
}
void StringVoice::legato(float pitch,uint32_t duration) noexcept{
    if(!held())return;
    hammer=true;origin=pitch;fret=int(std::lround(pitch))-openMidi[index];
    glide(pitch,duration);
}
float StringVoice::sample(float pickup) noexcept{
    if(!running)return 0;
    if(remaining){
        midi+=step;
        if(!--remaining)midi=goal;
        // Update at sample granularity at the endpoint and at least every
        // 1 ms (0.17 ms at 48 kHz) within a glide; phase and damping are never restarted.
        if(!remaining || (tick&7u)==0)tune();
    }
    if(kind%3==2&&tick>=uint32_t(rate*.074))lifted=true;
    if(lifted)fade*=releaseGain;
    if(fade<.00005 || tick>=uint32_t(rate*(kind%3==1?.96:12.))){stop();return 0;}
    const double mix=pickup*.01;
    double bridge=0,neck=0;
    for(int k=0;k<count;++k){
        auto& m=modes[k];
        const double x=m.x*m.c+m.y*m.s;
        m.y=m.y*m.c-m.x*m.s;m.x=x;
        if((tick&255u)==255u && std::abs(x)+std::abs(m.y)<1e-40)m.x=m.y=0.;
        const double v=x*m.band;
        bridge+=v*m.bridge;neck+=v*m.neck;
    }
    double noise=0;
    if(tick<uint32_t(.035*rate)){
        const double white=random();
        hiss+=std::min(.94,22000./rate)*(white-hiss);
        noise=contact*(hiss-oldNoise);oldNoise=hiss;
        contact*=pickLoss;
    }
    double value=((1.-mix)*bridge+mix*neck)*loudness*(.78+.22*body);
    body*=bodyGain;
    attack+=(1.-attack)*attackRise;
    filter+=tonePole*(value+noise-filter);
    previous=attack*fade*filter;
    envelope=std::max(envelope*(1.-std::min(.1,36./rate)),std::abs(previous));
    ++tick;
    if(tick>uint32_t(.2*rate)&&envelope<1e-6)stop();
    return float(previous);
}
Reading StringVoice::meter(uint32_t serial) const noexcept{
    Reading r;r.attack=serial;
    if(!active())return r;
    r.fret=fret;r.midi=float(midi);r.bend=r.midi-origin;r.velocity=velocity;
    r.envelope=float(envelope);r.active=1;r.up=up;r.legato=hammer;r.articulation=uint32_t(kind);
    // A bend keeps the contact, whereas a continuous longer slide moves it.
    if(!hammer && std::abs(r.bend)>2.001f){
        r.fret=std::clamp(int(std::lround(r.midi))-openMidi[index],0,24);
        r.bend=r.midi-float(openMidi[index]+r.fret);
    }
    return r;
}
}
