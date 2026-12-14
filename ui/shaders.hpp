// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
namespace noire::view::shader {
constexpr char geometry[]=R"shader(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
uniform vec4 angles;
uniform vec4 viewport;
out vec3 localPos;
out vec3 normalView;
out vec3 viewPos;
vec3 camera(vec3 p){
    vec2 yz=mat2(angles.x,angles.y,-angles.y,angles.x)*p.yz;
    vec2 xz=mat2(angles.z,-angles.w,angles.w,angles.z)*vec2(p.x,yz.y);
    return vec3(xz.x,yz.x,xz.y);
}
void main(){
    localPos=position;
    normalView=camera(normal);
    viewPos=camera(position-vec3(viewport.x,0,0));
    // Framebuffer row 0 is also the first row of the host QImage.
    gl_Position=vec4(viewPos.xy*viewport.yz,-viewPos.z/1024.,1.);
}
)shader";
constexpr char satin[]=R"shader(#version 330 core
in vec3 localPos;
in vec3 normalView;
in vec3 viewPos;
out vec4 outPixel;
uniform vec4 baseMetal;
uniform vec4 glowRough;
uniform int material;

float sq(float v){return v*v;}
float lobe(float x){return 1./(1.+sq(x));}
float noise(vec2 xy){
    vec3 p=fract(vec3(xy.xyx)*vec3(.1031,.103,.0973));
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
// Finite strip boxes, reflected directly rather than projected onto a flat UV.
// As the view changes, even the broad highlights sweep across the finish.
float strip(vec2 q,float width,float height,float rough){
    vec2 d=abs(q)-vec2(width,height);
    float b=.018+rough*rough*.83;
    return (1.-smoothstep(-b,b,d.x))*(1.-smoothstep(-b,b,d.y));
}
vec3 environment(vec3 ray,float rough){
    vec2 q=ray.xy+.00165*viewPos.xy;
    vec2 k=mat2(.83,-.558,.558,.83)*q;
    float key=strip(k-vec2(.72,-.34),.091,.63,rough);
    float spill=lobe((k.x-.72)/(.15+rough*.36))*lobe((k.y+.34)/.58);
    float fill=strip(vec2(q.x-.19*q.y+.74,q.y-.19),.16,.52,rough);
    float rim=strip(vec2(q.x-.48,q.y-.28*q.x+.71),.58,.04,rough);
    float top=strip(vec2(q.x+.34,q.y+.12*q.x-.66),.85,.12,rough);
    float horizon=lobe((ray.y+.18)/.21);
    return vec3(.12,.15,.19)*(.65+.4*ray.y)+vec3(.18,.22,.28)*horizon+
        vec3(1.,1.02,1.08)*(key*.88+spill*.64)+vec3(.58,.68,.84)*fill+
        vec3(.45,.81,1.31)*rim*1.6+vec3(.8,.87,1.)*top*1.42;
}
void main(){
    vec3 n=normalize(normalView),v=normalize(vec3(-.00018*viewPos.xy,1.));
    vec3 r=reflect(-v,n);
    float metal=baseMetal.w,rough=glowRough.w;
    bool black=material==0||material==2||material==6;
    bool chrome=material==1||material==5||material==7||material==9;
    if(black)rough=max(rough,.43);
    if(chrome)rough*=.65;
    vec3 base=baseMetal.rgb;
    float grain=noise(floor(localPos.xy*vec2(1.7,2.9)))-.5;
    if(material==4){
        base*=1.24+.07*sin(localPos.y*3.1+.23*sin(localPos.x*.09));
    }
    if(chrome){
        // Brushing changes reflection direction, not the silhouette.
        r.y+=.015*(noise(floor(localPos.xy*vec2(.13,2.8)))-.5);
    }
    float light=max(0.,dot(n,normalize(vec3(-.4,.78,.62))));
    float second=max(0.,dot(n,normalize(vec3(.78,-.31,.45))));
    vec3 diffuse=base*(vec3(.20,.22,.24)+vec3(.69,.71,.76)*light+
                     vec3(.15,.16,.21)*second)*(1.-metal*.9);
    vec3 f0=mix(vec3(black?.027:.04),base,metal);
    vec3 fresnel=mix(f0,vec3(.78),pow(1.-clamp(dot(n,v),0.,1.),5.));
    vec3 spec=environment(r,rough)*fresnel*(1.-rough*.32);
    if(black){
        float band=lobe((r.x+.64*r.y+.0039*viewPos.x+.00215*viewPos.y-1.72)/.28);
        float edge=lobe((r.x-.41*r.y+.0042*viewPos.x-.0019*viewPos.y-1.95)/.095);
        float lower=lobe((r.x+.13*r.y+.0056*viewPos.x-.94)/.31);
        spec=spec*.52+(.65+.35*n.z)*(vec3(.058,.071,.089)*band+
             vec3(.027,.047,.075)*edge+vec3(.009,.013,.024)*lower);
        diffuse*=.73;
    }
    if(chrome){
        float line=dot(viewPos.xy,vec2(.073,1.))*.27+3.*r.y;
        spec*=.83+.28*lobe(4.*sin(line));
        spec+=vec3(.32,.43,.58)*lobe(4.*cos(line*.53))+
              vec3(.42,.54,.67)*lobe(18.*sin(.49*line+2.7*r.x));
    }
    vec3 colour=(diffuse+spec)*(1.+grain*(black?.112:.068))+glowRough.rgb;
    colour=colour/(.98+.50*colour);
    outPixel=vec4(pow(max(colour,vec3(0)),vec3(.47)),1.);
}
)shader";
constexpr char plane[]=R"shader(#version 330 core
void main(){
    vec2 pos=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
    gl_Position=vec4(pos,0.,1.);
}
)shader";
constexpr char light[]=R"shader(#version 330 core
out vec4 outPixel;
uniform sampler2D finish;
uniform sampler2D depth;
uniform float scale;
void main(){
    vec2 pixel=1./vec2(textureSize(depth,0));
    vec2 q=gl_FragCoord.xy*pixel;
    float d=texture(depth,q).r;
    gl_FragDepth=d;
    vec3 rgb;
    if(d>.99999){
        float t=length((q-vec2(.5,.31))*vec2(1.29,1.25));
        rgb=mix(vec3(.225,.278,.325),vec3(.056,.076,.10),smoothstep(.0,.8,t));
        // Distributed silhouette shadow on the neutral stage.
        float shadow=0.;
        for(int i=1;i<=36;++i){
            float a=float(i)*2.39996323;
            vec2 offset=vec2(sin(a),cos(a))*sqrt(float(i)/36.)*23.+vec2(5.,-20.);
            float z=texture(depth,q+pixel*scale*offset).r;
            shadow+=1.-step(.99999,z);
        }
        rgb*=1.-shadow*(.49/36.);
    }else{
        rgb=texture(finish,q).rgb;
        float contact=0.;
        for(int k=0;k<12;++k){
            float a=2.39996*float(k);
            vec2 dir=vec2(sin(a),cos(a));
            vec2 offset=dir*(1.8+float(k)*.47)+vec2(1,-1.7);
            float dz=(d-texture(depth,q+pixel*scale*offset).r)*2048.;
            contact+=smoothstep(.65,3.,dz);
        }
        rgb*=1.-.52*contact/12.;
    }
    outPixel=vec4(rgb,1.);
}
)shader";
}
