// SPDX-License-Identifier: AGPL-3.0-only
#include "mesh.hpp"
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <numbers>

namespace noire::view {
namespace {
constexpr float pi=std::numbers::pi_v<float>;
bool validReading(const Reading& r){
    return r.active==1&&r.fret>=0&&r.fret<=24&&r.velocity>0&&r.velocity<=1&&
           r.midi>=30&&r.midi<=100&&std::abs(r.bend)<=64&&
           r.envelope>=0&&std::isfinite(r.envelope)&&r.articulation<6;
}
}
Motion::Motion(const Instrument& model){
    for(int i=0;i<6;++i)original[i]=model.strings[i].positions;
}
void Motion::update(Instrument& model,const Meters& snapshot,double seconds){
    for(int i=0;i<6;++i){
        auto& stroke=strokes[i];
        const auto& base=original[i];
        auto& dest=model.strings[i].positions;
        auto r=snapshot.strings[i];
        if(!validReading(r))r={};
        if(!r.active||!stroke.source.active||r.attack!=stroke.source.attack)onset[i]=seconds;
        const float age=std::clamp(float(seconds-onset[i]),0.f,60.f);
        stroke.source=r;
        stroke.flash=r.active?std::max(0.f,1.f-age/.16f)*r.velocity:0;
        stroke.contact=r.active?unsigned(r.fret)*4:0;
        const float xF=base[stroke.contact*8].x,x1=base[960].x;
        const float bend=std::clamp(r.bend,-2.f,2.f);
        // The slow visible oscillation is an envelope display, not a second
        // physical oscillator. Always keep the fret and bridge fixed.
        const float amp=std::clamp(std::sqrt(r.envelope)*1.6f,0.f,.85f)*r.velocity;
        const float wave=amp*std::sin((7.f+.037f*r.midi)*2*pi*age);
        for(unsigned ring=0;ring<=120;++ring){
            const auto v=8*ring;
            const auto x=base[v].x;
            const float press=xF>0?std::clamp(std::min(x/xF,(x1-x)/(x1-xF)),0.f,1.f):0.f;
            const float wobble=ring>stroke.contact&&ring<120?wave*std::sin(pi*(x-xF)/(x1-xF)):0.f;
            const auto delta=P3{0,-2.5f*bend*press+wobble,-1.6f*press+.35f*wobble};
            for(unsigned k=0;k<8;++k)dest[v+k]=base[v+k]+delta;
            stroke.axis[ring]=(dest[v]+dest[v+4])*.5f;
        }
    }
}
void Motion::glints(QImage& frame,const Orbit& view)const{
    QPainter p(&frame);p.setRenderHint(QPainter::Antialiasing);
    const float unit=std::clamp(view.scale,.70f,2.4f);
    for(const auto& stroke:strokes){
        QPolygonF points;points.reserve(121);
        for(auto point:stroke.axis)points<<view.map(point);
        p.setPen(QPen(QColor(241,246,252,159),std::clamp(view.scale*.67f,1.3f,2.4f)));
        p.drawPolyline(points);
        if(!stroke.source.active)continue;
        const auto start=stroke.contact;
        const auto pt=points.at(start);
        const auto flash=stroke.flash;
        const int intensity=int(140+std::min(95.f,std::sqrt(stroke.source.envelope)*127.f));
        auto arc=[&](QColor c,float width){
            p.setPen(QPen(c,width*unit,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.drawPolyline(points.constData()+start,int(points.size()-start));
        };
        arc(QColor(10,114,208,60),4+flash*2);
        arc(QColor(103,201,255,intensity),1.85f+.37f*flash);
        if(flash>0)arc(QColor(245,253,255,int(251*flash)),1);
        p.setPen(QPen(QColor(9,33,58),1.1*unit));
        p.setBrush(QColor(145,216,255));
        const float radius=(3.05f+1.15f*flash)*unit;
        p.drawEllipse(pt,radius,radius);
        if(flash>0){
            p.setPen(QPen(QColor(96,185,253,int(flash*180)),unit));
            p.setBrush(Qt::NoBrush);
            float ring=(5+5*(1-flash))*unit;p.drawEllipse(pt,ring,ring);
        }
    }
}
}
