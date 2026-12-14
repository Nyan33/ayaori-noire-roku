// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <aystate_v2.h>
#include <array>
#include <cmath>
#include <cstdint>

namespace noire {
constexpr std::array<int,6> openMidi{40,45,50,55,59,64};
constexpr std::array<const char*,6> techniques{
    "Sustain", "Palm Mute", "Staccato", "Power", "Muted Power", "Short Power"};
constexpr std::array<const char*,6> switches{"C0","C#0","D0","D#0","E0","F0"};
constexpr uint32_t firstID=8301, switchRoot=12;
constexpr uint32_t patchTag=0x3653494e; // NIS6, little endian
enum Control : uint32_t {
    Output,Pickup,Pick,Tone,Mute,Strum,Articulation,Root,Direction,Legato,
    Amp,Gain,Bass,Mid,Treble,Cab,Time,Mix,Controls
};
inline constexpr AyParam specs[Controls]{
    {8301,0,AY_AUTOMATE,-60,0,-8,"Output (dB)","Master",nullptr},
    {8302,0,AY_AUTOMATE,0,100,20,"Pickup (%)","Strings",nullptr},
    {8303,0,AY_AUTOMATE,4,28,14,"Pick point (%)","Strings",nullptr},
    {8304,0,AY_AUTOMATE,0,100,80,"Tone (%)","Strings",nullptr},
    {8305,0,AY_AUTOMATE,0,100,18,"Palm depth (%)","Strings",nullptr},
    {8306,0,AY_AUTOMATE,0,30,5,"Strum (ms)","Strings",nullptr},
    {8307,0,AY_AUTOMATE|AY_DISCRETE,0,5,0,"Articulation","Playing",
        "Sustain|Palm Mute|Staccato|Power|Muted Power|Short Power"},
    {8308,0,AY_DISCRETE,12,12,12,"Key map","Playing","C0-F0"},
    {8309,0,AY_AUTOMATE|AY_DISCRETE,0,2,2,"Picking","Playing","Down|Up|Alternate"},
    {8310,0,AY_AUTOMATE|AY_DISCRETE,0,1,0,"Legato","Playing","Off|Auto"},
    {8311,0,AY_AUTOMATE|AY_DISCRETE,0,1,1,"Amp","Amp","Off|On"},
    {8312,0,AY_AUTOMATE,0,100,11,"Gain (%)","Amp",nullptr},
    {8313,0,AY_AUTOMATE,0,100,50,"Bass (%)","Amp",nullptr},
    {8314,0,AY_AUTOMATE,0,100,50,"Mid (%)","Amp",nullptr},
    {8315,0,AY_AUTOMATE,0,100,50,"Treble (%)","Amp",nullptr},
    {8316,0,AY_AUTOMATE|AY_DISCRETE,0,1,1,"Cab","Amp","Off|On"},
    {8317,0,AY_AUTOMATE,40,650,310,"Delay time (ms)","Delay",nullptr},
    {8318,0,AY_AUTOMATE,0,40,0,"Mix (%)","Delay",nullptr}
};
constexpr bool indexed(){
    for(uint32_t i=0;i<Controls;++i)if(specs[i].id!=firstID+i)return false;
    return true;
}
static_assert(indexed());
using Values=std::array<float,Controls>;
constexpr Values defaults(){
    Values p{};
    for(uint32_t i=0;i<Controls;++i)p[i]=specs[i].initial;
    return p;
}
inline bool valid(uint32_t i,float value) noexcept{
    return i<Controls && ay_value_v2(&specs[i],value);
}
inline bool isSwitch(float x) noexcept{
    return x>=switchRoot && x<switchRoot+6 && std::trunc(x)==x;
}
constexpr bool playable(float x) noexcept{return x>=40 && x<=88;}
constexpr bool fits(int index,int midi) noexcept{
    return index>=0 && index<6 && midi>=openMidi[index] && midi<=openMidi[index]+24;
}
struct Reading {
    int32_t fret=-1;
    float midi=0,bend=0,velocity=0,envelope=0;
    uint32_t attack=0,active=0,up=0,legato=0,articulation=0;
};
struct Meters {
    std::array<Reading,6> strings{};
    uint32_t articulation=0;
    int32_t lastSwitch=-1;
    uint32_t warnings=0; // 1: reduced voicing; 2: conflicting simultaneous switches
    float outputPeak=0;
};
static_assert(sizeof(Meters)==256);
}
