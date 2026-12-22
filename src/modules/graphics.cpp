#include "graphics.h"
#include <windows.h>
#include <tlhelp32.h>
#include <GL/gl.h>
#include <atomic>
#include <mutex>
#include <string>
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <vector>
#include "modglue.h"
#include "life.h"
#include "glcap.h"
#include "focus_blend.h"
void logf(const char*,...);
void glcapEnterOwn();void glcapLeaveOwn();
namespace graphics {
namespace {
constexpr GLenum Tex0=0x84c0,ActiveTex=0x84e0,Program=0x8b8d,ReadFbo=0x8ca8,DrawFbo=0x8ca9,
    ReadBinding=0x8caa,DrawBinding=0x8ca6,Fbo=0x8d40,ColorAttachment=0x8ce0,DepthAttachment=0x8d00,
    FboComplete=0x8cd5,Depth24=0x81a6,Depth32=0x81a7,Depth16=0x81a5,PackBuffer=0x88eb,UnpackBuffer=0x88ec;
std::atomic<bool> requested{false},ao{true},bloom{false},blocked{false},ready{false},failed{false},releaseWanted{false};
std::atomic<int> strength{45},samples{16},radiusCm{35};
std::atomic<bool> inMenu{true},menuAO{false},plugFocus{false},plugTail{false};
bool plugActive(){return plugFocus||plugTail;}   // plugTail: its blur is still fading out
bool effectOn(){return requested||plugActive();}   // the effect pass runs: the player switched it on, or a plugin asked for the depth of field (API 5)
std::atomic<bool> dof{false},focusValid{false};std::atomic<int> dofStrength{55};
std::atomic<bool> cinematicCamera{false};
std::atomic<int> focusSubject{1};
std::atomic<float> plugAmount{0};   // 0..1, fades a plugin's blur in and out
FocusBlend focusBlend;ULONGLONG blendTick=0;std::atomic<float> blendAmount{0};
std::atomic<float> focusDistance{3.f};std::mutex focusMx;float focusTarget[3]={0,.7f,0};ULONGLONG focusTick=0;
std::atomic<unsigned long long> frames{0};
std::atomic<int> cpuUs{0};
std::atomic<int> gpuUs{-1};
std::string ini,conflict,error;std::mutex mx,scanMx;
bool seen=false,done=false;int draws=0,width=0,height=0;float projection[16]{};
std::atomic<unsigned long long> beforeUI{0},lateFrames{0};bool lateThisFrame=false;
HGLRC context=nullptr;GLuint program=0,buffer=0,color=0,depth=0;int texW=0,texH=0;
GLuint composite=0,aoBuffer=0,aoTexture=0;
GLuint maskProgram=0,maskBuffer=0,maskTexture=0,maskDepth=0;int maskW=0,maskH=0,maskDraws=0;
std::atomic<unsigned long long> bikeMaskDraws{0},riderMaskDraws{0};
std::atomic<bool> dumpMask{false};
GLuint timers[2]{};bool timerPending=false;
ULONGLONG lastScan=0;
std::string escaped(const std::string& s){std::string out;for(unsigned char c:s){if(c=='"'||c=='\\'){out+='\\';out+=c;}else if(c=='\n')out+="\\n";else if(c=='\r')out+="\\r";else if(c>=32)out+=c;}return out;}
#define FN(ret,name,args) using name##Fn=ret(APIENTRY*)args;name##Fn name=nullptr
FN(GLuint,CreateShader,(GLenum));FN(void,ShaderSource,(GLuint,GLsizei,const char* const*,const GLint*));
FN(void,CompileShader,(GLuint));FN(void,GetShaderiv,(GLuint,GLenum,GLint*));
FN(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei*,char*));FN(void,DeleteShader,(GLuint));
FN(GLuint,CreateProgram,());FN(void,AttachShader,(GLuint,GLuint));FN(void,LinkProgram,(GLuint));
FN(void,GetProgramiv,(GLuint,GLenum,GLint*));FN(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei*,char*));
FN(void,DeleteProgram,(GLuint));FN(void,UseProgram,(GLuint));FN(GLint,GetUniformLocation,(GLuint,const char*));
FN(void,Uniform1i,(GLint,GLint));FN(void,Uniform1f,(GLint,GLfloat));FN(void,Uniform2f,(GLint,GLfloat,GLfloat));
FN(void,Uniform3f,(GLint,GLfloat,GLfloat,GLfloat));
FN(void,UniformMatrix4fv,(GLint,GLsizei,GLboolean,const GLfloat*));FN(void,ActiveTexture,(GLenum));
FN(void,GenFramebuffers,(GLsizei,GLuint*));FN(void,DeleteFramebuffers,(GLsizei,const GLuint*));
FN(void,BindFramebuffer,(GLenum,GLuint));FN(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint));
FN(GLenum,CheckFramebufferStatus,(GLenum));FN(void,BlitFramebuffer,(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum));
FN(void,BindBuffer,(GLenum,GLuint));
FN(void,GenQueries,(GLsizei,GLuint*));FN(void,DeleteQueries,(GLsizei,const GLuint*));
FN(void,QueryCounter,(GLuint,GLenum));FN(void,GetQueryObjectiv,(GLuint,GLenum,GLint*));
FN(void,GetQueryObjectui64v,(GLuint,GLenum,unsigned long long*));
#undef FN
bool functions(){
    bool ok=true;
#define LOAD(name) name=(name##Fn)wglGetProcAddress("gl" #name);if((uintptr_t)name<=3||(intptr_t)name==-1){name=nullptr;ok=false;}
    LOAD(CreateShader);LOAD(ShaderSource);LOAD(CompileShader);LOAD(GetShaderiv);LOAD(GetShaderInfoLog);LOAD(DeleteShader);
    LOAD(CreateProgram);LOAD(AttachShader);LOAD(LinkProgram);LOAD(GetProgramiv);LOAD(GetProgramInfoLog);LOAD(DeleteProgram);
    LOAD(UseProgram);LOAD(GetUniformLocation);LOAD(Uniform1i);LOAD(Uniform1f);LOAD(Uniform2f);LOAD(Uniform3f);LOAD(UniformMatrix4fv);
    LOAD(ActiveTexture);LOAD(GenFramebuffers);LOAD(DeleteFramebuffers);LOAD(BindFramebuffer);LOAD(FramebufferTexture2D);
    LOAD(CheckFramebufferStatus);LOAD(BlitFramebuffer);LOAD(BindBuffer);
#undef LOAD
    GenQueries=(GenQueriesFn)wglGetProcAddress("glGenQueries");DeleteQueries=(DeleteQueriesFn)wglGetProcAddress("glDeleteQueries");
    QueryCounter=(QueryCounterFn)wglGetProcAddress("glQueryCounter");GetQueryObjectiv=(GetQueryObjectivFn)wglGetProcAddress("glGetQueryObjectiv");
    GetQueryObjectui64v=(GetQueryObjectui64vFn)wglGetProcAddress("glGetQueryObjectui64v");
    return ok;
}
void fail(const std::string& message){failed=true;ready=false;std::lock_guard<std::mutex> lock(mx);error=message;logf("graphics: disabled: %s",message.c_str());}
// Screen-space contact occlusion, not ray tracing or a replacement shadow map.
const char* vertex=R"GLSL(#version 120
varying vec2 uv;
void main(){uv=gl_MultiTexCoord0.xy;gl_Position=gl_Vertex;}
)GLSL";
const char* fragment=R"GLSL(#version 120
uniform sampler2D sceneColor,sceneDepth;
uniform mat4 proj;
uniform vec2 pixel;
uniform float amount,radius,bloomAmount;
uniform int sampleCount;
varying vec2 uv;
vec3 position(vec2 p){float d=texture2D(sceneDepth,p).r;float s=proj[2][3];
 float z=proj[3][2]/(s*(d*2.0-1.0)-proj[2][2]);
 return vec3(((p*2.0-1.0)*s-vec2(proj[2][0],proj[2][1]))*z/vec2(proj[0][0],proj[1][1]),z);}
