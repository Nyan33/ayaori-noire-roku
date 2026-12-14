// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/mesh.hpp"
#include "events.hpp"
#include "local.hpp"
#include "sdk/ayeditor.h"
#include <QFile>
#include <QDir>
#include <cstring>
using namespace demo;
using namespace noire::view;
int main(int argc,char** argv)try{
    check(argc>=3,"asset and bundle");
    QFile file(QString::fromLocal8Bit(argv[1]));check(file.open(QIODevice::ReadOnly),"read mesh");
    auto raw=file.readAll();
    Surface scene(Instrument::decode(reinterpret_cast<const uint8_t*>(raw.constData()),uint32_t(raw.size())));
    LocalModule module(std::filesystem::path(argv[2])/MODULE_NAME);
    auto* a=module.find<AyEntryV2>("ayaori_plugin_v2")(2);
    auto* b=module.find<AyTelemetryEntryV1>("ayaori_telemetry_v1")(1);
    check(a&&b&&b->bytes==sizeof(Meters),"module");
    auto* e=a->create(48000);
    check(e,"create");
    uint64_t frame=0;
    auto render=[&](uint32_t duration,Score events={}){
        Meters m{};
        for(uint32_t n=0;n<duration;){
            std::array<float,512> audio;
            auto size=std::min(duration-n,256u);
            AyBlockV2 block{sizeof(AyBlockV2),size,frame,nullptr,audio.data(),
                            events.data(),uint32_t(events.size()),0};
            check(a->process(e,&block)==AY_OK,"process");
            check(b->capture(e,reinterpret_cast<uint8_t*>(&m),sizeof(m))==sizeof(m),"capture");
            n+=size;frame+=size;events.clear();
        }
        return m;
    };
    auto display=[&](Meters m,QString fileName={}){
        auto image=scene.render(m,frame/48000.);
        if(argc>3&&!fileName.isEmpty()){
            check(image.scaled(960,276,Qt::IgnoreAspectRatio,Qt::SmoothTransformation)
                .save(QDir(QString::fromLocal8Bit(argv[3])).filePath(fileName)),"screenshot");
        }
        return image;
    };
    scene.prepare({1920,552},{});
    auto quiet=display(render(1));
    check(display(render(64,{on(0,20,16)}))==quiet,"switch alone moved a string");
    for(int count=1;count<=3;++count){
        auto m=count==1?render(1,{on(0,21,42)}):render(240);
        check(active(m)==count,"strum timing");
        auto image=display(m);
        check(image!=quiet&&scene.motion().at(count-1).source.active,"missing active string");
        if(count==3)display(render(600),"power-on.png");
    }
    const auto& s=scene.motion().at(0);
    const auto beforeId=s.source.attack;
    display(render(3000));
    const auto& afterStrike=scene.motion().at(0);
    check(afterStrike.flash<.7,"strike decay");
    display(render(1,{on(0,22,42)}));
    check(s.source.attack==beforeId,"next up-stroke triggered low string early");
    display(render(480));
    check(s.source.attack!=beforeId&&s.flash>.7,"repeated note did not flash");
    check(display(render(1,{panic(0)}))==quiet,"stale strings");
    scene.prepare({1920,552},{true});
    auto idle=display(render(1));
    auto neutral=scene.motion().at(5);
    display(render(3600,{on(0,31,74),on(0,32,59)}));
    const auto raised=scene.motion().at(5);
    check(raised.contact==40&&raised.source.active,"D5 position");
    auto bend=display(render(12000,{glide(0,31,76,12000)}),"bent.png");
    const auto& live=scene.motion().at(5);
    check(live.contact==40&&live.source.attack==raised.source.attack&&live.flash==0,"bend retrigger");
    auto root=live.axis[40]-neutral.axis[40];
    check(std::abs(root.x)<.001f&&std::abs(root.y+5)<.001f&&std::abs(root.z+1.6f)<.001f,
          "incorrect mesh displacement");
    const auto& lower=scene.motion().at(4).source;
    check(lower.active&&lower.bend==0&&lower.fret==0,"neighbour string changed pitch");
    for(unsigned pin:{0u,120u}){
        auto d=live.axis[pin]-neutral.axis[pin];check(d.dot(d)==0,"wire detached");
    }
    auto vibrating=display(render(520));
    check(bend!=vibrating,"motion frozen");
    check(display(render(1,{panic(0)}))==idle,"panic stuck");
    a->destroy(e);
    std::cout<<"Strum: 1 / 241 / 481. S1 fret 10: 5 mm bend, fixed anchors; S2 open unaffected.\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
