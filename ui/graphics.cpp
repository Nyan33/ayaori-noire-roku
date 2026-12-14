// SPDX-License-Identifier: AGPL-3.0-only
#include "graphics.hpp"
#include "shaders.hpp"
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QThread>
#include <stdexcept>
#ifdef NOIRE_TEST_EGL
#include <EGL/egl.h>
#include <EGL/eglext.h>
#endif

namespace noire::view {
namespace {
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
class Context {
#ifdef NOIRE_TEST_EGL
    // Separate Linux CI target only: verify the same GL 3.3 draw calls on
    // the Mesa surfaceless platform when QPA itself has no GL integration.
    inline static unsigned clients=0;
    bool started=false;
    EGLDisplay display=EGL_NO_DISPLAY;
    EGLContext native=EGL_NO_CONTEXT;
#else
    QOpenGLContext ctx;
    QOffscreenSurface window;
    QOpenGLContext* previous=nullptr;
    QSurface* previousSurface=nullptr;
#endif
public:
    bool create(){
#ifdef NOIRE_TEST_EGL
        display=eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA,EGL_DEFAULT_DISPLAY,nullptr);
        if(!display||!eglInitialize(display,nullptr,nullptr))return false;
        ++clients;started=true;
        if(!eglBindAPI(EGL_OPENGL_API))return false;
        EGLConfig config=nullptr;EGLint count=0;
        const EGLint request[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_BIT,EGL_NONE};
        const EGLint profile[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,3,
                                EGL_CONTEXT_OPENGL_PROFILE_MASK,EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,EGL_NONE};
        if(!eglChooseConfig(display,request,&config,1,&count)||count!=1)return false;
        native=eglCreateContext(display,config,EGL_NO_CONTEXT,profile);
        return native!=EGL_NO_CONTEXT;
#else
        if(!QGuiApplication::instance()||QThread::currentThread()!=QGuiApplication::instance()->thread())return false;
        QSurfaceFormat f;
        f.setRenderableType(QSurfaceFormat::OpenGL);f.setVersion(3,3);f.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(f);
        if(!ctx.create()||ctx.isOpenGLES()||ctx.format().version()<QPair{3,3})return false;
        window.setFormat(ctx.format());window.create();
        return window.isValid();
#endif
    }
    bool acquire(){
#ifdef NOIRE_TEST_EGL
        return eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,native);
#else
        previous=QOpenGLContext::currentContext();
        previousSurface=previous?previous->surface():nullptr;
        return ctx.makeCurrent(&window);
#endif
    }
    void release(){
#ifdef NOIRE_TEST_EGL
        eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
#else
        ctx.doneCurrent();
        if(previous&&previousSurface)previous->makeCurrent(previousSurface);
        previous=nullptr;previousSurface=nullptr;
#endif
    }
    QFunctionPointer proc(const char* name){
#ifdef NOIRE_TEST_EGL
        return reinterpret_cast<QFunctionPointer>(eglGetProcAddress(name));
#else
        return ctx.getProcAddress(name);
#endif
    }
    ~Context(){
#ifdef NOIRE_TEST_EGL
        if(native)eglDestroyContext(display,native);
        if(started&&--clients==0)eglTerminate(display);
#endif
    }
};
class Current {
    Context& context;
public:
    explicit Current(Context& c):context(c){require(c.acquire(),"current context unavailable");}
    ~Current(){context.release();}
};

// No additional Qt OpenGL DLL in the product. All entry points are private
// to this editor context, with the same function table in the QA harness.
#define NOIRE_GL_TABLE(X) \
 X(const GLubyte*,GetString,GLenum) X(GLenum,GetError) \
 X(GLuint,CreateShader,GLenum) X(void,ShaderSource,GLuint,GLsizei,const GLchar* const*,const GLint*) \
 X(void,CompileShader,GLuint) X(void,GetShaderiv,GLuint,GLenum,GLint*) \
 X(void,GetShaderInfoLog,GLuint,GLsizei,GLsizei*,GLchar*) X(void,DeleteShader,GLuint) \
 X(GLuint,CreateProgram) X(void,AttachShader,GLuint,GLuint) X(void,LinkProgram,GLuint) \
 X(void,GetProgramiv,GLuint,GLenum,GLint*) X(void,UseProgram,GLuint) \
 X(GLint,GetUniformLocation,GLuint,const GLchar*) X(void,Uniform1f,GLint,GLfloat) \
 X(void,Uniform1i,GLint,GLint) X(void,Uniform4f,GLint,GLfloat,GLfloat,GLfloat,GLfloat) \
 X(void,GenVertexArrays,GLsizei,GLuint*) X(void,BindVertexArray,GLuint) \
 X(void,GenBuffers,GLsizei,GLuint*) X(void,BindBuffer,GLenum,GLuint) \
 X(void,BufferData,GLenum,GLsizeiptr,const void*,GLenum) X(void,EnableVertexAttribArray,GLuint) \
 X(void,VertexAttribPointer,GLuint,GLint,GLenum,GLboolean,GLsizei,const void*) \
 X(void,GenTextures,GLsizei,GLuint*) X(void,BindTexture,GLenum,GLuint) \
 X(void,DeleteTextures,GLsizei,const GLuint*) X(void,ActiveTexture,GLenum) \
 X(void,TexImage2D,GLenum,GLint,GLint,GLsizei,GLsizei,GLint,GLenum,GLenum,const void*) \
 X(void,TexParameteri,GLenum,GLenum,GLint) X(void,GenFramebuffers,GLsizei,GLuint*) \
 X(void,BindFramebuffer,GLenum,GLuint) X(void,DeleteFramebuffers,GLsizei,const GLuint*) \
 X(void,FramebufferTexture2D,GLenum,GLenum,GLenum,GLuint,GLint) X(GLenum,CheckFramebufferStatus,GLenum) \
 X(void,BlitFramebuffer,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum) \
 X(void,Enable,GLenum) X(void,Disable,GLenum) X(void,FrontFace,GLenum) \
 X(void,Viewport,GLint,GLint,GLsizei,GLsizei) X(void,DepthFunc,GLenum) \
 X(void,Clear,GLbitfield) X(void,DrawElements,GLenum,GLsizei,GLenum,const void*) \
 X(void,DrawArrays,GLenum,GLint,GLsizei) \
 X(void,ReadPixels,GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*)
