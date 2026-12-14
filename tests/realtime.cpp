// SPDX-License-Identifier: AGPL-3.0-only
#include "events.hpp"
#include <chrono>
#include <cstdlib>
#include <new>
using namespace demo;
namespace {
thread_local bool audio=false;
thread_local unsigned calls=0;
}
#if defined(NOIRE_INTERPOSE)
extern "C" {
void* __real_malloc(size_t);
void* __real_calloc(size_t,size_t);
void* __real_realloc(void*,size_t);
void __real_free(void*);
void* __wrap_malloc(size_t n){if(audio)++calls;return __real_malloc(n);}
void* __wrap_calloc(size_t n,size_t size){if(audio)++calls;return __real_calloc(n,size);}
void* __wrap_realloc(void* ptr,size_t n){if(audio)++calls;return __real_realloc(ptr,n);}
void __wrap_free(void* ptr){if(audio)++calls;__real_free(ptr);}
}
void* operator new(size_t n){
    if(auto p=std::malloc(n?n:1))return p;
    throw std::bad_alloc{};
}
void* operator new[](size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete(void* p,size_t)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete[](void* p,size_t)noexcept{std::free(p);}
#endif
int main()try{
    Engine e;
    check(!e.prepare(7999)&&!e.prepare(192001),"invalid rate");
    for(unsigned rate:{8000u,44100u,48000u,96000u,192000u}){
        check(e.prepare(rate),"prepare");
        e.set(Gain,100);e.set(Time,650);e.set(Mix,40);e.set(Strum,0);
        std::array<float,512> out{};
        using Clock=std::chrono::steady_clock;
        double peak=0;uint32_t rendered=0;size_t blocks=0;
        auto start=Clock::now();
        for(unsigned section=0;section<16;++section){
            unsigned frames=rate/4;
            std::array<AyEvent,8> hit{};
            for(int i=0;i<6;++i)hit[i]=on(0,i+1,float(openMidi[i]),127);
            hit[6]=set(0,Mid,section%2?13.f:86.f);
            hit[7]=glide(1,6,66,rate/12);
            unsigned block=0;
            while(frames){
                const auto n=std::min(256u,frames);
                audio=true;
                if(!section&&!block)e.reset();
                e.process(out.data(),n,{hit.data(),block?size_t(0):hit.size()});
                auto m=e.meters();
                audio=false;
                check(active(m)==6,"missing string");
                for(unsigned i=0;i<2*n;++i){
                    check(std::isfinite(out[i]),"bad PCM");peak=std::max(peak,std::abs(double(out[i])));
                }
                frames-=n;rendered+=n;++block;++blocks;
            }
        }
        double elapsed=std::chrono::duration<double>(Clock::now()-start).count();
        check(peak>.02&&peak<1.,"overload or silent");
        std::cout<<rate<<" Hz, "<<rendered<<" frames / "<<blocks<<" blocks, peak "<<peak
                 <<", offline sec "<<elapsed<<", x"<<(rendered/double(rate))/elapsed<<'\n';
    }
#if defined(NOIRE_INTERPOSE)
    std::cout<<"Heap traffic intercepted during reset/process/meters: "<<calls<<"\n";
    check(!calls,"heap traffic in RT");
#endif
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
