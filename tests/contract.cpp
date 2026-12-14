// SPDX-License-Identifier: AGPL-3.0-only
#include "dsp/controls.hpp"
#include <iostream>
using namespace noire;
int main(){
    static_assert(sizeof(AyEvent)==32 && AY_ABI_V2==2);
    auto p=defaults();
    for(uint32_t i=0;i<Controls;++i){
        if(!valid(i,p[i]) || valid(i,specs[i].minimum-1) || valid(i,specs[i].maximum+1))return 1;
    }
    for(int key=0;key!=128;++key){
        if(isSwitch(float(key))!=(key>=12&&key<=17))return 2;
        if(playable(float(key))!=(key>=40&&key<=88))return 3;
    }
    if(isSwitch(12.5f) || valid(Root,24))return 4;
    int n=0,triples=0;
    for(int i=0;i!=6;++i)for(int note=0;note<128;++note)if(fits(i,note)){
        ++n;
        if(fits(i+1,note+7)&&fits(i+2,note+12))++triples;
    }
    if(n!=150 || triples!=90)return 5;
    std::cout<<"ABI 2; 18 stable controls; 6 silent key addresses; 150 contacts; 90 Power shapes\n";
}
