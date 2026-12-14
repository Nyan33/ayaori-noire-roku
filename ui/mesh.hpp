// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <QImage>
#include <QPointF>
#include <array>
#include <memory>
#include <cstdint>
#include <vector>
#include "dsp/controls.hpp"

namespace noire::view {
struct P3 {
    float x=0,y=0,z=0;
    P3 operator+(P3 b) const {return {x+b.x,y+b.y,z+b.z};}
    P3 operator-(P3 b) const {return {x-b.x,y-b.y,z-b.z};}
    P3 operator*(float s) const {return {x*s,y*s,z*s};}
    float dot(P3 b) const {return x*b.x+y*b.y+z*b.z;}
};
struct Finish {P3 base,emission;float metal,rough;int material;};
struct Part {
    Finish finish;
    std::vector<P3> positions,normals;
    std::vector<uint16_t> indices;
};
struct Instrument {
    std::vector<Part> body;
    std::array<Part,6> strings;
    // The distributed A2 profile is one embedded binary chunk. Nothing else
    // is read, and GLB names are identifiers, never resource locations.
    static Instrument decode(const uint8_t* src,uint32_t size);
    size_t triangles() const;
};
struct Camera {
    bool frets=false;
    float tilt=0,turn=0,zoom=1,aim=320;
    bool operator==(const Camera&) const=default;
};
struct Orbit {
    float cx=0,cy=0,scale=1,center=320,ct=1,st=0,cyaw=1,syaw=0;
    Orbit(QSize size,Camera cam);
    P3 rotate(P3 p) const;
    P3 screen(P3 p) const;
    QPointF map(P3 p) const;
};
struct Stroke {
    Reading source{};
    float flash=0;
    uint32_t contact=0;
    std::array<P3,121> axis{};
};
class Motion {
    std::array<std::vector<P3>,6> original;
    std::array<Stroke,6> strokes;
    std::array<double,6> onset{};
public:
    explicit Motion(const Instrument& model);
    void update(Instrument& model,const Meters& snapshot,double seconds);
    const Stroke& at(int index) const{return strokes.at(index);}
    void glints(QImage& frame,const Orbit& view) const;
};
class Graphics;
class Surface {
    struct Lit {P3 pos,colour;};
    Instrument shape;
    Motion movement;
    Orbit view;
    std::vector<Lit> vertices;
    std::vector<float> z;
    std::vector<uint8_t> materials;
    QImage chassis;
    QSize resolution;
    std::unique_ptr<Graphics> gl;
    QString glFailure;
    void software();
    void fallback(const std::exception& e);
    void draw(QImage& frame,const Part& part,int index);
    void environment();
public:
    explicit Surface(Instrument instrument,bool preferOpenGL=false);
    ~Surface();
    QString backend() const;
    QString fallbackReason() const {return glFailure;}
    // Offscreen software 3D. A camera change always reprojects the complete
    // mesh and rebuilds depth, shading and contact shadows.
    void prepare(QSize resolution,Camera camera);
    QImage render(const Meters& snapshot={},double seconds=0);
    const Motion& motion()const{return movement;}
    const Orbit& camera()const{return view;}
};
}