void main(){
 float occlusion=1.0;
 float d=texture2D(sceneDepth,uv).r;
 if(amount>0.0&&d<0.999999&&d>0.000001){
  vec3 p=position(uv);vec3 n=cross(dFdx(p),dFdy(p));n=normalize(n+vec3(0.0000001));if(dot(n,-p)<0.0)n=-n;
  vec2 screenRadius=abs(vec2(proj[0][0],proj[1][1]))*radius*0.5/max(abs(p.z),0.01);
  screenRadius=min(screenRadius,vec2(0.06));float total=0.0;
  float noise=fract(sin(dot(floor(gl_FragCoord.xy),vec2(12.9898,78.233)))*43758.5453)*6.283185;
  for(int i=0;i<32;++i){if(i>=sampleCount)break;
   float f=(float(i)+0.5)/float(sampleCount);float angle=float(i)*2.399963+noise;
   vec2 q=uv+vec2(cos(angle),sin(angle))*screenRadius*sqrt(f);
   if(q.x<=0.0||q.y<=0.0||q.x>=1.0||q.y>=1.0)continue;
   float sd=texture2D(sceneDepth,q).r;if(sd>=0.999999)continue;
   vec3 delta=position(q)-p;float dist=length(delta);
   float horizon=max(dot(n,delta)/max(dist,0.0001)-0.12,0.0);
   total+=horizon*(1.0-smoothstep(radius*0.15,radius,dist));
  }
  occlusion=1.0-clamp(total/float(sampleCount)*amount*3.0,0.0,0.45);
 }
 gl_FragColor=vec4(vec3(occlusion),1.0);
}
)GLSL";
const char* compositeFragment=R"GLSL(#version 120
uniform sampler2D sceneColor,sceneDepth,aoMap,subjectMask;
uniform mat4 proj;uniform vec2 pixel;uniform float bloomAmount,focusMetres,dofAmount;uniform int sampleCount;
uniform int focusSubject,maskReady,pointFocus;
uniform vec3 subjectBlend;
varying vec2 uv;
float distanceAt(vec2 p){float d=texture2D(sceneDepth,p).r;return abs(proj[3][2]/(proj[2][3]*(d*2.0-1.0)-proj[2][2]));}
// Blur circle (pixels) of a surface at distance z while a plugin has the focus: as a lens does it, from the distance alone.
float lensCoc(float z){float d=abs(z-focusMetres)-max(0.04,focusMetres*0.08);return clamp(d/max(z,0.05),0.0,1.0)*dofAmount*0.037/pixel.y;}
void main(){vec4 original=texture2D(sceneColor,uv);float center=distanceAt(uv);float sum=0.0,weight=0.0;
 for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){vec2 q=uv+vec2(float(x),float(y))*pixel*2.0;
  float w=exp(-abs(distanceAt(q)-center)*35.0)/(1.0+float(x*x+y*y));sum+=texture2D(aoMap,q).r*w;weight+=w;}
 vec3 result=original.rgb*(sum/max(weight,0.0001));
 if(dofAmount>0.0&&pointFocus!=0){
  // A plugin's point (API 5): what the plugin shows there is drawn after this pass, so everything in this picture may blur - bike and rider too,
  // across their outlines (the subject blur below keeps outlines sharp on purpose). A surface spreads as far as its own blur circle reaches;
  // what lies behind never spreads over something in front that is sharper.
  float own=lensCoc(center),reach=dofAmount*0.037/pixel.y;
  float count=1.0/max(1.0,own*own*0.05);vec3 blurred=result*count;
  for(int i=0;i<72;++i){float a=float(i)*2.399963,dist=sqrt((float(i)+0.5)/72.0)*reach;
   vec2 q=uv+vec2(cos(a),sin(a))*pixel*dist;float z=distanceAt(q),c=lensCoc(z);
   if(z>center)c=min(c,own);
   float w=smoothstep(dist-1.5,dist+1.5,c)/max(1.0,c*c*0.05);
   blurred+=texture2D(sceneColor,q).rgb*w;count+=w;
  }
  result=blurred/count;
 }else if(dofAmount>0.0){
  float blurOpacity=1.0;
  float band=max(0.35,focusMetres*0.22);
  float coc=clamp((abs(center-focusMetres)-band)/max(center,0.1),0.0,1.0)*dofAmount*24.0;
  vec2 objectGroup=maskReady!=0?texture2D(subjectMask,uv).rg:vec2(0.0);
  vec2 softGroup=vec2(0.0);float coverageWeight=0.0;
  if(maskReady!=0)for(int y=-2;y<=2;++y)for(int x=-2;x<=2;++x){
    float w=exp(-float(x*x+y*y)*0.45);
    softGroup+=texture2D(subjectMask,uv+vec2(float(x),float(y))*pixel*2.0).rg*w;coverageWeight+=w;
  }
  softGroup/=max(coverageWeight,0.0001);
  // A resolved MSAA color pixel may contain a spoke/disc edge even when its
  // selected depth sample belongs to the void behind it. Preserve that edge.
  float edge=0.0;
  for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
   float z=distanceAt(uv+vec2(float(x),float(y))*pixel);
   float nearest=min(center,z);float limit=max(0.06,nearest*0.04);
   edge=max(edge,smoothstep(limit,limit*2.0,abs(z-center)));
  }
  coc*=1.0-edge;
  if(maskReady!=0){
   // Keep real subject pixels sharp, but feather their protection into the
   // adjacent background. Non-selected surfaces lose sharpness gradually at
   // their silhouette instead of receiving a hard binary blur mask.
   vec2 protection=max(objectGroup,smoothstep(vec2(0.0),vec2(0.65),softGroup));
   vec2 defocus=smoothstep(vec2(0.02),vec2(0.95),softGroup);
   // Depth remains the main optical cue. Only a gentle subject bias separates
   // nearby bike/rider surfaces, instead of imposing a uniform heavy blur.
   float bikeBias=dofAmount*6.0*defocus.g,riderBias=dofAmount*6.0*defocus.r;
   float bikeCoc=sqrt(coc*coc+bikeBias*bikeBias)*(1.0-protection.r);
   float riderCoc=sqrt(coc*coc+riderBias*riderBias)*(1.0-protection.g);
   float detailCoc=sqrt(coc*coc+riderBias*riderBias);
   coc=dot(subjectBlend,vec3(bikeCoc,riderCoc,detailCoc));
   float bikeOpacity=(1.0-protection.r)*mix(1.0,defocus.g,objectGroup.g);
   float riderOpacity=(1.0-protection.g)*mix(1.0,defocus.r,objectGroup.r);
   float detailOpacity=mix(1.0,defocus.r,objectGroup.r);
   blurOpacity=clamp(dot(subjectBlend,vec3(bikeOpacity,riderOpacity,detailOpacity)),0.0,1.0);
  }
  if(coc>0.5){vec3 blurred=result;float count=1.0;
   for(int i=0;i<32;++i){if(i>=sampleCount)break;float a=float(i)*2.399963;
    vec2 q=uv+vec2(cos(a),sin(a))*sqrt((float(i)+0.5)/float(sampleCount))*pixel*coc;
    float z=distanceAt(q);
    // Both directions matter: do not pull void/floor color into the bike,
    // or bike color into the background. Blur only within the same depth layer.
    float limit=max(0.06,min(center,z)*0.04);
    float w=1.0-smoothstep(limit,limit*2.0,abs(z-center));
    if(maskReady!=0){vec2 sampleGroup=texture2D(subjectMask,q).rg;
        w*=1.0-smoothstep(0.1,0.7,length(sampleGroup-objectGroup));}
    blurred+=texture2D(sceneColor,q).rgb*texture2D(aoMap,q).r*w;count+=w;
   }
   result=mix(result,blurred/count,smoothstep(0.5,2.5,coc)*blurOpacity);
  }
 }
 if(bloomAmount>0.0){vec3 glow=vec3(0.0);
  for(int i=0;i<24;++i){float a=float(i)*2.399963;float r=3.0+sqrt((float(i)+0.5)/24.0)*25.0;
   vec3 c=texture2D(sceneColor,uv+vec2(cos(a),sin(a))*pixel*r).rgb;
   float bright=smoothstep(0.55,0.95,max(c.r,max(c.g,c.b)));glow+=c*bright;}
  result+=glow*bloomAmount/24.0;
 }
 gl_FragColor=vec4(result,original.a);}
)GLSL";
const char* maskVertex=R"GLSL(#version 120
void main(){gl_Position=ftransform();gl_TexCoord[0]=gl_TextureMatrix[0]*gl_MultiTexCoord0;gl_ClipVertex=gl_ModelViewMatrix*gl_Vertex;}
)GLSL";
const char* maskFragment=R"GLSL(#version 120
uniform sampler2D baseTex;uniform int textured,objectGroup;uniform float cutoff;
void main(){if(textured!=0&&texture2D(baseTex,gl_TexCoord[0].xy).a<cutoff)discard;
gl_FragColor=objectGroup==1?vec4(1,0,0,1):objectGroup==2?vec4(0,1,0,1):vec4(0,0,0,1);}
)GLSL";
GLuint shader(GLenum type,const char* text){GLuint s=CreateShader(type);ShaderSource(s,1,&text,nullptr);CompileShader(s);GLint ok=0;GetShaderiv(s,0x8b81,&ok);
    if(!ok){char message[1024]{};GetShaderInfoLog(s,sizeof message,nullptr,message);DeleteShader(s);fail(message);return 0;}return s;}
