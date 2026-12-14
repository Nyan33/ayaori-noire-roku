// SPDX-License-Identifier: AGPL-3.0-only
#include "controls.hpp"
#include <QApplication>
#include <QComboBox>
#include <QDoubleValidator>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QStyle>
#include <QToolTip>
#include <algorithm>
#include <numbers>
namespace noire::view {
namespace {
constexpr QRgb blue=0xff87cbff,white=0xffeef3f8,subtle=0xffbbc7d1;
QString plain(float x,int places=1){
    const QString v=QString::number(x,'f',places);
    return v.endsWith(".0")?v.left(v.size()-2):v;
}
void arrow(QPainter& p,QPointF c){
    p.setPen(QPen(QColor(subtle),1.6,Qt::SolidLine,Qt::RoundCap));
    p.drawPolyline(QPolygonF{c+QPointF(-4,-2),c+QPointF(0,1.5),c+QPointF(4,-2)});
}
void well(QPainter& p,QRectF r,bool on,bool hover,bool pressed){
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(0x55,0x60,0x6a));p.setPen(Qt::NoPen);
    p.drawRoundedRect(r.translated(0,1.1),5,5);
    p.setBrush(on?QColor(0x091421):QColor(0x101419));p.setPen(QPen(QColor(0x06080c),1));
    p.drawRoundedRect(r,4.5,4.5);
    QLinearGradient g(0,1,0,r.bottom()-1);
    if(pressed||on){
        g.setColorAt(0,0xff05090e);g.setColorAt(.46,0xff162432);g.setColorAt(1,0xff244d76);
    }else{
        g.setColorAt(0,hover?0xff768797:0xff5e6d7d);g.setColorAt(.20,hover?0xff556474:0xff475260);
        g.setColorAt(.94,hover?0xff273340:0xff20262f);g.setColorAt(1,0xff121920);
    }
    p.setBrush(g);p.setPen(QPen(QColor(on?0x316c9d:0x15191e),.7));p.drawRoundedRect(r.adjusted(1,1,-1,-1),3.7,3.7);
    if(on){
        p.setPen(QPen(QColor(blue),1.8,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(r.width()*.24,r.bottom()-1.6),QPointF(r.width()*.76,r.bottom()-1.6));
    }
}
}
QFont label(int px,int weight){
    QFont f;f.setFamilies({"Inter","Segoe UI","Noto Sans","DejaVu Sans"});
    f.setPixelSize(px);f.setWeight(QFont::Weight(weight));return f;
}
QFont numberFont(int px){
    QFont f;f.setFamilies({"Cascadia Mono","Consolas","DejaVu Sans Mono","monospace"});
    f.setPixelSize(px);return f;
}
void gradient(QPainter& p,QRectF r,QColor a,QColor b){
    QLinearGradient g(r.topLeft(),r.bottomLeft());g.setColorAt(0,a);g.setColorAt(1,b);p.fillRect(r,g);
}
void horizontal(QPainter& p,int x,int y,int w){
    p.fillRect(x,y,w,1,QColor(0x10151a));p.fillRect(x,y+1,w,1,QColor(0x48515b));
}
void ring(QPainter& p,QRectF r){
    p.setPen(QPen(QColor(white),1.2,Qt::DashLine));p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(r.adjusted(4,4,-4,-4),4,4);
}
Button::Button(QString title,QString name,QWidget* parent,Style type,QString key):
        QPushButton(title,parent),facet(type),prefix(key){
    setObjectName(name);setAccessibleName(prefix.isEmpty()?title:prefix+" "+title);
    setCheckable(true);setFocusPolicy(Qt::StrongFocus);setAttribute(Qt::WA_Hover);
    setAutoDefault(false);
}
void Button::select(bool state){if(isChecked()!=state)setChecked(state);}
void Button::keyPressEvent(QKeyEvent* e){
    if(e->key()==Qt::Key_Enter||e->key()==Qt::Key_Return){click();return;}
    QPushButton::keyPressEvent(e);
}
void Button::paintEvent(QPaintEvent*){
    QPainter p(this);const bool on=isChecked();
    const QRectF r=QRectF(rect()).adjusted(.7,.7,-.7,-1.7);
    well(p,r,on,underMouse(),isDown());
    int px=facet==Style::Technique?(width()<136?12:14):13;
    QFont title=label(px,650);
    const auto key=numberFont(px-1);const QFontMetricsF km(key);
    const float lead=prefix.isEmpty()?0:float(km.horizontalAdvance(prefix))+8;
    const auto room=width()-lead-(facet==Style::Switch?26:facet==Style::KeyMap?52:14);
    while(QFontMetricsF(title).horizontalAdvance(text())>room&&px>10)title=label(--px,640);
    const bool lamp=facet==Style::Switch;
    const float content=float(QFontMetricsF(title).horizontalAdvance(text()))+lead+(lamp?16:0);
    float x=(width()-content)*.5f,y=isDown()?1:0;
    const int mid=height()/2;
    if(facet==Style::KeyMap){
        p.setPen(Qt::NoPen);p.setBrush(QColor(subtle));p.drawRoundedRect(QRectF(13,mid-6,19,12),2,2);
        for(int i=0;i<3;++i)p.fillRect(QRectF(16+5*i,mid-6,2.4,8),QColor(0x1b262f));
        arrow(p,{width()-15.,double(mid)});x+=4;
    }
    if(lamp){
        p.setPen(QPen(QColor(0x080f16),1));p.setBrush(QColor(on?0x53baff:0x565e68));p.drawEllipse(QPointF(x+5,mid),3.8,3.8);
        if(on){p.setBrush(Qt::white);p.setPen(Qt::NoPen);p.drawEllipse(QPointF(x+4,mid-1),1.2,1.2);}
        x+=16;
    }
    if(!prefix.isEmpty()){
        p.setFont(key);p.setPen(QColor(on?blue:subtle));p.drawText(QRectF(x,y,lead,height()-1),Qt::AlignVCenter|Qt::AlignLeft,prefix);x+=lead;
    }
    p.setFont(title);p.setPen(QColor(on&&facet==Style::Text?0xffabd9ff:white));
    p.drawText(QRectF(x,y,width()-x,height()-1),Qt::AlignVCenter|Qt::AlignLeft,text());
    if(hasFocus()&&focusPolicy()!=Qt::NoFocus&&window()->testAttribute(Qt::WA_KeyboardFocusChange))ring(p,r);
}
Choice::Choice(Control index,QWidget* parent):QComboBox(parent){
    addItems(QString::fromUtf8(specs[index].labels).split('|'));
    setObjectName(QString("param%1").arg(firstID+index));
    setAccessibleName(QString::fromUtf8(specs[index].name));setFocusPolicy(Qt::StrongFocus);
    setFont(label(13,600));
    setStyleSheet("QAbstractItemView {background:#151c24; color:#f1f5f8; selection-background-color:#25537b; padding:3px; border:1px solid #63717c;} QAbstractItemView::item {height:29px;}");
}
void Choice::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    QRectF r=QRectF(rect()).adjusted(.7,.7,-.7,-1.7);
    p.setPen(Qt::NoPen);p.setBrush(QColor(0x49525b));p.drawRoundedRect(r.translated(0,1.2),4,4);
    p.setBrush(QColor(underMouse()?0x232e39:0x181f27));p.setPen(QPen(QColor(0x070b0f),1.3));p.drawRoundedRect(r,4,4);
    p.setPen(QColor(white));p.setFont(label(width()<90?12:13,600));
    p.drawText(r.adjusted(11,0,-18,0),Qt::AlignVCenter|Qt::AlignLeft,currentText());
    arrow(p,QPointF(width()-14,height()*.5));
    if(hasFocus())ring(p,r);
}
void Choice::wheelEvent(QWheelEvent* e){if(hasFocus())QComboBox::wheelEvent(e);else e->ignore();}