#ifdef _WIN32
#define NOIRE_CALL __stdcall
#else
#define NOIRE_CALL
#endif
struct Functions {
#define NOIRE_FN(ret,name,...) ret (NOIRE_CALL *name)(__VA_ARGS__)=nullptr;
    NOIRE_GL_TABLE(NOIRE_FN)
#undef NOIRE_FN
    void resolve(Context& ctx){
#define NOIRE_FN(ret,name,...) name=reinterpret_cast<decltype(name)>(ctx.proc("gl" #name));require(name,"missing GL 3.3 entry");
        NOIRE_GL_TABLE(NOIRE_FN)
#undef NOIRE_FN
    }
};
#undef NOIRE_GL_TABLE
#undef NOIRE_CALL
struct Target {
    GLuint fbo{},tex[2]{};
};
struct Geometry {
    GLuint vao{},pos{},nrm{},indices{};
};
}
struct Graphics::Core:Functions {
    Context context;
    QString gpu;
    std::array<Target,3> pass{};
    std::array<Geometry,18> geometry{};
    GLuint instrument{},lighting{},quad{};
    int width=0,height=0;
    GLuint program(const char* vert,const char* frag){
        auto link=CreateProgram();
        auto attach=[&](GLenum type,const char* src){
            auto shader=CreateShader(type);
            ShaderSource(shader,1,&src,nullptr);CompileShader(shader);
            GLint compiled=0;GetShaderiv(shader,GL_COMPILE_STATUS,&compiled);
            if(!compiled){
                char log[512]{};GetShaderInfoLog(shader,511,nullptr,log);
                throw std::runtime_error(*log?log:"GL compile");
            }
            AttachShader(link,shader);DeleteShader(shader);
        };
        attach(GL_VERTEX_SHADER,vert);attach(GL_FRAGMENT_SHADER,frag);
        LinkProgram(link);
        GLint ok=0;GetProgramiv(link,GL_LINK_STATUS,&ok);require(ok,"GL link");
        return link;
    }
    Core(){
        require(context.create(),"desktop GL 3.3 unavailable");
        Current bound(context);resolve(context);
        const auto text=[&](GLenum key){return QString::fromLatin1(reinterpret_cast<const char*>(GetString(key)));};
        gpu=text(GL_RENDERER)+" / "+text(GL_VERSION);
        instrument=program(shader::geometry,shader::satin);
        lighting=program(shader::plane,shader::light);
        GenVertexArrays(1,&quad);Enable(GL_DEPTH_TEST);FrontFace(GL_CW);
        require(GetError()==GL_NO_ERROR,"GL setup");
    }
    // A non-shared editor context owns everything. Temporary FBOs are
    // explicitly reclaimed on resize; context destruction reclaims the rest.
    void resize(int w,int h){
        if(w==width&&h==height)return;
        width=w;height=h;
        ActiveTexture(GL_TEXTURE0);
        for(auto& dst:pass){
            if(dst.fbo){
                DeleteFramebuffers(1,&dst.fbo);DeleteTextures(2,dst.tex);
            }
            GenFramebuffers(1,&dst.fbo);BindFramebuffer(GL_FRAMEBUFFER,dst.fbo);
            GenTextures(2,dst.tex);
            for(unsigned n=0;n<2;++n){
                BindTexture(GL_TEXTURE_2D,dst.tex[n]);
                for(GLenum k:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})TexParameteri(GL_TEXTURE_2D,k,GL_NEAREST);
                for(GLenum k:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})TexParameteri(GL_TEXTURE_2D,k,GL_CLAMP_TO_EDGE);
                TexImage2D(GL_TEXTURE_2D,0,n?GL_DEPTH_COMPONENT24:GL_RGBA8,w,h,0,
                           n?GL_DEPTH_COMPONENT:GL_RGBA,n?GL_UNSIGNED_INT:GL_UNSIGNED_BYTE,nullptr);
                FramebufferTexture2D(GL_FRAMEBUFFER,n?GL_DEPTH_ATTACHMENT:GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,dst.tex[n],0);
            }
            require(CheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE,"incomplete offscreen target");
        }
        Viewport(0,0,w,h);
    }
    void part(const Part& p,int slot,bool moving){
        auto& g=geometry.at(slot);
        if(!g.vao){
            GenVertexArrays(1,&g.vao);BindVertexArray(g.vao);
            auto add=[&](GLuint loc,GLuint& name,const auto& vertices){
                GenBuffers(1,&name);BindBuffer(GL_ARRAY_BUFFER,name);
                BufferData(GL_ARRAY_BUFFER,GLsizeiptr(vertices.size()*sizeof(P3)),vertices.data(),GL_STATIC_DRAW);
                EnableVertexAttribArray(loc);VertexAttribPointer(loc,3,GL_FLOAT,GL_FALSE,sizeof(P3),nullptr);
            };
            add(0,g.pos,p.positions);add(1,g.nrm,p.normals);
            GenBuffers(1,&g.indices);BindBuffer(GL_ELEMENT_ARRAY_BUFFER,g.indices);
            BufferData(GL_ELEMENT_ARRAY_BUFFER,GLsizeiptr(p.indices.size()*2),p.indices.data(),GL_STATIC_DRAW);
        }else BindVertexArray(g.vao);
        if(moving){
            BindBuffer(GL_ARRAY_BUFFER,g.pos);
            BufferData(GL_ARRAY_BUFFER,GLsizeiptr(p.positions.size()*sizeof(P3)),p.positions.data(),GL_STREAM_DRAW);
        }
        const auto& m=p.finish;
        Uniform4f(GetUniformLocation(instrument,"baseMetal"),m.base.x,m.base.y,m.base.z,m.metal);
        Uniform4f(GetUniformLocation(instrument,"glowRough"),m.emission.x,m.emission.y,m.emission.z,m.rough);
        Uniform1i(GetUniformLocation(instrument,"material"),m.material);
        DrawElements(GL_TRIANGLES,GLsizei(p.indices.size()),GL_UNSIGNED_SHORT,nullptr);
    }
    void prepare(QSize resolution,const Orbit& view,const Instrument& model){
        Current bound(context);
        resize(resolution.width(),resolution.height());
        BindFramebuffer(GL_FRAMEBUFFER,pass[0].fbo);
        Clear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        DepthFunc(GL_LEQUAL);Enable(GL_CULL_FACE);UseProgram(instrument);
        Uniform4f(GetUniformLocation(instrument,"viewport"),view.center,view.scale/view.cx,-view.scale/view.cy,1);
        Uniform4f(GetUniformLocation(instrument,"angles"),view.ct,view.st,view.cyaw,view.syaw);
        int n=0;for(auto& mesh:model.body)part(mesh,n++,false);
        BindFramebuffer(GL_FRAMEBUFFER,pass[1].fbo);
        Disable(GL_CULL_FACE);DepthFunc(GL_ALWAYS);UseProgram(lighting);
        ActiveTexture(GL_TEXTURE0);BindTexture(GL_TEXTURE_2D,pass[0].tex[0]);
        ActiveTexture(GL_TEXTURE1);BindTexture(GL_TEXTURE_2D,pass[0].tex[1]);
        Uniform1i(GetUniformLocation(lighting,"finish"),0);
        Uniform1i(GetUniformLocation(lighting,"depth"),1);
        Uniform1f(GetUniformLocation(lighting,"scale"),view.scale);
        BindVertexArray(quad);DrawArrays(GL_TRIANGLES,0,3);
        require(GetError()==GL_NO_ERROR,"GL camera pass");
    }
    QImage render(const Instrument& model){
        Current bound(context);
        BindFramebuffer(GL_READ_FRAMEBUFFER,pass[1].fbo);
        BindFramebuffer(GL_DRAW_FRAMEBUFFER,pass[2].fbo);
        BlitFramebuffer(0,0,width,height,0,0,width,height,GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        BindFramebuffer(GL_FRAMEBUFFER,pass[2].fbo);
        DepthFunc(GL_LEQUAL);Enable(GL_CULL_FACE);UseProgram(instrument);
        for(int i=0;i<6;++i)part(model.strings[i],12+i,true);
        QImage pixels(width,height,QImage::Format_RGBA8888);
        if(pixels.isNull())throw std::bad_alloc();
        ReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.bits());
        require(GetError()==GL_NO_ERROR,"GL wire pass");
        return pixels;
    }
};
Graphics::Graphics():core(std::make_unique<Core>()){}
Graphics::~Graphics()=default;
void Graphics::prepare(QSize resolution,const Orbit& view,const Instrument& model){core->prepare(resolution,view,model);}
QImage Graphics::render(const Instrument& model){return core->render(model);}
QString Graphics::name() const{return core->gpu;}
}