bool initGL(){
    if(context!=wglGetCurrentContext()){context=wglGetCurrentContext();program=buffer=color=depth=composite=aoBuffer=aoTexture=0;maskProgram=maskBuffer=maskTexture=maskDepth=0;maskW=maskH=0;texW=texH=0;timers[0]=timers[1]=0;timerPending=false;ready=false;failed=false;}
    if(program)return true;if(!functions()){fail("OpenGL shader/FBO functions unavailable");return false;}
    GLuint v=shader(0x8b31,vertex),f=shader(0x8b30,fragment);if(!v||!f){if(v)DeleteShader(v);if(f)DeleteShader(f);return false;}
    program=CreateProgram();AttachShader(program,v);AttachShader(program,f);LinkProgram(program);DeleteShader(v);DeleteShader(f);
    GLint ok=0;GetProgramiv(program,0x8b82,&ok);if(!ok){char message[1024]{};GetProgramInfoLog(program,sizeof message,nullptr,message);DeleteProgram(program);program=0;fail(message);return false;}
    v=shader(0x8b31,vertex);f=shader(0x8b30,compositeFragment);if(!v||!f){if(v)DeleteShader(v);if(f)DeleteShader(f);return false;}
    composite=CreateProgram();AttachShader(composite,v);AttachShader(composite,f);LinkProgram(composite);DeleteShader(v);DeleteShader(f);
    GetProgramiv(composite,0x8b82,&ok);if(!ok){fail("AO composite shader link failed");return false;}
    v=shader(0x8b31,maskVertex);f=shader(0x8b30,maskFragment);if(!v||!f){if(v)DeleteShader(v);if(f)DeleteShader(f);return false;}
    maskProgram=CreateProgram();AttachShader(maskProgram,v);AttachShader(maskProgram,f);LinkProgram(maskProgram);DeleteShader(v);DeleteShader(f);
    GetProgramiv(maskProgram,0x8b82,&ok);if(!ok){fail("Subject mask shader link failed");return false;}
    GenFramebuffers(1,&maskBuffer);glGenTextures(1,&maskTexture);glGenTextures(1,&maskDepth);
    GenFramebuffers(1,&aoBuffer);glGenTextures(1,&aoTexture);
    GenFramebuffers(1,&buffer);glGenTextures(1,&color);glGenTextures(1,&depth);ready=true;
    if(GenQueries&&QueryCounter&&GetQueryObjectiv&&GetQueryObjectui64v)GenQueries(2,timers);
    logf("graphics: native OpenGL SSAO/bloom shaders ready");return true;
}
void destroy(){if(context==wglGetCurrentContext()){
    if(program&&DeleteProgram)DeleteProgram(program);if(buffer&&DeleteFramebuffers)DeleteFramebuffers(1,&buffer);
    if(color)glDeleteTextures(1,&color);if(depth)glDeleteTextures(1,&depth);}
    if(context==wglGetCurrentContext()){if(composite&&DeleteProgram)DeleteProgram(composite);if(aoBuffer&&DeleteFramebuffers)DeleteFramebuffers(1,&aoBuffer);if(aoTexture)glDeleteTextures(1,&aoTexture);}
    composite=aoBuffer=aoTexture=0;
    if(context==wglGetCurrentContext()){if(maskProgram&&DeleteProgram)DeleteProgram(maskProgram);if(maskBuffer&&DeleteFramebuffers)DeleteFramebuffers(1,&maskBuffer);
        if(maskTexture)glDeleteTextures(1,&maskTexture);if(maskDepth)glDeleteTextures(1,&maskDepth);}
    maskProgram=maskBuffer=maskTexture=maskDepth=0;maskW=maskH=maskDraws=0;
    if(timers[0]&&DeleteQueries&&context==wglGetCurrentContext())DeleteQueries(2,timers);
    timers[0]=timers[1]=0;timerPending=false;
    program=buffer=color=depth=0;texW=texH=0;ready=false;releaseWanted=false;}