Knob::Knob(Control i,QString text,QString help,AyEditorHostV1& callbacks,QWidget* parent):
        QSlider(Qt::Vertical,parent),parameter(i),title(text),host(callbacks) {
    setRange(int(low()),int(high()));setSingleStep(1);setPageStep(10);
    setObjectName(QString("param%1").arg(firstID+parameter));
    setAccessibleName(QString::fromUtf8(specs[parameter].name));setFocusPolicy(Qt::StrongFocus);
    setToolTip(help+"\nDrag vertically · Shift for fine adjustment · Double-click to type");
    setAttribute(Qt::WA_Hover);
    current=specs[i].initial;sync(current);
    connect(this,&QSlider::valueChanged,this,[this](int v){if(!active)oneEdit(float(v));});
}
int Knob::decimals()const{return parameter==Time?0:1;}
float Knob::step(bool fine)const{
    if(parameter==Time)return fine?1.f:5.f;
    if(parameter==Strum||parameter==Output)return fine?.1f:.5f;
    return fine?.1f:1.f;
}
QString Knob::display()const{
    if(parameter==Output&&current<=low())return "Mute";
    auto d=plain(current,decimals());
    if(parameter==Time||parameter==Strum)return d+" ms";
    if(parameter==Output)return d+" dB";
    if(parameter==Pickup)return d+"% neck";
    return d+"%";
}
void Knob::sync(float v){
    if(active||!valid(parameter,v))return;
    if(current!=v||value()!=int(std::lround(v))||accessibleDescription().isEmpty()){
        current=v;
        QSignalBlocker blocker(this);setValue(int(std::lround(v)));setAccessibleDescription(display());update();
    }
}
void Knob::highlight(bool on){if(hot!=on){hot=on;update();}}
bool Knob::emitChange(uint32_t gesture,float v){
    return host.edit(host.context,gesture,firstID+parameter,v)==1;
}
void Knob::moveTo(float v){
    if(v==current||!active||!emitChange(AY_EDIT_SET,v))return;
    active=false;sync(v);active=true;
}
void Knob::oneEdit(float v){
    v=std::clamp(v,low(),high());
    if(active||v==current||!emitChange(AY_EDIT_BEGIN,current))return;
    previous=current;active=true;moveTo(v);end(current!=v);
}
void Knob::end(bool cancelGesture){
    if(!active)return;
    const bool ok=emitChange(cancelGesture?AY_EDIT_CANCEL:AY_EDIT_END,cancelGesture?previous:current);
    active=false;
    if(cancelGesture||!ok)sync(previous);
    unsetCursor();update();
}
void Knob::cancel(){end(true);leaveNumber(false);}
void Knob::mousePressEvent(QMouseEvent* e){
    if(e->button()!=Qt::LeftButton||active)return;
    if(e->modifiers()&Qt::ControlModifier){oneEdit(specs[parameter].initial);return;}
    if(e->position().y()>height()-25){enterNumber();return;}
    if(!emitChange(AY_EDIT_BEGIN,current))return;
    previous=current;active=true;start=e->globalPosition().toPoint();setCursor(Qt::SizeVerCursor);update();
}
void Knob::mouseMoveEvent(QMouseEvent* e){
    if(!active)return;
    bool fine=e->modifiers()&Qt::ShiftModifier;
    auto delta=start.y()-e->globalPosition().y();
    const float s=fine&&parameter!=Time?.1f:step(fine);
    const auto v=previous+(high()-low())*float(delta)/(fine?1800:180);
    moveTo(std::clamp(std::round(v/s)*s,low(),high()));
}
void Knob::mouseReleaseEvent(QMouseEvent* e){if(e->button()==Qt::LeftButton)end(false);}
void Knob::mouseDoubleClickEvent(QMouseEvent* e){
    if(e->button()==Qt::LeftButton){end(true);enterNumber();}
}
void Knob::focusOutEvent(QFocusEvent* e){end(true);QSlider::focusOutEvent(e);}
void Knob::hideEvent(QHideEvent* e){cancel();QSlider::hideEvent(e);}
void Knob::keyPressEvent(QKeyEvent* e){
    const float delta=step(e->modifiers()&Qt::ShiftModifier);
    switch(e->key()){
    case Qt::Key_Up:case Qt::Key_Right:oneEdit(current+delta);return;
    case Qt::Key_Down:case Qt::Key_Left:oneEdit(current-delta);return;
    case Qt::Key_PageUp:oneEdit(current+10*delta);return;
    case Qt::Key_PageDown:oneEdit(current-10*delta);return;
    case Qt::Key_Home:oneEdit(low());return;
    case Qt::Key_End:oneEdit(high());return;
    case Qt::Key_Backspace:oneEdit(specs[parameter].initial);return;
    case Qt::Key_Enter:case Qt::Key_Return:enterNumber();return;
    case Qt::Key_Escape:cancel();return;
    default:QWidget::keyPressEvent(e);
    }
}
void Knob::wheelEvent(QWheelEvent* e){
    if(!hasFocus()||!e->angleDelta().y()){e->ignore();return;}
    oneEdit(current+step(e->modifiers()&Qt::ShiftModifier)*(e->angleDelta().y()>0?1:-1));e->accept();
}
void Knob::enterNumber(){
    end(true);
    if(!field){
        field=new QLineEdit(this);field->setObjectName("numeric");field->setAlignment(Qt::AlignCenter);
        field->setAccessibleName(title);field->setMaxLength(10);field->setFont(numberFont(13));
        field->setStyleSheet("QLineEdit {background:#0e151d;color:#eef8ff;border:1px solid #73bfff;border-radius:4px;}");
        field->installEventFilter(this);field->hide();
    }
    field->setGeometry((width()-84)/2,height()-28,84,26);field->setText(plain(current,decimals()));
    field->show();field->setFocus(Qt::OtherFocusReason);field->selectAll();
}
void Knob::leaveNumber(bool apply){
    if(!field||field->isHidden())return;
    if(apply){
        bool ok=false;
        auto v=field->text().trimmed().replace(',','.').toFloat(&ok);
        if(!ok||!valid(parameter,v)){
            field->selectAll();QToolTip::showText(field->mapToGlobal(QPoint(0,0)),
                QString("%1 to %2").arg(low()).arg(high()),field);return;
        }
        oneEdit(v);
    }
    field->hide();setFocus(Qt::OtherFocusReason);
}
bool Knob::eventFilter(QObject* o,QEvent* ev){
    if(o==field&&ev->type()==QEvent::KeyPress){
        const auto key=static_cast<QKeyEvent*>(ev)->key();
        if(key==Qt::Key_Return||key==Qt::Key_Enter||key==Qt::Key_Escape){
            leaveNumber(key!=Qt::Key_Escape);return true;
        }
    }
    if(o==field&&ev->type()==QEvent::FocusOut&&!field->isHidden())field->hide();
    return QSlider::eventFilter(o,ev);
}
namespace {
// A lathed, face-on encoder. Every circular contour and every tick uses the
// same spindle. The lower shade is a panel contact shadow, not another cap.
const QImage& encoder(){
    static const QImage face=[]{
        constexpr int N=320;
        QImage tile(N,N,QImage::Format_ARGB32_Premultiplied);
        tile.fill(0);
        const auto band=[](float d,float w){d/=w;return 1.f/(1.f+d*d);};
        const auto blend=[](float a,float b,float t){return a+(b-a)*t;};
        auto channel=[](float v){return std::clamp(int(v+.5f),0,255);};
        auto px=tile.bits();
        if(!px)return tile;
        for(int j=0;j<N;++j)for(int i=0;i<N;++i){
            const float x=(i+.5f-N*.5f)/128,y=(j+.5f-N*.5f)/128;
            const float r=std::sqrt(x*x+y*y),a=std::atan2(y,x);
            const float top=std::clamp(.5f-.36f*x/std::max(.01f,r)-.32f*y/std::max(.01f,r),0.f,1.f);
            const float highlight=band(x*.45f+y*.87f+.68f,.24f);
            float lum=0,alpha=255;
            if(r>1.035f){
                // Soft shadow under the circular instrument socket.
                float shadow=std::sqrt(x*x+(y-.035f)*(y-.035f));
                alpha=std::clamp((1.20f-shadow)*850.f,0.f,150.f);
                alpha*=alpha/150.f;
                lum=4;
            }else if(r>1.006f){
                lum=blend(70,13,top);
            }else if(r>.964f){
                lum=blend(7,15,top);
            }else if(r>.834f){
                // Diamond-cut vertical ribs equally spaced around the body.
                float n=std::cos(a*68),rough=.5f+.5f*n;
                float bevel=band(r-.946f,.018f);
                lum=(13+top*11)+(11+top*32)*rough+bevel*(12+top*28)*rough;
                if(r<.856f)lum*=.68f;
            }else if(r>.814f){
                lum=blend(16,54,top);
            }else if(r>.757f){
                lum=blend(33,116,top)+band(r-.79f,.016f)*blend(10,66,top);
            }else if(r>.741f){
                lum=blend(19,53,top);
            }else{
                float brushed=std::sin(r*407)*.74f;
                lum=51-10*y-4*x+highlight*13+brushed+4*std::cos(2*a+.72f)*r;
                lum+=band(r-.723f,.021f)*top*14;
            }
            const auto argb=qRgba(channel(lum*.90f),channel(lum*1.03f),channel(lum*1.18f),channel(alpha));
            reinterpret_cast<QRgb*>(px)[j*N+i]=qPremultiply(argb);
        }
        return tile;
    }();
    return face;
}
}
void Knob::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const float v=(current-low())/(high()-low());
    const bool hover=underMouse()||active||hot;
    const bool large=height()>=126;
    const int px=large?14:13;
    p.setFont(label(px,650));p.setPen(QColor(hover?blue:white));
    p.drawText(QRectF(0,4,width(),25),Qt::AlignCenter,title);
    p.setFont(numberFont(px-1));p.setPen(QColor(hover?blue:0xffd3dce6));
    p.drawText(QRectF(0,height()-27,width(),22),Qt::AlignCenter,display());
    p.save();
    const float ratio=devicePixelRatioF();
    p.translate(std::round(width()*.5f*ratio)/ratio,std::round(height()*.5f*ratio)/ratio);
    const float radius=std::clamp((height()-45)*.34f,24.f,29.f);
    p.scale(radius/29.f,radius/29.f);
    auto point=[](double t,double radius){
        auto a=std::numbers::pi*(-.75+t*1.5);
        return QPointF(std::sin(a)*radius,-std::cos(a)*radius);
    };
    constexpr double side=29.*1.25;
    p.drawImage(QRectF(-side,-side,2*side,2*side),encoder());
    for(int i=0;i<=24;++i){
        double t=i/24.;
        bool major=i%4==0;
        p.setPen(QPen(QColor(t<=v?blue:0xff8694a2),major?1.9:1.26,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(point(t,32),point(t,major?37:34.2));
    }
    // A recessed inlay fixed to a radius of the actual spindle.
    p.setPen(QPen(QColor(0x0b1219),4.8,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(point(v,8.5),point(v,19.65));
    p.setPen(QPen(QColor(0x95d7ff),2.95,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(point(v,8.7),point(v,19.45));
    p.setPen(QPen(QColor(0xe4f6ff),1.1,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(point(v,9),point(v,19.1));
    p.restore();
    if(hasFocus())ring(p,rect());
}
}
