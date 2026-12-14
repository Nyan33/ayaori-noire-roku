// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "string.hpp"
#include "rig.hpp"
#include <span>

namespace noire {
// Called only with correctly validated, sample-sorted events. Reset and render
// have fixed storage, do not access files, and never call a GUI function.
class Engine {
    struct Pending {
        uint32_t id=0,lane=0,wait=0;
        float pitch=0,offset=0,velocity=0;
        int technique=0;
        bool up=false;
        Values settings{};
        float glideTo=0;uint32_t glideTime=0;
    };
    struct Seat {
        StringVoice voice;
        uint32_t id=0,lane=0,serial=0;
        float offset=0,last=0,edge=0;
        Pending next;
        bool busy() const noexcept{return next.id||voice.held();}
    };
    std::array<Seat,6> strings{};
    Rig rig;
    Values p=defaults();
    uint32_t rate=0;
    int technique=0,lastSwitch=-1;
    bool alternate=false,reduced=false,conflict=false;
    float peak=0,gain=0,edgeLoss=0;
    void controls() noexcept;
    void batch(std::span<const AyEvent> events) noexcept;
    void chord(std::span<const AyEvent> attacks) noexcept;
    void strike(int index) noexcept;
    void render(float* out,uint32_t frames) noexcept;
public:
    bool prepare(uint32_t sampleRate) noexcept;
    void reset() noexcept;
    bool set(uint32_t index,float value) noexcept;
    const Values& parameters() const noexcept{return p;}
    Meters meters() const noexcept;
    void process(float* output,uint32_t frames,std::span<const AyEvent> events) noexcept;
};
}