void scan(){
    std::lock_guard<std::mutex> scanLock(scanMx);
    if(GetTickCount64()-lastScan<3000)return;lastScan=GetTickCount64();std::string found;
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,GetCurrentProcessId());
    if(snapshot!=INVALID_HANDLE_VALUE){MODULEENTRY32W m{};m.dwSize=sizeof m;
        if(Module32FirstW(snapshot,&m))do{std::wstring name=m.szModule,path=m.szExePath;
            std::transform(name.begin(),name.end(),name.begin(),::towlower);std::transform(path.begin(),path.end(),path.begin(),::towlower);
            if(name.find(L"reshade")!=std::wstring::npos||name.find(L"specialk")!=std::wstring::npos||
               name.find(L"overhaul")!=std::wstring::npos||name.find(L"enbseries")!=std::wstring::npos||
               ((name==L"opengl32.dll"||name==L"dxgi.dll"||name==L"d3d9.dll")&&path.find(L"\\windows\\")==std::wstring::npos)){
                for(wchar_t c:name)found+=c<128?(char)c:'?';break;}
        }while(Module32NextW(snapshot,&m));CloseHandle(snapshot);}
    std::lock_guard<std::mutex> lock(mx);conflict=found;blocked=!found.empty();
}
struct Own {Own(){glcapEnterOwn();}~Own(){glcapLeaveOwn();}};
bool dofHere(){return (dof||plugActive())&&dofStrength>0&&inMenu&&(cinematicCamera||plugActive());}
// the game's own menu (classic interface, F9) in the menus: no effects. Their picture is put over the 3D scene before the 2D UI; the
// classic menu is drawn in a way that start is not seen, and the end-of-frame pass then put the 3D picture over the whole menu
std::atomic<bool> nativeMenu{false};
bool wantedHere(){if(nativeMenu&&inMenu)return false;return bloom||(ao&&strength>0&&(!inMenu||menuAO))||dofHere();}
}
void init(const std::string& path){ini=path;requested=GetPrivateProfileIntA("graphics","enabled",0,path.c_str())!=0;
    ao=GetPrivateProfileIntA("graphics","ao",1,path.c_str())!=0;bloom=GetPrivateProfileIntA("graphics","bloom",0,path.c_str())!=0;
    menuAO=GetPrivateProfileIntA("graphics","menuAO",0,path.c_str())!=0;
    dof=GetPrivateProfileIntA("graphics","dof",0,path.c_str())!=0;
    dofStrength=std::clamp((int)GetPrivateProfileIntA("graphics","dofStrength",55,path.c_str()),0,100);
    strength=std::clamp((int)GetPrivateProfileIntA("graphics","strength",45,path.c_str()),0,100);
    samples=GetPrivateProfileIntA("graphics","quality",16,path.c_str())==32?32:16;lastScan=0;scan();
    life::spawn([]{while(!life::quitting()){scan();for(int i=0;i<30&&!life::quitting();++i)Sleep(100);}});}
