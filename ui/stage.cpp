// SPDX-License-Identifier: AGPL-3.0-only
#include "stage.hpp"
#include "controls.hpp"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cstring>

namespace noire::view {
namespace {
QString pitch(int midi){
    constexpr const char* names[]{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    return QString("%1%2").arg(names[midi%12]).arg(midi/12-1);
}
}
Stage::Stage(AyEditorHostV1& callback,QWidget* parent):QWidget(parent),host(callback),
    model(Instrument::decode(host.asset,host.assetBytes),true){
    time.start();
    setObjectName("instrument");setFocusPolicy(Qt::StrongFocus);
    setAccessibleName("Guitar view");
    setAccessibleDescription("Drag to rotate. Wheel to zoom. Double-click to reset. Select the neck to audition. Space plays E2.");
    setAttribute(Qt::WA_OpaquePaintEvent);
}
void Stage::play(int note){
    if(held>=0||!playable(float(note)))return;
    if(++press==0)++press;
    if(host.preview(host.context,press,unsigned(note),.85f)==1)held=note;
}
void Stage::release(){
    if(held<0)return;
    const auto note=held;held=-1;
    host.preview(host.context,press,unsigned(note),0);
}
void Stage::stop(){release();rotating=false;unsetCursor();sync({});}
void Stage::closeUp(bool on){
    release();zoomed=on;rotating=false;unsetCursor();
    setAccessibleName(on?"Frets view":"Guitar view");force();
}
void Stage::force(){display={};update();}
void Stage::sync(const Meters& next){
    bool moving=false;
    for(const auto& r:next.strings)moving|=r.active!=0;
    if(!moving&&std::memcmp(&next,&meters,sizeof(Meters))==0)return;
    meters=next;
    force();
}
int Stage::findNote(QPointF point)const{
    if(width()<1||height()<1||raster.isEmpty())return -1;
    point={point.x()*raster.width()/width(),point.y()*raster.height()/height()};
    int note=-1;float nearest=1e5f;
    const auto& camera=model.camera();
    for(int s=0;s<6;++s){
        auto& wire=model.motion().at(s);
        for(int i=0;i<=24;++i){
            auto a=camera.map(wire.axis[i*4]);
            auto b=i?camera.map(wire.axis[i*4-4]):camera.map(wire.axis[0])-QPointF(9*camera.scale,0);
            auto u=(b-a);
            const auto t=std::clamp(QPointF::dotProduct(point-a,u)/std::max(.01,QPointF::dotProduct(u,u)),0.,1.);
            const auto d=(point-a)-u*t;
            auto d2=float(QPointF::dotProduct(d,d));
            if(d2<nearest&&d2<30*camera.scale*camera.scale){nearest=d2;note=openMidi[s]+i;}
        }
    }
    return note;
}
void Stage::mousePressEvent(QMouseEvent* e){
    if(e->button()!=Qt::LeftButton)return;
    origin=e->position().toPoint();saved=guitar;
    int midi=findNote(e->position());
    if(midi>=0){play(midi);return;}
    if(!zoomed){rotating=true;setCursor(Qt::ClosedHandCursor);}
}
void Stage::mouseReleaseEvent(QMouseEvent* e){
    if(e->button()!=Qt::LeftButton)return;
    release();if(rotating){rotating=false;unsetCursor();force();}
}
void Stage::mouseMoveEvent(QMouseEvent* e){
    if(!rotating)return;
    auto delta=e->position().toPoint()-origin;
    if(e->modifiers()&Qt::ShiftModifier){
        guitar.aim=std::clamp(saved.aim-float(delta.x())*1120.f/(width()*guitar.zoom),-68.f,695.f);
    }else{
        guitar.turn=std::clamp(saved.turn+.145f*delta.x(),-22.f,22.f);
        guitar.tilt=std::clamp(saved.tilt+.32f*delta.y(),-40.f,40.f);
    }
    force();
}
void Stage::mouseDoubleClickEvent(QMouseEvent* e){
    if(e->button()!=Qt::LeftButton||zoomed)return;
    release();guitar={};rotating=false;unsetCursor();force();
}
void Stage::wheelEvent(QWheelEvent* e){
    if(zoomed||!e->angleDelta().y()){e->ignore();return;}
    const float prior=guitar.zoom;
    guitar.zoom=std::clamp(prior*std::pow(1.17f,float(e->angleDelta().y())/120.f),1.f,4.f);
    guitar.aim=guitar.zoom==1?320.f:std::clamp(guitar.aim+
        float(e->position().x()/width()-.5)*1120.f*(1/prior-1/guitar.zoom),-68.f,695.f);
    force();e->accept();
}
void Stage::keyPressEvent(QKeyEvent* e){
    if(e->key()==Qt::Key_Space){if(!e->isAutoRepeat())play(40);return;}
    if(e->key()==Qt::Key_Escape){if(rotating)guitar=saved;release();rotating=false;unsetCursor();force();return;}
    if(zoomed)return QWidget::keyPressEvent(e);
    switch(e->key()){
    case Qt::Key_Home:guitar={};break;
    case Qt::Key_Up:guitar.tilt=std::max(-40.f,guitar.tilt-5.f);break;
    case Qt::Key_Down:guitar.tilt=std::min(40.f,guitar.tilt+5.f);break;
    case Qt::Key_Left:guitar.turn=std::max(-22.f,guitar.turn-3.f);break;
    case Qt::Key_Right:guitar.turn=std::min(22.f,guitar.turn+3.f);break;
    default:return QWidget::keyPressEvent(e);
    }
    force();
}
void Stage::keyReleaseEvent(QKeyEvent* e){
    if(e->key()==Qt::Key_Space){if(!e->isAutoRepeat())release();return;}
    QWidget::keyReleaseEvent(e);
}
void Stage::focusOutEvent(QFocusEvent* e){
    release();if(rotating){guitar=saved;rotating=false;unsetCursor();force();}
    QWidget::focusOutEvent(e);
}
void Stage::hideEvent(QHideEvent* e){stop();QWidget::hideEvent(e);}
void Stage::project(){
    auto pose=zoomed?Camera{true}:guitar;
    float sample=rotating?.85f:2.f;
    float cap=std::min(2800.f/std::max(1,width()),1100.f/std::max(1,height()));
    auto size=(this->size()*std::min(cap,sample)).expandedTo({1,1});
    if(cache!=pose||raster!=size){
        model.prepare(size,pose);
        raster=size;cache=pose;
        setProperty("renderer",model.backend());
        setProperty("fallback",model.fallbackReason());
        setToolTip((zoomed?QString("Select the neck to preview a pitch"):
            QString("Drag to turn · Wheel to zoom · Shift-drag to pan · Double-click to reset"))+
            "\n"+model.backend());
        display={};
    }
    if(display.isNull()){
        display=model.render(meters,time.elapsed()*.001);
        if(property("renderer").toString()!=model.backend()){
            setProperty("renderer",model.backend());
            setProperty("fallback",model.fallbackReason());
            setToolTip(model.backend());
        }
    }
}
void Stage::overlay(QPainter& p){
    const QColor ice(0x9edbff),blue(0x75c7ff),text(0xf0f6fc),muted(0xbcc9d7);
    auto point=[&](P3 pos){
        auto q=model.camera().map(pos);
        return QPointF(q.x()*width()/raster.width(),q.y()*height()/raster.height());
    };
    const auto& live=model.motion();
    std::array<bool,25> sounding{};
    int voices=0,current=0;bool bending=false;
    for(int i=0;i<6;++i){
        const auto& r=live.at(i).source;
        if(!r.active)continue;
        ++voices;sounding[r.fret]=true;
        if(!bending||std::abs(r.bend)>.03){current=i;bending=std::abs(r.bend)>.03;}
    }
    if(zoomed){
        const float side=std::clamp(width()*.036f,30.f,44.f);
        p.fillRect(QRectF(0,0,side,height()),QColor(0x10161d));
        p.setFont(numberFont(11));
        for(int i=0;i<6;++i){
            const auto& s=live.at(i);
            p.setPen(s.source.active?ice:muted);
            p.drawText(QRectF(0,point(s.axis[0]).y()-8,side,16),Qt::AlignCenter,QString::number(6-i));
        }
        const float top=std::max(14.,point(live.at(5).axis[0]).y()-42);
        p.setFont(numberFont(width()<900?12:14));
        auto mark=[&](int i,bool active){
            auto q=point(live.at(5).axis[i*4]);
            QRectF r(q.x()-13,top-10,26,21);
            if(active){
                p.setPen(Qt::NoPen);p.setBrush(ice);p.drawRoundedRect(r,4,4);
            }
            p.setPen(active?QColor(0x102032):muted);p.drawText(r,Qt::AlignCenter,QString::number(i));
            p.setPen(QPen(active?blue:QColor(0x8c9daa),active?1.5:1.));
            p.drawLine(QPointF(q.x(),top+13),QPointF(q.x(),q.y()-7));
        };
        for(int i:{0,3,5,7,9,12,15,17,19,21,24}){
            bool crowded=false;
            for(int j=0;j<=24;++j)if(sounding[j]&&std::abs(point(live.at(5).axis[i*4]).x()-
                    point(live.at(5).axis[j*4]).x())<32)crowded=true;
            if(!crowded)mark(i,false);
        }
        for(int j=0;j<=24;++j)if(sounding[j])mark(j,true);
    }
    if(!voices&&!(meters.warnings&2))return;
    float x=zoomed?52:23;
    const float y=height()-29.f;
    auto span=[&](QString s,QColor colour){
        p.setPen(colour);
        float w=float(p.fontMetrics().horizontalAdvance(s));
        p.drawText(QRectF(x,y-11,w+2,22),Qt::AlignLeft|Qt::AlignVCenter,s);x+=w;
    };
    p.setFont(numberFont(14));
    const auto& r=live.at(current).source;
    if(voices&&bending){
        span(QString("S%1  ").arg(6-current),muted);
        const int from=openMidi[current]+r.fret,to=int(std::lround(r.midi));
        span(pitch(from),text);
        if(from!=to){span(" → ",blue);span(pitch(to),text);}
        span(QString("  %1%2 st").arg(r.bend>=0?"+":"").arg(r.bend,0,'f',1),blue);
    }else if(voices){
        const int d=r.up?-1:1;
        p.setPen(QPen(blue,1.8,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(x+5,y-7*d),QPointF(x+5,y+7*d));
        p.drawLine(QPointF(x,y+d),QPointF(x+5,y+7*d));
        p.drawLine(QPointF(x+10,y+d),QPointF(x+5,y+7*d));x+=20;
        bool first=true;
        for(int i=0;i<6;++i){
            auto& note=live.at(i).source;
            if(!note.active)continue;
            if(!first)span(" · ",muted);
            span(pitch(int(std::lround(note.midi))),text);first=false;
        }
    }
    if(voices&&(meters.warnings&1))span("   Reduced voicing",QColor(0xffce83));
    if(meters.warnings&2)span("   Key conflict",QColor(0xffce83));
}
void Stage::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    try{
        project();
        p.setRenderHint(QPainter::SmoothPixmapTransform);p.drawImage(rect(),display);
        overlay(p);
        if(hasFocus()&&window()->testAttribute(Qt::WA_KeyboardFocusChange))ring(p,rect());
    }catch(...){
        p.fillRect(rect(),QColor(0x12161a));p.setPen(Qt::white);
        p.drawText(rect(),Qt::AlignCenter,"Cannot render the instrument");
    }
}
}
