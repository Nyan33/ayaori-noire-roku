// SPDX-License-Identifier: AGPL-3.0-only
#include "local.hpp"
#include "events.hpp"
#include "sdk/ayeditor.h"
#include <QApplication>
#include <QAbstractButton>
#include <QByteArray>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QScrollArea>
#include <QScreen>
#include <QScrollBar>
#include <QSlider>
#include <QTest>
#include <QWidget>
#include <cstring>
using namespace demo;
namespace {
struct Host {
    const AyPluginV2* processor;
    const AyTelemetryV1* telemetry;
    void* instance;
    uint64_t frame=0;
    uint32_t editID=0,preview=0,lastPitch=0;
    float saved=0,peakSeen=0;
    int mistakes=0,begun=0,changed=0,accepted=0,aborted=0,onCount=0,offCount=0;
    explicit Host(LocalModule& mod){
        processor=mod.find<AyEntryV2>("ayaori_plugin_v2")(2);
        telemetry=mod.find<AyTelemetryEntryV1>("ayaori_telemetry_v1")(1);
        check(processor&&telemetry,"bad entries");
        instance=processor->create(48000);
        check(instance,"create audio");
    }
    ~Host(){processor->destroy(instance);}
    void perform(uint32_t n,Score e={}){
        while(n){
            std::array<float,512> audio;
            auto size=std::min(n,256u);
            AyBlockV2 b{sizeof(AyBlockV2),size,frame,nullptr,audio.data(),e.data(),uint32_t(e.size()),0};
            check(processor->process(instance,&b)==AY_OK,"host process");
            for(unsigned k=0;k<2*size;++k)peakSeen=std::max(peakSeen,std::abs(audio[k]));
            frame+=size;n-=size;e.clear();
        }
    }
    std::vector<uint8_t> save(){
        auto size=processor->save(instance,nullptr,0);
        std::vector<uint8_t> patch(size);
        check(size==156&&processor->save(instance,patch.data(),size)==size,"save editor preset");
        return patch;
    }
    std::vector<float> take(){
        processor->reset(instance);
        auto result=play({on(0,39,42,110),off(7100,39)},24000,197,[&](auto start,float* out,auto n,auto events){
            AyBlockV2 b{sizeof(AyBlockV2),n,start,nullptr,out,events.data(),uint32_t(events.size()),0};
            check(processor->process(instance,&b)==AY_OK,"editor render");
        });
        frame=24000;
        check(peak(result)>.0005&&peak(result)<=1,"preset failed to sound");
        return result;
    }
    Meters data()const{
        Meters m{};
        check(telemetry->capture(instance,reinterpret_cast<uint8_t*>(&m),sizeof(m))==sizeof(m),"host snapshot");
        return m;
    }
    float param(uint32_t id){
        float v=0;check(processor->get(instance,id,&v)==AY_OK,"read parameter");return v;
    }
    static int32_t read(void* c,uint32_t id,float* value){
        auto* h=static_cast<Host*>(c);
        return h->processor->get(h->instance,id,value)==AY_OK;
    }
    static int32_t edit(void* c,uint32_t op,uint32_t id,float value){
        auto* h=static_cast<Host*>(c);
        if(op==AY_EDIT_BEGIN&&h->editID==0){
            ++h->begun;h->editID=id;h->saved=h->param(id);return 1;
        }
        if(id==h->editID&&op==AY_EDIT_SET){
            ++h->changed;return h->processor->set(h->instance,id,value)==AY_OK;
        }
        if(id==h->editID&&(op==AY_EDIT_END||op==AY_EDIT_CANCEL)){
            if(op==AY_EDIT_CANCEL){++h->aborted;h->processor->set(h->instance,id,h->saved);}
            else ++h->accepted;
            h->editID=0;return 1;
        }
        ++h->mistakes;return 0;
    }
    static int32_t audition(void* c,uint32_t id,uint32_t midi,float velocity){
        auto* h=static_cast<Host*>(c);
        if(!h->preview&&id&&velocity>0){
            ++h->onCount;h->preview=id;h->lastPitch=midi;h->perform(800,{on(0,1000000000+id,midi,int(std::lround(velocity*127)))});return 1;
        }
        if(id==h->preview&&!velocity){
            ++h->offCount;h->preview=0;h->perform(500,{off(0,1000000000+id)});return 1;
        }
        ++h->mistakes;return 0;
    }
    static uint32_t meters(void* c,uint8_t* out,uint32_t capacity){
        auto* h=static_cast<Host*>(c);return h->telemetry->capture(h->instance,out,capacity);
    }
    AyEditorHostV1 callbacks(const QByteArray& asset){
        return {1,sizeof(AyEditorHostV1),this,read,edit,audition,meters,
            reinterpret_cast<const uint8_t*>(asset.constData()),uint32_t(asset.size()),0};
    }
};
QWidget* window(){
    for(auto* w:QApplication::topLevelWidgets())if(w->objectName()=="NoireSixEditor")return w;
    return nullptr;
}
}
int main(int argc,char** argv)try{
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    check(argc>=2,"pass local package dir");
    QDir package(QString::fromLocal8Bit(argv[1]));
    QFile file(package.filePath("resources/noire-six/NoireSix.glb"));
    check(file.open(QIODevice::ReadOnly),"mesh");
    auto data=file.readAll();
    auto path=std::filesystem::path(argv[1]);
    LocalModule audio(path/MODULE_NAME);
    LocalModule ui(path/EDITOR_NAME);
    auto entry=ui.find<AyEditorEntryV1>("ayaori_editor_v1");
    auto* a=entry(1);
    check(!entry(0)&&!entry(2)&&a&&a->abi==1&&a->size==sizeof(AyEditorV1)&&a->meterBytes==256,"UI ABI");
    Host host(audio);
    check(std::strcmp(a->id,host.processor->id)==0,"identity");
    auto callbacks=host.callbacks(data);
    auto bad=callbacks;
    bad.assetBytes-=1;
    check(!a->create(&bad)&&!a->create(nullptr)&&!a->show(nullptr)&&!a->visible(nullptr),"invalid inputs");
    bad=callbacks;bad.preview=nullptr;check(!a->create(&bad),"missing preview");
    auto* handle=a->create(&callbacks);
    check(handle&&!a->visible(handle),"editor creation");
    data.fill(0);data.clear(); // borrowed asset expired
    check(a->show(handle)&&a->visible(handle),"open");
    auto* w=window();check(w,"no editor");
    QTest::qWait(42);
    std::cout<<"Caption "<<w->windowTitle().toStdString()<<std::endl;
    if(qEnvironmentVariableIsSet("NOIRE_CHECK_GEOMETRY")){
        check(w->windowTitle()==QString::fromUtf8("Noire 六")||w->windowTitle()=="Noire Roku","native caption");
        check(w->accessibleName()==QString::fromUtf8("Noire 六"),"accessible brand");
    }
    const qreal displayRatio=w->devicePixelRatioF();
    const auto desktop=w->screen()->availableGeometry().size();
    auto* viewport=qobject_cast<QScrollArea*>(w);
    if(qEnvironmentVariableIsSet("NOIRE_CHECK_GEOMETRY")&&desktop.width()>=800&&desktop.height()>=490)
        check(!viewport->horizontalScrollBar()->isVisible(),"default horizontal scroll");
    w->resize(960,600);w->activateWindow();QTest::qWait(50);
    auto widget=[&](QString id){
        auto* o=w->findChild<QWidget*>(id);check(o,id.toStdString().c_str());return o;
    };
    auto button=[&](QString id){
        auto* b=qobject_cast<QAbstractButton*>(widget(id));check(b,"button");return b;
    };
    auto click=[&](QString id){
        auto* c=widget(id);check(c->isVisible(),"hidden action");QTest::mouseClick(c,Qt::LeftButton);
    };
    auto snap=[&](QString fileName){
        QTest::qWait(48);
        auto shown=w->grab();
        check(!shown.isNull(),"widget capture");
        if(argc>2){
            QDir out(QString::fromLocal8Bit(argv[2]));
            check(shown.save(out.filePath(fileName+".png")),"write shot");
            int h=w->height()==520?185:205;
            check(w->grab(QRect(0,w->height()-h,w->width(),h)).save(out.filePath(fileName+"-deck.png")),"write deck");
        }
    };
    host.perform(3800,{on(0,10,16),on(0,11,42)});
    check(active(host.data())==3,"missing triad");
    snap("Noire-Six-Strings");
    auto checkGrid=[&](bool amp){
        auto* output=widget("param8301");
        check(output->isVisible()&&output->width()>95,"output visible");
        const auto row=output->geometry();
        const auto parent=output->parentWidget()->rect();
        for(int id:{8301,8302,8303,8304,8305,8306,8312,8313,8314,8315,8317,8318}){
            auto* control=widget(QString("param%1").arg(id));
            if(id!=8301&&amp!=(id>8311)){check(!control->isVisible(),"stale control");continue;}
            check(control->isVisible()&&parent.contains(control->geometry())&&
                  control->y()==row.y()&&control->height()==row.height(),"dial row mismatch");
        }
        check(!viewport->horizontalScrollBar()->isVisible()&&!viewport->verticalScrollBar()->isVisible(),
              "unexpected scrollbar in supported geometry");
        for(int i=0;i<6;++i)check(parent.contains(widget(QString("tech%1").arg(i))->geometry()),"technique clipped");
    };
    checkGrid(false);
    auto* stage=widget("instrument");
    std::cout<<"Editor: "<<stage->property("renderer").toString().toStdString()<<std::endl;
    if(qEnvironmentVariableIsSet("NOIRE_REQUIRE_GL"))check(stage->property("renderer").toString().startsWith("OpenGL"),"GL disabled");
    check(button("tech4")->isChecked(),"latch not reflected");
    auto* neck=widget("param8302");
    neck->setFocus();
    QTest::keyClick(neck,Qt::Key_Right);
    check(host.param(8302)==21&&host.accepted==1,"knob key");
    int before=host.accepted;
    const auto middle=neck->rect().center();
    QTest::mousePress(neck,Qt::LeftButton,Qt::NoModifier,middle);
    for(int k=1;k<=4;++k)QTest::mouseMove(neck,middle-QPoint(0,k*10));
    QTest::mouseRelease(neck,Qt::LeftButton,Qt::NoModifier,middle-QPoint(0,40));
    check(host.param(8302)>35&&host.accepted==before+1,"drag not committed once");
    float last=host.param(8302);
    QTest::mousePress(neck,Qt::LeftButton,Qt::NoModifier,middle);
    QTest::mouseMove(neck,middle+QPoint(0,20));
    QTest::keyClick(neck,Qt::Key_Escape);
    QTest::mouseRelease(neck,Qt::LeftButton,Qt::NoModifier,middle);
    check(host.param(8302)==last&&host.aborted>0,"drag cancellation");
    QTest::keyClick(neck,Qt::Key_Return);
    auto* field=widget("numeric");check(field->isVisible(),"numeric");
    QTest::keyClicks(field,"20");QTest::keyClick(field,Qt::Key_Return);
    check(host.param(8302)==20,"type value");
    auto* picking=widget("param8309");
    QTest::keyClick(picking,Qt::Key_Up);check(host.param(8309)==1,"picking");
    QTest::keyClick(picking,Qt::Key_Down);check(host.param(8309)==2,"picking restore");
    w->resize(800,520);click("keyMap");snap("Noire-Six-Map");
    checkGrid(false);
    check(widget("legend")->isVisible(),"key map");
    QTest::keyClick(widget("legend"),Qt::Key_Escape);
    check(!widget("legend")->isVisible(),"key map dismissal");
    w->resize(960,600);
    const auto held=host.data();
    click("pageAmp");click("cameraFrets");
    check(host.param(8311)==1&&host.param(8316)==1&&host.data().strings[0].attack==held.strings[0].attack,"page changed sound");
    click("param8311");click("param8316");QTest::qWait(50);
    check(host.param(8311)==0&&host.param(8316)==0&&widget("noirePanel")->property("direct").toBool(),"DI");
    auto dry=host.take();
    click("param8311");
    auto amp=host.take();
    click("param8316");
    auto cab=host.take();
    check(dry!=amp&&amp!=cab&&dry!=cab,"signal path unchanged");
    auto* amount=widget("param8318");
    for(int i=0;i<14;++i)QTest::keyClick(amount,Qt::Key_Up);
    check(host.param(8318)==14,"delay mix");
    auto wet=host.take();
    check(cab!=wet,"delay did not affect audio");
    auto edited=host.save();
    Host reopened(audio);
    check(reopened.processor->load(reopened.instance,edited.data(),uint32_t(edited.size()))==AY_OK&&
          reopened.take()==wet,"new audio instance did not preserve editor settings");
    host.perform(3200,{panic(0),on(0,20,12),on(0,21,74)});
    host.perform(12000,{glide(0,21,76,12000)});
    snap("Noire-Six-Amp");
    checkGrid(true);
    check(host.data().strings[5].bend>1.99,"bend");
    w->resize(800,520);snap("Noire-Six-CompactAmp");checkGrid(true);
    w->resize(896,443);QTest::qWait(50);checkGrid(true);
    w->resize(520,360);QTest::qWait(50);
    check(viewport->horizontalScrollBar()->isVisible()&&viewport->verticalScrollBar()->isVisible(),"small-screen reachability");
    viewport->ensureWidgetVisible(widget("param8301"));
    check(viewport->horizontalScrollBar()->value()>0&&viewport->verticalScrollBar()->value()>0,"can't reach output");
    w->resize(960,600);QTest::qWait(50);checkGrid(true);
    std::vector<std::vector<float>> takes;
    for(int j=0;j<6;++j){
        click(QString("tech%1").arg(j));
        check(host.param(8307)==j&&host.data().articulation==unsigned(j),"technique");
        auto take=host.take();
        check(std::find(takes.begin(),takes.end(),take)==takes.end(),"technique audio duplicated");
        takes.push_back(std::move(take));
    }
    std::cout<<"Six audible techniques; DI, Amp, Cab and Delay differ. 24000-frame editor restore.\n";
    host.perform(1,{panic(0)});
    click("tech0");click("cameraGuitar");click("pageStrings");
    stage->setFocus();QTest::keyClick(stage,Qt::Key_Up);
    for(int i=0;i<4;++i)QTest::keyClick(stage,Qt::Key_Up);
    snap("Noire-Six-Angle");
    QTest::keyClick(stage,Qt::Key_Home);
    QTest::keyPress(stage,Qt::Key_Space);QTest::qWait(35);
    check(host.preview&&host.onCount==1&&active(host.data())==1,"preview attack");
    host.perform(100,{on(0,55,74)});
    check(host.data().strings[5].active,"song silent before close");
    a->close(handle);a->close(handle);QTest::qWait(50);
    check(!a->visible(handle)&&!host.preview&&host.offCount==1&&host.mistakes==0,"preview close");
    host.perform(4000);
    check(host.data().strings[5].active&&host.data().strings[5].fret==10,"closed window killed song");
    check(a->show(handle)&&a->show(handle)&&w==window(),"duplicate window");
    QTest::qWait(50);
    auto* out=widget("param8301");
    auto oldValue=host.param(8301);
    auto centre=out->rect().center();
    out->setFocus();
    QTest::mousePress(out,Qt::LeftButton,Qt::NoModifier,centre);
    QTest::mouseMove(out,centre+QPoint(0,21));
    check(host.param(8301)!=oldValue,"captured output");
    QEvent lost(QEvent::WindowDeactivate);
    QCoreApplication::sendEvent(w,&lost);
    QTest::mouseRelease(out,Qt::LeftButton,Qt::NoModifier,centre);
    check(host.param(8301)==oldValue&&host.editID==0,"focus loss changed patch");

    host.perform(1,{panic(0)});click("cameraFrets");QTest::qWait(55);
    stage->setFocus();
    // S1, 10th fret. The editor asks to audition the pitch and reads
    // the actual string assignment back from this processor's telemetry.
    auto location=QPoint(stage->width()*56/100,stage->height()*39/100);
    QTest::mousePress(stage,Qt::LeftButton,Qt::NoModifier,location);
    check(host.lastPitch==74&&host.preview&&host.onCount==2,"neck pitch or preview");
    QTest::mouseRelease(stage,Qt::LeftButton,Qt::NoModifier,location);
    check(!host.preview&&host.offCount==2,"neck release");
    QTest::keyPress(stage,Qt::Key_Space);
    auto beforeOff=host.offCount;
    QCoreApplication::sendEvent(w,&lost);
    QTest::keyRelease(stage,Qt::Key_Space);
    check(!host.preview&&host.offCount==beforeOff+1,"focus loss preview");
    QTest::keyPress(stage,Qt::Key_Space);
    w->close();check(!a->visible(handle)&&!host.preview,"native close");
    check(a->show(handle),"reopen");
    check(file.seek(0),"seek");data=file.readAll();
    Host second(audio);
    auto secondHost=second.callbacks(data);
    auto* other=a->create(&secondHost);
    check(other&&a->show(other),"second instance");
    QWidget* secondWindow=nullptr;
    for(auto* candidate:QApplication::topLevelWidgets())
        if(candidate->objectName()=="NoireSixEditor"&&candidate!=w)secondWindow=candidate;
    check(secondWindow,"second window");
    QTest::keyClick(secondWindow->findChild<QWidget*>("param8301"),Qt::Key_Home);
    check(second.param(8301)==-60&&host.param(8301)==oldValue,"cross-instance edit");
    a->destroy(other);
    check(a->visible(handle)&&!second.mistakes,"destroying another closed the first");
    QTest::keyClick(stage,Qt::Key_Down);QTest::qWait(55);
    if(qEnvironmentVariableIsSet("NOIRE_REQUIRE_GL"))check(stage->property("renderer").toString().startsWith("OpenGL"),"shared GL lost");
    a->destroy(handle);check(!window()&&!host.mistakes,"destroy");
    for(int i=0;i<5;++i){
        auto h=host.callbacks(data);auto* next=a->create(&h);
        check(next&&a->show(next)&&a->show(next),"lifecycle");
        a->close(next);a->destroy(next);
        check(!window()&&host.onCount==host.offCount&&!host.editID,"dangling preview");
    }
    std::cout<<"DPR "<<displayRatio<<" OK gestures "<<host.accepted<<" cancel "<<host.aborted<<" preview "
             <<host.onCount<<"/"<<host.offCount<<" peak "<<host.peakSeen<<"\n";
    return 0;
}catch(std::exception& e){std::cerr<<"UI: "<<e.what()<<'\n';return 1;}
