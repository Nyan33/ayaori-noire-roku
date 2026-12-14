// SPDX-License-Identifier: AGPL-3.0-only
#include "dsp/engine.hpp"
#include <new>
#include <cstring>
#include <type_traits>
#include "sdk/ayeditor.h"
namespace {
using namespace noire;
void* create(uint32_t rate){
    auto* e=new(std::nothrow) Engine;
    if(e && !e->prepare(rate)){delete e;return nullptr;}
    return e;
}
void destroy(void* e){delete static_cast<Engine*>(e);}
void reset(void* e){if(e)static_cast<Engine*>(e)->reset();}
int32_t process(void* ptr,const AyBlockV2* b);
int32_t get(const void* ptr,uint32_t id,float* value){
    auto i=id-firstID;
    if(!ptr || !value || i>=Controls)return AY_INVALID;
    *value=static_cast<const Engine*>(ptr)->parameters()[i];return AY_OK;
}
int32_t set(void* ptr,uint32_t id,float value){
    return ptr&&static_cast<Engine*>(ptr)->set(id-firstID,value)?AY_OK:AY_INVALID;
}
uint32_t save(const void* ptr,uint8_t* data,uint32_t capacity){
    if(!ptr)return 0;
    return ay_save_params_v2(patchTag,specs,Controls,static_cast<const Engine*>(ptr)->parameters().data(),data,capacity);
}
int32_t load(void* ptr,const uint8_t* data,uint32_t length){
    Values v{};
    if(!ptr||ay_load_params_v2(patchTag,specs,Controls,v.data(),data,length)!=AY_OK)return AY_INVALID;
    auto& e=*static_cast<Engine*>(ptr);
    for(uint32_t i=0;i<Controls;++i)e.set(i,v[i]);
    e.reset();return AY_OK;
}
constexpr AyPluginV2 api{
    AY_ABI_V2,sizeof(AyPluginV2),AY_INSTRUMENT_V2,AY_MIDI_V2|AY_GLIDE_V2,0,2,Controls,0,
    "org.ayaori.noire-six","Noire Six","Ayaori",NOIRE_VERSION,specs,
    create,destroy,reset,process,get,set,save,load,nullptr
};
int32_t process(void* ptr,const AyBlockV2* b){
    if(!ptr||!ay_validate_block_v2(&api,b))return ay_silence_v2(b,AY_INVALID);
    static_cast<Engine*>(ptr)->process(b->output,b->frames,{b->events,b->count});
    return AY_OK;
}
static_assert(std::is_trivially_copyable_v<Meters> && sizeof(Meters)<=AY_METER_MAX_V1);
uint32_t capture(const void* ptr,uint8_t* out,uint32_t cap) noexcept {
    if(!ptr || !out || cap<sizeof(Meters))return 0;
    const auto m=static_cast<const Engine*>(ptr)->meters();
    std::memcpy(out,&m,sizeof(m));return sizeof(m);
}
constexpr AyTelemetryV1 meter{AY_EDITOR_ABI_V1,sizeof(AyTelemetryV1),sizeof(Meters),0,api.id,capture};
}
extern "C" AY_V2_EXPORT const AyTelemetryV1* ayaori_telemetry_v1(uint32_t version){
    return version==AY_EDITOR_ABI_V1?&meter:nullptr;
}
extern "C" AY_V2_EXPORT const AyPluginV2* ayaori_plugin_v2(uint32_t version){
    return version==AY_ABI_V2?&api:nullptr;
}

extern "C" AY_V2_EXPORT const AyKeysV1* ayaori_keys_v1(uint32_t version){
    static constexpr AyKeysV1 keys{AY_EDITOR_ABI_V1,sizeof(AyKeysV1),noire::switchRoot,noire::switchRoot+5};
    return version==AY_EDITOR_ABI_V1?&keys:nullptr;
}