void observe(){
    if(!effectOn()||blocked||failed||!wantedHere())return;
    if(done){float p[16];glGetFloatv(GL_PROJECTION_MATRIX,p);if(std::fabs(std::fabs(p[11])-1.f)<.01f&&!lateThisFrame){lateThisFrame=true;++lateFrames;}return;}
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);if(viewport[0]||viewport[1]||viewport[2]<64||viewport[3]<64)return;
    GLint fbo=0;glGetIntegerv(DrawBinding,&fbo);
    static int probes=0;if(probes<3){float p[16];glGetFloatv(GL_PROJECTION_MATRIX,p);logf("graphics: scene probe FBO %d viewport %dx%d projection %.3f %.3f %.3f",fbo,viewport[2],viewport[3],p[0],p[5],p[11]);++probes;}
    if(fbo)return;
    ++draws;glGetFloatv(GL_PROJECTION_MATRIX,projection);
    if(std::fabs(std::fabs(projection[11])-1.f)>.01f||std::fabs(projection[0])<.001f||std::fabs(projection[5])<.001f)return;
    width=viewport[2];height=viewport[3];seen=true;
}
void finish(){
    if(releaseWanted){Own own;destroy();return;}
    if(!seen||done||!effectOn()||blocked||failed||!wantedHere()||draws<3)return;
    done=true;Own own;
    if(!initGL())return;
    {const auto now=GetTickCount64();const float dt=blendTick?std::clamp((now-blendTick)/1000.f,0.f,.1f):1.f/60.f;
        blendTick=now;focusBlend.step(dt,dofHere(),focusSubject);blendAmount=focusBlend.amount();
        plugAmount=std::clamp(plugAmount+(plugFocus?dt:-dt)/.7f,0.f,1.f);const bool tail=plugAmount>0;
        if(plugTail.exchange(tail)&&!tail)focusBlend.reset();}   // (the player's own depth of field fades in again from here)
    if(dofHere()){float eye[3],forward[3];bool valid=glcap::sceneView(eye,forward,nullptr);
        if(valid){float target[3];{std::lock_guard<std::mutex> lock(focusMx);memcpy(target,focusTarget,sizeof target);}
            float desired=0;for(int i=0;i<3;++i)desired+=(target[i]-eye[i])*forward[i];desired=std::fabs(desired);
            valid=std::isfinite(desired)&&desired>.05f&&desired<1000.f;
            if(valid){const auto now=GetTickCount64();float dt=focusTick?std::clamp((now-focusTick)/1000.f,0.f,.1f):.1f;focusTick=now;
                focusDistance=focusValid?focusDistance.load()+(desired-focusDistance.load())*(1-std::exp(-dt/.18f)):desired;}}
        focusValid=valid;
    }else {focusValid=false;focusTick=0;}
    LARGE_INTEGER a,b,f;QueryPerformanceCounter(&a);QueryPerformanceFrequency(&f);
    GLint oldProgram=0,read=0,draw=0,active=0,unpack=0;
    glGetIntegerv(Program,&oldProgram);glGetIntegerv(ReadBinding,&read);glGetIntegerv(DrawBinding,&draw);
    glGetIntegerv(ActiveTex,&active);glGetIntegerv(0x88ef,&unpack);
    if(draw!=0)return;
    glPushAttrib(GL_ALL_ATTRIB_BITS);ActiveTexture(Tex0);BindBuffer(UnpackBuffer,0);
    if(timerPending){GLint available=0;GetQueryObjectiv(timers[1],0x8867,&available);
        if(available){unsigned long long start=0,end=0;GetQueryObjectui64v(timers[0],0x8866,&start);GetQueryObjectui64v(timers[1],0x8866,&end);
            gpuUs=(int)((end-start)/1000);timerPending=false;}}
    const bool measure=timers[0]&&!timerPending;
    if(measure)QueryCounter(timers[0],0x8e28);
    bool valid=true;
    if(texW!=width||texH!=height){
        GLint bits=24,stencil=0;glGetIntegerv(GL_DEPTH_BITS,&bits);glGetIntegerv(GL_STENCIL_BITS,&stencil);
        for(int i=0;i<2;++i){glBindTexture(GL_TEXTURE_2D,i?depth:color);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,i?GL_NEAREST:GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,i?GL_NEAREST:GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
            glTexImage2D(GL_TEXTURE_2D,0,i?(stencil?0x88f0:bits==16?Depth16:bits==32?Depth32:Depth24):GL_RGBA8,width,height,0,i?(stencil?0x84f9:GL_DEPTH_COMPONENT):GL_RGBA,i?(stencil?0x84fa:GL_UNSIGNED_INT):GL_UNSIGNED_BYTE,nullptr);}
        BindFramebuffer(Fbo,buffer);FramebufferTexture2D(Fbo,ColorAttachment,GL_TEXTURE_2D,color,0);FramebufferTexture2D(Fbo,DepthAttachment,GL_TEXTURE_2D,depth,0);
        glDrawBuffer(ColorAttachment);glReadBuffer(ColorAttachment);
        valid=CheckFramebufferStatus(Fbo)==FboComplete;BindFramebuffer(ReadFbo,0);glReadBuffer(GL_BACK);
        texW=width;texH=height;
        glBindTexture(GL_TEXTURE_2D,aoTexture);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,(width+1)/2,(height+1)/2,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        BindFramebuffer(DrawFbo,aoBuffer);FramebufferTexture2D(DrawFbo,ColorAttachment,GL_TEXTURE_2D,aoTexture,0);glDrawBuffer(ColorAttachment);
        valid=valid&&CheckFramebufferStatus(DrawFbo)==FboComplete;
    }
    if(valid){
        BindFramebuffer(ReadFbo,0);BindFramebuffer(DrawFbo,buffer);glReadBuffer(GL_BACK);glDrawBuffer(ColorAttachment);
        glDisable(GL_SCISSOR_TEST);
        static GLenum reportedError=GL_NO_ERROR;
        for(int i=0;i<8;++i){const GLenum previousError=glGetError();if(previousError==GL_NO_ERROR)break;
            if(previousError!=reportedError){logf("graphics: pending GL error 0x%x cleared before resolve",previousError);reportedError=previousError;}}
        BlitFramebuffer(0,0,width,height,0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        const GLenum colorError=glGetError();
        BlitFramebuffer(0,0,width,height,0,0,width,height,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        // Never draw using an unresolved/unsupported depth format.
        const GLenum copyError=glGetError();
        if(copyError!=GL_NO_ERROR||colorError!=GL_NO_ERROR){
            GLint bits=0,stencil=0,sampleCount=0;BindFramebuffer(DrawFbo,0);glGetIntegerv(GL_DEPTH_BITS,&bits);glGetIntegerv(GL_STENCIL_BITS,&stencil);glGetIntegerv(0x80a9,&sampleCount);
            logf("graphics: resolve errors color=0x%x depth=0x%x, default depth=%d stencil=%d samples=%d",colorError,copyError,bits,stencil,sampleCount);
            fail("Scene color/depth resolve failed (MSAA/depth format)");valid=false;}
    }
    if(valid){
        BindFramebuffer(DrawFbo,aoBuffer);glDrawBuffer(ColorAttachment);glViewport(0,0,(width+1)/2,(height+1)/2);
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);
        glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_COLOR_LOGIC_OP);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        ActiveTexture(Tex0);glBindTexture(GL_TEXTURE_2D,color);ActiveTexture(Tex0+1);glBindTexture(GL_TEXTURE_2D,depth);UseProgram(program);
        auto u=[&](const char* n){return GetUniformLocation(program,n);};
        Uniform1i(u("sceneColor"),0);Uniform1i(u("sceneDepth"),1);UniformMatrix4fv(u("proj"),1,GL_FALSE,projection);
        Uniform2f(u("pixel"),1.f/width,1.f/height);Uniform1f(u("amount"),ao&&(!inMenu||menuAO)?strength/100.f:0.f);
        Uniform1f(u("radius"),radiusCm/100.f);Uniform1f(u("bloomAmount"),bloom?.4f:0.f);Uniform1i(u("sampleCount"),samples);
        glBegin(GL_QUADS);glTexCoord2f(0,0);glVertex4f(-1,-1,0,1);glTexCoord2f(1,0);glVertex4f(1,-1,0,1);
        glTexCoord2f(1,1);glVertex4f(1,1,0,1);glTexCoord2f(0,1);glVertex4f(-1,1,0,1);glEnd();
        BindFramebuffer(DrawFbo,0);glDrawBuffer(GL_BACK);glViewport(0,0,width,height);UseProgram(composite);
        ActiveTexture(Tex0+2);glBindTexture(GL_TEXTURE_2D,aoTexture);
        auto c=[&](const char* n){return GetUniformLocation(composite,n);};
        Uniform1i(c("sceneColor"),0);Uniform1i(c("sceneDepth"),1);Uniform1i(c("aoMap"),2);
        ActiveTexture(Tex0+3);glBindTexture(GL_TEXTURE_2D,maskTexture);Uniform1i(c("subjectMask"),3);
        Uniform1i(c("maskReady"),maskDraws>0&&!plugActive()?1:0);Uniform1i(c("focusSubject"),focusSubject);Uniform1i(c("pointFocus"),plugActive()?1:0);
        UniformMatrix4fv(c("proj"),1,GL_FALSE,projection);Uniform2f(c("pixel"),1.f/width,1.f/height);Uniform1f(c("bloomAmount"),bloom?.22f:0.f);
        const float amount=focusBlend.amount();const float normalise=amount>.0001f?1.f/amount:0.f;
        Uniform3f(c("subjectBlend"),focusBlend.weights[0]*normalise,focusBlend.weights[1]*normalise,focusBlend.weights[2]*normalise);
        Uniform1f(c("focusMetres"),focusDistance);Uniform1f(c("dofAmount"),dofHere()&&focusValid?dofStrength/100.f*(plugActive()?plugAmount*plugAmount*(3-2*plugAmount):amount):0.f);Uniform1i(c("sampleCount"),samples);
        glBegin(GL_QUADS);glTexCoord2f(0,0);glVertex4f(-1,-1,0,1);glTexCoord2f(1,0);glVertex4f(1,-1,0,1);
        glTexCoord2f(1,1);glVertex4f(1,1,0,1);glTexCoord2f(0,1);glVertex4f(-1,1,0,1);glEnd();++frames;
    }else if(!failed)fail("Scene framebuffer incomplete");
    if(dumpMask&&maskDraws>0){dumpMask=false;GLint pack=0;glGetIntegerv(0x88ed,&pack);BindBuffer(PackBuffer,0);
        std::vector<unsigned char> image((size_t)width*height*4);BindFramebuffer(ReadFbo,maskBuffer);glReadBuffer(ColorAttachment);
        glReadPixels(0,0,width,height,0x80e1,GL_UNSIGNED_BYTE,image.data());
        BITMAPFILEHEADER file{};BITMAPINFOHEADER info{};file.bfType=0x4d42;file.bfOffBits=sizeof file+sizeof info;file.bfSize=(DWORD)(file.bfOffBits+image.size());
        info.biSize=sizeof info;info.biWidth=width;info.biHeight=height;info.biPlanes=1;info.biBitCount=32;info.biSizeImage=(DWORD)image.size();
        const auto path=ini.substr(0,ini.find_last_of("\\/"))+"\\graphics-subject-mask.bmp";
        if(FILE* f=fopen(path.c_str(),"wb")){fwrite(&file,sizeof file,1,f);fwrite(&info,sizeof info,1,f);fwrite(image.data(),image.size(),1,f);fclose(f);}
        BindBuffer(PackBuffer,pack);
    }
    if(measure){QueryCounter(timers[1],0x8e28);timerPending=true;}
    UseProgram(oldProgram);BindFramebuffer(ReadFbo,read);BindFramebuffer(DrawFbo,draw);BindBuffer(UnpackBuffer,unpack);
    glPopAttrib();ActiveTexture(active);
    QueryPerformanceCounter(&b);cpuUs=(int)((b.QuadPart-a.QuadPart)*1000000/f.QuadPart);
}
void beforeImmediate(){
    if(!seen||done||!effectOn()||blocked||failed)return;
    float p[16];glGetFloatv(GL_PROJECTION_MATRIX,p);GLint fbo=0;glGetIntegerv(DrawBinding,&fbo);
    if(!fbo&&std::fabs(p[11])<.001f){finish();if(done)++beforeUI;}
}
void menu(bool value){inMenu=value;}
void cinematic(bool value){cinematicCamera=value;if(!value){focusValid=false;focusTick=0;focusBlend.reset();blendAmount=0;blendTick=0;plugTail=false;plugAmount=0;}}
void focusPoint(float x,float y,float z){std::lock_guard<std::mutex> lock(focusMx);focusTarget[0]=x;focusTarget[1]=y;focusTarget[2]=z;}
void subject(int group){focusSubject=group>=1&&group<=3?group:1;}
bool needsSubjectMask(){return effectOn()&&!blocked&&!failed&&dofHere()&&!plugActive();}   // (a plugin's point: by depth alone - the mask would keep the bike sharp)
void pluginFocus(bool value,float x,float y,float z){if(value)focusPoint(x,y,z);plugFocus=value;}
bool pluginFocused(){return plugActive();}
void objectDraw(int group,const std::function<void()>& drawGeometry){
    if(!needsSubjectMask()||done)return;
    GLint viewport[4],fbo=0;glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(DrawBinding,&fbo);
    if(fbo||viewport[0]||viewport[1]||viewport[2]<64||viewport[3]<64)return;
    float p[16];glGetFloatv(GL_PROJECTION_MATRIX,p);if(std::fabs(std::fabs(p[11])-1.f)>.01f)return;
    Own own;if(!initGL())return;
    GLint oldProgram=0,read=0,active=0,unpack=0;glGetIntegerv(Program,&oldProgram);glGetIntegerv(ReadBinding,&read);
    glGetIntegerv(ActiveTex,&active);glGetIntegerv(0x88ef,&unpack);glPushAttrib(GL_ALL_ATTRIB_BITS);
    ActiveTexture(Tex0);GLboolean textured=glIsEnabled(GL_TEXTURE_2D);GLint base=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&base);
    textured=base&&(textured||oldProgram!=0); // native shaders need not enable fixed-function texturing
    GLfloat cutoff=.04f;if(glIsEnabled(GL_ALPHA_TEST))glGetFloatv(GL_ALPHA_TEST_REF,&cutoff);
    BindBuffer(UnpackBuffer,0);bool valid=true;
    if(maskW!=viewport[2]||maskH!=viewport[3]){
        for(int i=0;i<2;++i){glBindTexture(GL_TEXTURE_2D,i?maskDepth:maskTexture);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,i?GL_NEAREST:GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,i?GL_NEAREST:GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812f);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812f);
            glTexImage2D(GL_TEXTURE_2D,0,i?Depth24:GL_RGBA8,viewport[2],viewport[3],0,i?GL_DEPTH_COMPONENT:GL_RGBA,i?GL_UNSIGNED_INT:GL_UNSIGNED_BYTE,nullptr);}
        BindFramebuffer(Fbo,maskBuffer);FramebufferTexture2D(Fbo,ColorAttachment,GL_TEXTURE_2D,maskTexture,0);FramebufferTexture2D(Fbo,DepthAttachment,GL_TEXTURE_2D,maskDepth,0);
        glDrawBuffer(ColorAttachment);glReadBuffer(ColorAttachment);valid=CheckFramebufferStatus(Fbo)==FboComplete;
        maskW=viewport[2];maskH=viewport[3];maskDraws=0;
    }else BindFramebuffer(DrawFbo,maskBuffer);
    glDrawBuffer(ColorAttachment);glDisable(GL_SCISSOR_TEST);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthMask(GL_TRUE);
    if(!maskDraws){glClearColor(0,0,0,1);glClearDepth(1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);}
    if(valid){glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_FOG);glDisable(GL_COLOR_LOGIC_OP);
        glBindTexture(GL_TEXTURE_2D,base);UseProgram(maskProgram);
        Uniform1i(GetUniformLocation(maskProgram,"baseTex"),0);Uniform1i(GetUniformLocation(maskProgram,"textured"),textured);
        Uniform1i(GetUniformLocation(maskProgram,"objectGroup"),group);Uniform1f(GetUniformLocation(maskProgram,"cutoff"),std::max(.04f,cutoff));
        drawGeometry();++maskDraws;if(group==1)++bikeMaskDraws;else if(group==2)++riderMaskDraws;
    }
    UseProgram(oldProgram);BindFramebuffer(ReadFbo,read);BindFramebuffer(DrawFbo,fbo);BindBuffer(UnpackBuffer,unpack);glPopAttrib();ActiveTexture(active);
}
void endFrame(){finish();seen=done=false;lateThisFrame=false;draws=0;maskDraws=0;}
void nativeUi(bool value){nativeMenu=value;}
void release(){if(!ready)return;releaseWanted=true;const auto start=GetTickCount64();while(releaseWanted&&GetTickCount64()-start<300)Sleep(5);}
std::string settings(const std::string& query){
    scan();
    if(server::queryParam(query,"dumpMask")=="1")dumpMask=true;
    for(const char* key:{"enabled","ao","bloom","menuAO","dof","dofStrength","strength","quality"}){
        const auto value=server::queryParam(query,key);if(value.empty())continue;
        int v=atoi(value.c_str());
        if(!strcmp(key,"enabled"))requested=v!=0;else if(!strcmp(key,"ao"))ao=v!=0;else if(!strcmp(key,"bloom"))bloom=v!=0;
        else if(!strcmp(key,"menuAO"))menuAO=v!=0;
        else if(!strcmp(key,"dof"))dof=v!=0;
        else if(!strcmp(key,"dofStrength")){v=std::clamp(v,0,100);dofStrength=v;}
        else if(!strcmp(key,"strength")){v=std::clamp(v,0,100);strength=v;}else {v=v==32?32:16;samples=v;}
        WritePrivateProfileStringA("graphics",key,std::to_string(v).c_str(),ini.c_str());
    }
    std::lock_guard<std::mutex> lock(mx);
    return std::string("{\"enabled\":")+(requested?"true":"false")+",\"ao\":"+(ao?"true":"false")+",\"bloom\":"+(bloom?"true":"false")+
        ",\"blocked\":"+(blocked?"true":"false")+",\"ready\":"+(ready?"true":"false")+",\"failed\":"+(failed?"true":"false")+
        ",\"conflict\":\""+conflict+"\",\"error\":\""+escaped(error)+"\",\"strength\":"+std::to_string(strength.load())+
        ",\"focusBlend\":"+std::to_string(blendAmount.load())+",\"subject\":"+std::to_string(focusSubject.load())+",\"bikeMaskDraws\":"+std::to_string(bikeMaskDraws.load())+",\"riderMaskDraws\":"+std::to_string(riderMaskDraws.load())+
        ",\"dof\":"+(dof?"true":"false")+",\"cinematic\":"+(cinematicCamera?"true":"false")+",\"dofActive\":"+(dofHere()&&requested&&!blocked&&!failed?"true":"false")+",\"dofStrength\":"+std::to_string(dofStrength.load())+",\"focusReady\":"+(focusValid?"true":"false")+",\"focusMetres\":"+std::to_string(focusDistance.load())+
        ",\"menuAO\":"+(menuAO?"true":"false")+",\"menu\":"+(inMenu?"true":"false")+",\"applying\":"+(requested&&!blocked&&!failed&&wantedHere()?"true":"false")+
        ",\"beforeUI\":"+std::to_string(beforeUI.load())+",\"lateFrames\":"+std::to_string(lateFrames.load())+
        ",\"quality\":"+std::to_string(samples.load())+",\"frames\":"+std::to_string(frames.load())+",\"cpuUs\":"+std::to_string(cpuUs.load())+",\"gpuUs\":"+std::to_string(gpuUs.load())+"}";
}
}
