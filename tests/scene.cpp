// SPDX-License-Identifier: AGPL-3.0-only
#include "ui/mesh.hpp"
#include <QFile>
#include <QApplication>
#include <QDir>
#include <chrono>
#include <iostream>
using namespace noire::view;
static void check(bool ok){if(!ok)throw std::runtime_error("3D test failed");}
int main(int argc,char** argv)try{
    QApplication application(argc,argv);
    check(argc>=2);
    QFile file(QString::fromLocal8Bit(argv[1]));check(file.open(QIODevice::ReadOnly));
    auto raw=file.readAll();
    auto decode=[](const QByteArray& b){return Instrument::decode(
        reinterpret_cast<const uint8_t*>(b.constData()),uint32_t(b.size()));};
    auto model=decode(raw);
    auto triangles=model.triangles();
    check(triangles>=40000);
    for(auto& string:model.strings)check(string.positions.size()==121*8);
    auto reject=[&](QByteArray bad){
        try{decode(bad);}catch(std::invalid_argument&){return true;}return false;
    };
    check(reject({})&&reject(raw.left(raw.size()-1)));
    raw[raw.size()-3]^=0x40;check(reject(raw));
    Surface surface(std::move(model),true);
    const auto start=std::chrono::steady_clock::now();
    auto shot=[&](const char* name,Camera camera){
        surface.prepare({1920,552},camera);
        auto frame=surface.render().scaled(960,276,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        check(!frame.isNull());
        if(!surface.fallbackReason().isEmpty())std::cout<<"Fallback: "<<surface.fallbackReason().toStdString()<<'\n';
        if(qEnvironmentVariableIsSet("NOIRE_REQUIRE_GL"))check(surface.backend().startsWith("OpenGL"));
        if(qgetenv("NOIRE_SIX_RENDERER")=="software")check(surface.backend()=="Software");
        if(argc>2)check(frame.save(QDir(QString::fromLocal8Bit(argv[2])).filePath(name)));
        return frame;
    };
    auto initial=shot("guitar.png",{});
    auto tilt=shot("angle.png",{false,-29,-14});
    auto frets=shot("frets.png",{true,0,0});
    auto detail=shot("hardware.png",{false,-19,8,2.4f,622});
    check(detail!=tilt);
    auto restored=shot("reset.png",{});
    check(initial==restored&&initial!=tilt&&tilt!=frets);
    int delta=0;
    for(int y=0;y<tilt.height();++y)for(int x=0;x<tilt.width();++x)
        delta+=initial.pixel(x,y)!=tilt.pixel(x,y);
    check(delta>25000);
    std::cout<<surface.backend().toStdString()<<"\n";
    std::cout<<triangles<<" triangles. "<<delta<<" changed pixels. 5 projections: "
             <<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<" s\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
