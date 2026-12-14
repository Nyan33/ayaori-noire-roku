// SPDX-License-Identifier: AGPL-3.0-only
#include "panel.hpp"
#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainterPath>
#include <QScreen>
#include <QShowEvent>
#include <QTimer>
#include <QWindow>
#include <algorithm>
#include <stdexcept>
namespace noire::view {
namespace {
constexpr QRgb blue=0xff87cbff,white=0xffeef3f8,subtle=0xffbbc7d1;
// An original engraved four-stroke mark. It stays legible even when the OS
// has no CJK font installed. The native title uses the reading in that case.
void roku(QPainter& p,float x,float y){
    p.save();p.translate(x,y);
    QPainterPath strokes;
    strokes.moveTo(9,0);strokes.lineTo(13.1,2.1);strokes.lineTo(12,5.5);
    strokes.lineTo(10.2,5.5);strokes.closeSubpath();
    strokes.moveTo(.4,6);strokes.lineTo(18.9,6);strokes.lineTo(20,5.2);
    strokes.lineTo(22,7.5);strokes.lineTo(21.3,8.2);strokes.lineTo(1.1,8.2);strokes.closeSubpath();
    strokes.moveTo(6.6,10.5);strokes.lineTo(10,12.2);
    strokes.quadTo(6.8,17.8,1.3,21.5);strokes.lineTo(.5,20.5);
    strokes.quadTo(4.5,16.3,6.6,10.5);strokes.closeSubpath();
    strokes.moveTo(13.2,11.4);strokes.lineTo(14.1,10.6);
    strokes.quadTo(18.8,13.8,21.9,18.9);strokes.lineTo(19.2,21.2);
    strokes.quadTo(16.5,15.3,13.2,11.4);strokes.closeSubpath();
    p.fillPath(strokes.translated(0,-.8),QColor(0x090f17));
    QLinearGradient g(0,0,0,22);g.setColorAt(0,0xffd1edff);g.setColorAt(1,0xff68befe);
    p.fillPath(strokes,g);p.restore();
}
QString caption(){
    const auto symbol=QChar(0x516d);
    auto titleFont=QApplication::font("QTitleBar");
    if(QFontMetrics(titleFont).inFont(symbol))return QString::fromUtf8("Noire 六");
    return "Noire Roku";
}
class Legend final:public QWidget {
public:
    unsigned selected=0;
    explicit Legend(QWidget* parent):QWidget(parent){
        setAccessibleName("Key map, MIDI 12 to 17. Read only");setObjectName("legend");
        setFixedSize(256,220);setFocusPolicy(Qt::StrongFocus);
        for(int i=0;i<6;++i)setAccessibleDescription(accessibleDescription()+
            QString(" %1: MIDI %2, %3.").arg(switches[i]).arg(12+i).arg(techniques[i]));
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(QColor(0x1b222a));p.setPen(QPen(QColor(0x52667a),1));
        p.drawRoundedRect(QRectF(rect()).adjusted(.7,.7,-.7,-.7),5,5);
        p.setPen(QColor(white));p.setFont(label(14,650));p.drawText(16,22,"Key map");
        p.setPen(QColor(subtle));p.setFont(numberFont(12));p.drawText(207,22,"MIDI");
        horizontal(p,1,32,width()-2);
        for(int i=0;i<6;++i){
            bool on=unsigned(i)==selected;
            int y=53+i*29;
            if(on){
                p.fillRect(6,y-18,244,27,QColor(0x243f58));
                p.fillRect(6,y-18,3,27,QColor(blue));
            }
            p.setFont(numberFont(13));p.setPen(QColor(on?blue:subtle));p.drawText(16,y,switches[i]);
            p.setPen(QColor(subtle));p.drawText(220,y,QString::number(12+i));
            p.setPen(QColor(white));p.setFont(label(13,640));p.drawText(71,y,techniques[i]);
        }
    }
};
}
Panel::Panel(AyEditorHostV1 callbacks):host(callbacks),stage(host,this){
    // No retained asset pointer or borrowed GUI object after creation.
    host.asset=nullptr;host.assetBytes=0;
    setObjectName("noirePanel");setMinimumSize(800,425);
    setFocusPolicy(Qt::ClickFocus);setAttribute(Qt::WA_OpaquePaintEvent);
    auto button=[&](QString text,QString name,auto action,Style style=Style::Text,QString prefix={}){
        auto* b=new Button(text,name,this,style,prefix);
        connect(b,&QPushButton::clicked,this,action);
        return b;
    };
    full=button("Guitar","cameraGuitar",[this]{camera(false);});
    detail=button("Frets","cameraFrets",[this]{camera(true);});
    keys=button("Key map","keyMap",[this]{keyMap();},Style::KeyMap);
    legend=new Legend(this);legend->hide();
    for(unsigned i=0;i<6;++i){
        auto* b=button(techniques[i],QString("tech%1").arg(i),[this,i]{
            change(Articulation,float(i));observe();
        },Style::Technique,switches[i]);
        b->setToolTip(QString("%1 · MIDI %2. Selects the next attack; no MIDI note is written.")
            .arg(techniques[i]).arg(12+i));performance[i]=b;
    }
    strings=button("Strings","pageStrings",[this]{page(false);});
    ampPage=button("Amp","pageAmp",[this]{page(true);});
    direction=new Choice(Direction,this);legato=new Choice(Legato,this);
    direction->setToolTip("Direction of the pick on the next attack");
    legato->setToolTip("Auto connects a compatible held note on the same string, without another pick attack");
    connect(direction,&QComboBox::activated,this,[this](int v){change(Direction,float(v));});
    connect(legato,&QComboBox::activated,this,[this](int v){change(Legato,float(v));});
    amplifier=button("Amp On","param8311",[this](bool on){change(Amp,on);},Style::Switch);
    cabinet=button("Cab On","param8316",[this](bool on){change(Cab,on);},Style::Switch);
    amplifier->setToolTip("Amplifier only. Cabinet and delay remain independent.");
    cabinet->setToolTip("Cabinet filter only. Turn off Amp and Cab, then set Mix to 0 for DI.");
    auto knob=[&](Control c,const char* text,const char* hint){
        knobs[c]=new Knob(c,text,hint,host,this);
    };
    knob(Pickup,"Pickup","0%: bridge pickup. 100%: neck pickup.");
    knob(Pick,"Pick point","Position along the vibrating part of the string");
    knob(Tone,"Tone","String brightness before the amplifier");
    knob(Mute,"Palm depth","Damping for Palm Mute and Muted Power only");
    knob(Strum,"Strum","Delay in milliseconds between adjacent strings struck together");
    knob(Gain,"Gain","Drive before the amplifier tone stack");
    knob(Bass,"Bass","Amplifier low frequencies");
    knob(Mid,"Mid","Amplifier midrange");
    knob(Treble,"Treble","Amplifier high frequencies");
    knob(Time,"Time","Delay time in milliseconds");
    knob(Mix,"Mix","Amount of echo. Zero bypasses the echo contribution.");
    knob(Output,"Output","Overall level in dB. The lowest setting mutes the instrument.");
    camera(false);page(false);observe();
    setTabOrder(full,detail);setTabOrder(detail,keys);setTabOrder(keys,&stage);
    setTabOrder(&stage,performance[0]);
    setTabOrder(knobs[Strum],knobs[Gain]);
    setTabOrder(knobs[Mix],knobs[Output]);
    for(auto* item:findChildren<QWidget*>())item->installEventFilter(this);
    tick.setInterval(33);connect(&tick,&QTimer::timeout,this,[this]{observe();});
}
void Panel::change(Control id,float value){
    auto key=firstID+id;
    if(!valid(id,value)||host.edit(host.context,AY_EDIT_BEGIN,key,parameters[id])!=1)return;
    if(host.edit(host.context,AY_EDIT_SET,key,value)==1)host.edit(host.context,AY_EDIT_END,key,value);
    else host.edit(host.context,AY_EDIT_CANCEL,key,parameters[id]);
    observe();
}
void Panel::page(bool isAmp){
    showAmp=isAmp;strings->select(!isAmp);ampPage->select(isAmp);
    direction->setVisible(!showAmp);legato->setVisible(!showAmp);
    amplifier->setVisible(showAmp);cabinet->setVisible(showAmp);
    for(unsigned i=0;i<Controls;++i)if(knobs[i])
        knobs[i]->setVisible(i==Output||((i>=Gain)==showAmp));
    position();update();
}
void Panel::camera(bool isDetail){
    full->select(!isDetail);detail->select(isDetail);
    stage.closeUp(isDetail);
}
void Panel::observe(){
    for(uint32_t i=0;i<Controls;++i){
        float v=0;
        if(host.read(host.context,firstID+i,&v)!=1||!valid(i,v))continue;
        parameters[i]=v;if(knobs[i])knobs[i]->sync(v);
    }
    Meters m{};
    bool acquired=host.meters(host.context,reinterpret_cast<uint8_t*>(&m),sizeof(m))==sizeof(m)&&m.articulation<6;
    if(!acquired){m={};m.articulation=unsigned(parameters[Articulation]);}
    stage.sync(m);
    technique=m.articulation;
    for(unsigned i=0;i<6;++i)performance[i]->select(i==technique);
    auto* overlay=static_cast<Legend*>(legend);
    if(overlay->selected!=technique){overlay->selected=technique;overlay->update();}
    direction->setCurrentIndex(int(parameters[Direction]));legato->setCurrentIndex(int(parameters[Legato]));
    auto toggle=[](Button* sw,bool on,const QString& name){
        QString text=name+(on?" On":" Off");
        if(sw->text()!=text){sw->setText(text);sw->setAccessibleName(text);}
        sw->select(on);
    };
    toggle(amplifier,parameters[Amp]>0,"Amp");toggle(cabinet,parameters[Cab]>0,"Cab");
    knobs[Mute]->highlight(technique==1||technique==4);
    knobs[Gain]->highlight(parameters[Amp]>0);
    const bool direct=!parameters[Amp]&&!parameters[Cab]&&!parameters[Mix];
    if(property("direct").toBool()!=direct){setProperty("direct",direct);update();}
}
void Panel::keyMap(){
    if(!legend->isHidden()){closeMap();return;}
    keys->select(true);legend->show();legend->raise();legend->setFocus(Qt::OtherFocusReason);
}
void Panel::closeMap(){
    if(!legend->isHidden()){legend->hide();keys->select(false);}
}
bool Panel::eventFilter(QObject* o,QEvent* e){
    if(legend&&!legend->isHidden()){
        if(e->type()==QEvent::KeyPress&&static_cast<QKeyEvent*>(e)->key()==Qt::Key_Escape){
            closeMap();keys->setFocus();return true;
        }
        if(o!=keys&&o!=legend&&(e->type()==QEvent::MouseButtonPress||e->type()==QEvent::FocusIn))closeMap();
    }
    return QWidget::eventFilter(o,e);
}
void Panel::keyPressEvent(QKeyEvent* e){
    if(e->key()==Qt::Key_Escape){cancel();return;}
    QWidget::keyPressEvent(e);
}
void Panel::cancel(){
    closeMap();stage.stop();
    for(auto* k:knobs)if(k)k->cancel();
}
void Panel::showEvent(QShowEvent* e){QWidget::showEvent(e);position();observe();tick.start();}
void Panel::hideEvent(QHideEvent* e){tick.stop();cancel();QWidget::hideEvent(e);}
void Panel::resizeEvent(QResizeEvent*){position();}
void Panel::position(){
    const int w=width(),h=height();
    const float t=std::min(std::clamp((w-800)/160.f,0.f,1.f),std::clamp((h-520)/80.f,0.f,1.f));
    auto blend=[&](int a,int b){return int(std::lround(a+(b-a)*t));};
    header=blend(51,56);deck=blend(185,205);bar=blend(57,63);edge=blend(17,21);
    const int y=h-deck;
    const int cw=blend(76,86),bh=blend(31,33);
    full->setGeometry(w/2-cw-2,(header-bh)/2,cw,bh);
    detail->setGeometry(w/2+2,(header-bh)/2,cw,bh);
    keys->setGeometry(w-edge-132,(header-bh)/2,132,bh);
    legend->move(w-edge-legend->width(),keys->geometry().bottom()+4);
    stage.setGeometry(0,header,w,y-bar-header);
    const int gap=blend(5,6),big=blend(13,20),tw=w-edge*2-gap*4-big;
    for(int i=0;i<6;++i){
        int x=edge+i*tw/6+(i%3)*gap+(i>=3?2*gap+big:0);
        performance[i]->setGeometry(x,y-bar+10,(i+1)*tw/6-i*tw/6,bar-20);
    }
    int up=y+blend(11,14);
    strings->setGeometry(edge,up,cw,31);ampPage->setGeometry(edge+cw+4,up,cw,31);
    outputX=w-blend(130,152);
    int sx=edge+2*cw+blend(64,82);
    direction->setGeometry(sx+38,up,112,31);legato->setGeometry(sx+242,up,86,31);
    amplifier->setGeometry(sx-39,up,99,31);cabinet->setGeometry(sx+68,up,99,31);
    int row=y+blend(55,64);
    auto arrange=[&](std::initializer_list<Control> group){
        int n=0,count=int(group.size()),span=outputX-edge+1;
        for(auto index:group){
            int x=edge+n*span/count;++n;
            knobs[index]->setGeometry(x,row,edge+n*span/count-x,deck-(row-y)-12);
        }
    };
    arrange({Pickup,Pick,Tone,Mute,Strum});arrange({Gain,Bass,Mid,Treble,Time,Mix});
    knobs[Output]->setGeometry(outputX+4,row,w-outputX-8,deck-(row-y)-12);
}
void Panel::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    int w=width(),y=height()-deck;
    gradient(p,QRect(0,0,w,header),0xff383f49,0xff20252c);
    horizontal(p,0,header-2,w);
    QFont logo;logo.setFamilies({"Georgia","DejaVu Serif","Noto Serif"});
    logo.setItalic(true);logo.setPixelSize(27);logo.setWeight(QFont::Bold);
    p.setFont(logo);p.setPen(QColor(white));p.drawText(edge+34,header/2+10,"Noire");
    int word=edge+34+p.fontMetrics().horizontalAdvance("Noire")+8;
    roku(p,word+1,header/2-10.5f);
    p.save();p.translate(edge,header*.5);p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xe4f4ff));p.drawPolygon(QPolygonF{{0,11},{8,-9},{18,-16},{10,3}});
    p.setBrush(QColor(0x65bafa));p.drawPolygon(QPolygonF{{7,16},{15,-3},{25,-10},{17,9}});
    p.restore();
    gradient(p,QRect(0,y-bar,w,bar),0xff343b46,0xff1d2229);
    p.fillRect(0,y-bar,w,1,QColor(0x4b5560));
    gradient(p,QRect(0,y,w,deck),0xff373e47,0xff1b2027);
    gradient(p,QRect(0,y,w,19),0xff4a535e,0xff353c45);
    horizontal(p,0,y,w);
    const int line=knobs[Output]->y()-3;
    horizontal(p,edge,line,outputX-edge-14);
    p.fillRect(outputX,y+15,1,deck-30,QColor(0x10151a));p.fillRect(outputX+1,y+15,1,deck-30,QColor(0x464f58));
    p.setFont(label(13,620));p.setPen(QColor(subtle));
    if(!showAmp){
        p.drawText(direction->geometry().translated(-80,0).adjusted(0,0,-43,0),Qt::AlignVCenter|Qt::AlignRight,"Picking");
        p.drawText(legato->geometry().translated(-79,0).adjusted(0,0,-19,0),Qt::AlignVCenter|Qt::AlignRight,"Legato");
    }else{
        int divider=knobs[Time]->x(),x=(divider+outputX)/2;
        p.drawText(QRect(x-48,cabinet->y(),96,31),Qt::AlignCenter,"Delay");
        p.fillRect(divider,line+14,1,height()-line-27,QColor(0x171c22));
        p.fillRect(divider+1,line+14,1,height()-line-27,QColor(0x444b54));
        p.setPen(QColor(0x778490));
        p.drawLine(x-67,cabinet->y()+15,x-34,cabinet->y()+15);
        p.drawLine(x+34,cabinet->y()+15,x+67,cabinet->y()+15);
    }
    const int cx=(outputX+w)/2,cy=strings->y()+15;
    if(property("direct").toBool()){
        p.setPen(QColor(blue));p.drawText(QRect(cx-30,cy-15,60,30),Qt::AlignCenter,"DI");
    }else{
        for(int i=-15;i<=15;i+=6){
            p.setPen(QPen(QColor(0x535f68),3,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(cx+i,cy-4,cx+i,cy+7);
            p.setPen(QPen(QColor(0x0d1217),3.4,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(cx+i,cy-5,cx+i,cy+6);
        }
    }
}
Editor::Editor(AyEditorHostV1 callbacks):panel(new ::noire::view::Panel(callbacks)){
    setObjectName("NoireSixEditor");setWindowTitle(caption());setAccessibleName(QString::fromUtf8("Noire 六"));
    setAttribute(Qt::WA_QuitOnClose,false);setAttribute(Qt::WA_DeleteOnClose,false);
    setFrameShape(QFrame::NoFrame);setMinimumSize(380,310);
    setWidgetResizable(true);setWidget(panel);
    auto desktop=screen()->availableGeometry().size();
    auto available=desktop-QSize(30,64);
    if(desktop.width()>=800)available.setWidth(std::max(800,available.width()));
    resize(QSize(960,600).boundedTo(available).expandedTo(minimumSize()));
}
bool Editor::event(QEvent* e){
    if(e->type()==QEvent::WindowDeactivate||e->type()==QEvent::Close)panel->cancel();
    return QScrollArea::event(e);
}
}
