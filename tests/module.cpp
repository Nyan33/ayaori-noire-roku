// SPDX-License-Identifier: AGPL-3.0-only
#include "local.hpp"
#include "events.hpp"
#include <cstring>
#include "sdk/ayeditor.h"
#include <fstream>
using namespace demo;
int main(int argc,char** argv)try{
    check(argc>=2,"pass local artifact");
    LocalModule m(std::filesystem::path(argv[1])/MODULE_NAME);
    auto entry=m.find<AyEntryV2>("ayaori_plugin_v2");
    auto* api=entry(2);
    check(!entry(0)&&!entry(1)&&!entry(3)&&api&&api->size==sizeof(AyPluginV2)&&api->abi==2 &&
          api->flags==(AY_MIDI_V2|AY_GLIDE_V2)&&api->role==AY_INSTRUMENT_V2,"ABI");
    check(!api->create(7999)&&!api->create(192001),"invalid rate");
    void* e=api->create(48000);
    check(e&&api->parameter_count==Controls,"instance");
    auto keyEntry=m.find<AyKeysEntryV1>("ayaori_keys_v1");
    auto* keys=keyEntry(1);
    check(!keyEntry(0)&&!keyEntry(2)&&keys&&keys->abi==1&&keys->size==sizeof(AyKeysV1)&&
          keys->first==12&&keys->last==17,"keys ABI");
    auto telemetry=m.find<AyTelemetryEntryV1>("ayaori_telemetry_v1");
    auto* meters=telemetry(1);
    check(!telemetry(0)&&!telemetry(2)&&meters&&meters->size==sizeof(AyTelemetryV1)&&
          meters->abi==1&&meters->bytes==sizeof(Meters)&&meters->reserved==0&&
          std::strcmp(meters->id,api->id)==0&&meters->capture,"meter ABI");
    auto snapshot=[&](){
        Meters current{};
        auto* raw=reinterpret_cast<uint8_t*>(&current);
        check(!meters->capture(nullptr,raw,sizeof(current))&&!meters->capture(e,nullptr,sizeof(current))&&
              !meters->capture(e,raw,sizeof(current)-1)&&
              meters->capture(e,raw,sizeof(current))==sizeof(current),"capture");
        return current;
    };
    check(active(snapshot())==0,"not idle");
    unsigned captures=0;
    bool bendSeen=false,latchSeen=false;
    auto save=[&](){
        uint32_t size=api->save(e,nullptr,0);
        std::vector<uint8_t> bytes(size);
        check(size==12+8*Controls&&api->save(e,bytes.data(),size-1)==0&&api->save(e,bytes.data(),size)==size,"save state");
        return bytes;
    };
    auto playModule=[&](Score seq,unsigned block){
        return play(seq,192000,block,[&](auto start,float* out,auto n,auto events){
            AyBlockV2 b{sizeof(AyBlockV2),n,start,nullptr,out,events.data(),uint32_t(events.size()),0};
            check(api->process(e,&b)==AY_OK,"process");
            auto current=snapshot();++captures;
            latchSeen|=current.lastSwitch==16&&current.articulation==4&&active(current)==3;
            auto& lead=current.strings[5];
            bendSeen|=lead.active&&lead.fret==10&&lead.bend>1.99f&&current.strings[4].active&&
                      current.strings[4].bend==0;
        });
    };
    Engine ref;check(ref.prepare(48000),"reference");
    for(auto control:{Gain,Mid,Mix,Legato}){
        float v=control==Gain?86.f:control==Mid?62.f:control==Mix?17.f:1.f;
        check(ref.set(control,v)&&api->set(e,firstID+control,v)==AY_OK,"control");
    }
    check(api->set(e,8308,24)==AY_INVALID&&api->set(e,8307,.5f)==AY_INVALID,"invalid switch");
    const auto preset=save();
    const auto first=playModule(riff(),53);
    check(peak(first)>.01&&save()==preset,"latch leaked into state");
    const auto expected=play(ref,riff(),192000,256);
    check(latchSeen&&bendSeen,"missing measured attack/bend");
    check(first==expected,"module does not match core");
    api->destroy(e);e=api->create(48000);
    check(api->load(e,preset.data(),uint32_t(preset.size()))==AY_OK&&save()==preset,"fresh import");
    check(playModule(riff(true),1)==first,"fresh instance mismatch");
    for(int i:{0,4,8,12,16,12+7*8+4}){
        auto bad=preset;
        ay_put32_v2(bad.data()+i,0xffffffffu);
        check(api->load(e,bad.data(),uint32_t(bad.size()))==AY_INVALID&&save()==preset,"damaged state accepted");
    }
    auto malformed=set(0,Gain,101);
    std::array<float,256> out;out.fill(42);
    AyBlockV2 b{sizeof(AyBlockV2),128,0,nullptr,out.data(),&malformed,1,0};
    check(api->process(e,&b)==AY_INVALID&&save()==preset&&
          std::all_of(out.begin(),out.end(),[](float v){return v==0;}),"invalid block");
    api->reset(e);check(peak(playModule({on(3,1,16),off(40,1)},53))==0,"switch-only audio");
    check(active(snapshot())==0&&snapshot().lastSwitch==16,"wrong latch while silent");
    api->reset(e);check(active(snapshot())==0&&snapshot().lastSwitch==-1,"capture did not reset");
    std::cout<<"bounded non-null snapshots: "<<captures<<"\n";
    api->destroy(e);
    if(argc==3){
        std::ofstream file(argv[2],std::ios::binary);
        file.write(reinterpret_cast<const char*>(first.data()),std::streamsize(first.size()*4));
        check(bool(file),"export");
    }
    std::cout<<api->name<<" "<<api->version<<" loaded from bundle: "<<preset.size()
             <<"-byte preset; 192000 frames bit-for-bit vs engine and reopened module; peak "<<peak(first)<<'\n';
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
