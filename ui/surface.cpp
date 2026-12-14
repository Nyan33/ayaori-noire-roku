// SPDX-License-Identifier: AGPL-3.0-only
#include "graphics.hpp"
#include <algorithm>
#include <QPainter>
#include <QRadialGradient>
#include <numbers>
#include <stdexcept>
namespace noire::view {
namespace {
constexpr float deg=std::numbers::pi_v<float>/180;
constexpr float farZ=-10000;
int byte(float f){return std::clamp(int(f+.5f),0,255);}
QRgb rgb(P3 c){return qRgb(byte(c.x),byte(c.y),byte(c.z));}
P3 studioLight(P3 n,P3 p,const Finish& finish){
    // Wide softbox over the neck, narrow cool rim and a second bounce below
    // the bridge. They stay fixed in view space as the neck turns.
    const float facing=std::max(n.z,0.f);
    const auto r=n*(2*facing)-P3{0,0,1};
    const auto stripe=[](float x){return 1.f/(1+x*x*2.7f);};
    const float f=finish.rough;
    float soft=stripe((r.y-.62f+.18f*r.x+p.x*.00025f)/(.12f+f*.42f));
    float edge=stripe((r.x+.66f-.21f*r.y)/(.03f+.16f*f))+.42f*stripe((r.y+.67f)/(.08f+.32f*f));
    float window=stripe((r.x-.34f+r.y*.7f+p.x*.0004f)/(.13f+.36f*f));
    float diffuse=.20f+.39f*std::max(0.f,n.dot({-.34f,.63f,.69f}))+.08f*std::max(0.f,n.y);
    float s=std::clamp(.24f+.08f*r.y+.00014f*p.x+.42f*window+1.6f*soft+.92f*edge,.07f,2.f);
    auto channel=[&](float base,float e,float hue){
        const float metal=finish.metal;
        const float light=diffuse*base*(1-metal)+s*hue*(metal*base+.016f*(1-metal))+.67f*e;
        return std::sqrt(std::max(0.f,light/(.96f+.38f*light)))*246.f;
    };
    return {channel(finish.base.x,finish.emission.x,.89f),
            channel(finish.base.y,finish.emission.y,.96f),
            channel(finish.base.z,finish.emission.z,1.10f)};
}
}
Orbit::Orbit(QSize size,Camera cam) {
    cx=size.width()*.5f;cy=size.height()*.5f;
    if(cam.frets){
        center=243;
        scale=std::min(size.width()/560.f,size.height()/126.f);
    }else{
        center=std::clamp(cam.aim,-68.f,695.f);
        scale=std::min(size.width()/1120.f,size.height()/320.f)*std::clamp(cam.zoom,1.f,4.f);
    }
    const float a=deg*std::clamp(cam.tilt,-40.f,40.f),b=deg*std::clamp(cam.turn,-22.f,22.f);
    ct=std::cos(a);st=std::sin(a);cyaw=std::cos(b);syaw=std::sin(b);
}
P3 Orbit::rotate(P3 p) const{
    const float y=ct*p.y-st*p.z,z=ct*p.z+st*p.y;
    return {cyaw*p.x+syaw*z,y,cyaw*z-syaw*p.x};
}
P3 Orbit::screen(P3 p) const{
    const auto q=rotate({p.x-center,p.y,p.z});
    return {cx+scale*q.x,cy-scale*q.y,q.z};
}
QPointF Orbit::map(P3 p) const{const auto q=screen(p);return {q.x,q.y};}
Surface::Surface(Instrument instrument,bool preferOpenGL):
    shape(std::move(instrument)),movement(shape),view(QSize{},Camera{}){
    if(preferOpenGL&&qgetenv("NOIRE_SIX_RENDERER")!="software"){
        try { gl=std::make_unique<Graphics>(); }
        catch (const std::exception& e){fallback(e);}
    }
}
Surface::~Surface()=default;
void Surface::fallback(const std::exception& e){
    gl.reset();glFailure=QString::fromUtf8(e.what());
}
QString Surface::backend() const{return gl?QString("OpenGL · ")+gl->name():QString("Software");}
void Surface::prepare(QSize size,Camera camera) {
    resolution=size;
    if(resolution.width()<1||resolution.height()<1||resolution.width()>4096||resolution.height()>2048||
       !std::isfinite(camera.turn)||!std::isfinite(camera.tilt)||!std::isfinite(camera.zoom)||!std::isfinite(camera.aim))throw std::invalid_argument("3D viewport");
    view=Orbit(resolution,camera);
    if(gl){
        try{gl->prepare(resolution,view,shape);return;}
        catch(const std::exception& e){fallback(e);}
    }
    software();
}
void Surface::software(){
    chassis=QImage(resolution,QImage::Format_RGB32);
    if(chassis.isNull())throw std::bad_alloc();
    z.assign(size_t(resolution.width())*resolution.height(),farZ);
    materials.assign(z.size(),255);
    {
        QPainter p(&chassis);
        QRadialGradient light(.50,.30,.67);
        light.setCoordinateMode(QGradient::ObjectBoundingMode);
        light.setColorAt(0,0xff374652);light.setColorAt(.65,0xff1a222b);light.setColorAt(1,0xff0f141a);
        p.fillRect(chassis.rect(),light);
    }
    for(const auto& part:shape.body)draw(chassis,part,-1);
    environment();
}
void Surface::draw(QImage& frame,const Part& part,int index){
    vertices.resize(part.positions.size());
    for(size_t j=0;j<vertices.size();++j){
        auto pos=part.positions[j];
        const auto n=view.rotate(part.normals[j]);
        const auto tint=studioLight(n,pos,part.finish);
        vertices[j]={view.screen(pos),tint};
    }
    const int width=frame.width(),height=frame.height();
    auto* surface=reinterpret_cast<QRgb*>(frame.bits());
    for(size_t j=0;j<part.indices.size();j+=3){
        const Lit& a=vertices[part.indices[j]];
        const Lit& b=vertices[part.indices[j+1]];
        const Lit& c=vertices[part.indices[j+2]];
        const P3 u=b.pos-a.pos,v=c.pos-a.pos,s=b.colour-a.colour,t=c.colour-a.colour;
        const float area=u.x*v.y-u.y*v.x;
        if(area>=-1e-6f)continue;
        int left=std::max(0,int(std::ceil(std::min({a.pos.x,b.pos.x,c.pos.x})-.5f)));
        int right=std::min(width-1,int(std::max({a.pos.x,b.pos.x,c.pos.x})-.5f));
        int top=std::max(0,int(std::ceil(std::min({a.pos.y,b.pos.y,c.pos.y})-.5f)));
        int bottom=std::min(height-1,int(std::max({a.pos.y,b.pos.y,c.pos.y})-.5f));
        if(right<left)continue;
        float inv=1/area;
        for(int y=top;y<=bottom;++y){
            const auto ry=y+.5f-a.pos.y;
            for(int x=left;x<=right;++x){
                const auto rx=x+.5f-a.pos.x;
                const float f=(rx*v.y-ry*v.x)*inv;
                const float g=(ry*u.x-rx*u.y)*inv;
                if(f<-.00001f||g<-.00001f||f+g>1.00001f)continue;
                const auto out=y*width+x;
                const float depth=a.pos.z+u.z*f+v.z*g;
                if(depth<z[out])continue;
                if(index<0){z[out]=depth;materials[out]=uint8_t(part.finish.material);}
                surface[out]=rgb(a.colour+s*f+t*g);
            }
        }
    }
}
void Surface::environment() {
    // An interpolated penumbra cast by the actual camera-space silhouette
    // and short screen-space contact shadows keep hardware off the wood.
    const int w=chassis.width(),h=chassis.height();
    const int sx=std::min(w,std::max(1,int(14*view.scale))),sy=std::min(h,std::max(1,int(21*view.scale)));
    auto* dst=reinterpret_cast<QRgb*>(chassis.bits());
    std::vector<int> sum((w+1)*(h+1));
    for(int y=0;y<h;++y){
        int n=0;
        for(int x=0;x<w;++x){
            n+=z[y*w+x]!=farZ;
            sum[(y+1)*(w+1)+x+1]=sum[y*(w+1)+x+1]+n;
        }
    }
    auto cell=[&](int x,int y){return sum[std::clamp(y,0,h)*(w+1)+std::clamp(x,0,w)];};
    auto occlusion=[&](int x,int y,int r){
        return (cell(x+r,y+r)+cell(x-r,y-r)-cell(x+r,y-r)-cell(x-r,y+r))/(4.f*r*r);
    };
    auto height=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h?z[y*w+x]:farZ;};
    const int d=std::max(1,int(view.scale*2)),g=std::max(1,int(view.scale*6));
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const int i=y*w+x;
        const float here=z[i];
        float f;
        P3 light{};
        if(here==farZ){
            f=1-.37f*occlusion(x+sx/3,y-sy,sx*2)-.31f*occlusion(x,y-sy,sx*3);
        }else{
            int shadow=(height(x-d,y-d)>here+1)+(height(x+d,y-d)>here+1)+
                (height(x-d,y+d)>here+1)+(height(x+d,y+d)>here+1);
            // Fine directional satin finish in instrument space, not screen noise.
            const float dx=(x-view.cx)/view.scale,dy=(view.cy-y)/view.scale;
            const float u=view.cyaw*dx-view.syaw*here;
            const float v=view.ct*dy+view.st*(view.syaw*dx+view.cyaw*here);
            uint32_t grain=uint32_t(int(std::floor(u*1.7f)))*0x9e3779b9u ^
                           uint32_t(int(std::floor(v*2.9f)))*0x27d4eb2du;
            grain^=grain>>15;grain*=0x846ca68bu;
            f=.958f+float(grain>>24)*.00038f-.09f*shadow-.17f*(height(x+g/2,y-g)>here+3);
            // Grazing studio strips are finite lights. Their broad reflected
            // bands travel across the panel when the instrument is rotated.
            const auto beam=[](float x){return 1.f/(1.f+x*x);};
            const float X=u+view.center-158*view.syaw,Y=v-85*view.st;
            const auto finish=materials[i];
            if(finish==2||finish==6||finish==0){
                const float key=beam((X+Y*.64f-742.f)/54.f)*beam((Y-71)/125);
                const float edge=beam((X-.51f*Y-763.f)/19.f)*beam((Y+87)/79);
                const float low=beam((X+.47f*Y-536)/64.f);
                const float strength=finish==0?1.32f:1;
                f*=.82f;
                light=(P3{31,36,43}*key+P3{9,17,28}*edge+P3{9,10,14}*low+P3{2,3,4})*strength;
            }else if(finish==4){
                f*=1.08f+.043f*std::sin(v*3.1f+.17f*std::sin(u*.093f));
            }else if(finish==5||finish==9||finish==1||finish==7){
                const float mirror=beam((X*.079f+Y-73.0f)/5.f)+.7f*beam((X*.091f+Y-32)/3.f);
                const float stripe=beam(std::sin(.67f*Y-.2f*X)*5.f);
                f*=.85f+.36f*mirror+.11f*stripe;
                light=P3{26,31,42}*mirror+P3{7,9,13}*stripe;
            }else if(finish==3||finish==8){
                f*=1.03f;light={0,13,28};
            }
        }
        const auto px=dst[i];
        dst[i]=qRgb(byte(qRed(px)*f+light.x),byte(qGreen(px)*f+light.y),byte(qBlue(px)*f+light.z));
    }
}
QImage Surface::render(const Meters& snapshot,double seconds){
    movement.update(shape,snapshot,seconds);
    if(resolution.isEmpty())return {};
    if(gl){
        try{
            auto frame=gl->render(shape);
            movement.glints(frame,view);return frame;
        }catch(const std::exception& e){fallback(e);software();}
    }
    if(chassis.isNull())return {};
    auto frame=chassis.copy();
    if(frame.isNull())throw std::bad_alloc();
    for(int i=0;i<6;++i)draw(frame,shape.strings[i],i);
    movement.glints(frame,view);
    return frame;
}
}
