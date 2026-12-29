// The HTML layer drawn into the game's own frame (like the Steam overlay), see inframe.h.
//
// WebView2 (composition controller) renders into a Windows.UI.Composition visual that is not on any window. Windows Graphics
// Capture takes that visual's picture (a D3D11 texture, only when it changed); in the game's SwapBuffers the newest picture
// is put into a GL texture and drawn over the finished frame. The interface is part of the game's picture then: it shows in
// every display mode (also where the driver puts a borderless full screen game directly on the monitor), in screenshots and
// in game capture.
// Into GL: on the graphics card (WGL_NV_DX_interop2: NVIDIA, AMD, Intel) or, where that is missing, through memory.
//
// (MinGW's WinRT headers define IReference<BYTE> and IReference<boolean> - the same type there: the first is skipped)
#define ____FIReference_1_BYTE_INTERFACE_DEFINED__
#include <windows.h>
#include <roapi.h>
#include <winstring.h>
#include <d3d11.h>
#include <dxgi.h>
#include <windows.ui.composition.h>
#include <windows.graphics.capture.h>
#include <windows.graphics.directx.direct3d11.h>
#include <GL/gl.h>
#include <algorithm>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>
#include "inframe.h"
#include "modules/glcap.h"

using namespace ABI::Windows::UI::Composition;
namespace Cap = ABI::Windows::Graphics::Capture;
namespace D3 = ABI::Windows::Graphics::DirectX::Direct3D11;

// (outside the anonymous namespace: there GCC sees that nothing implements it and turns every call into a "pure virtual" abort -
// the game crashed with the first picture)
struct IDirect3DDxgiInterfaceAccess : IUnknown { virtual HRESULT STDMETHODCALLTYPE GetInterface(REFIID iid, void** p) = 0; };

// (outside the anonymous namespace like the other interface: IGraphicsCaptureSession5 is missing in the MinGW header; IID from Windows.Graphics.winmd,
// Windows 11 22H2 and newer. Without MinUpdateInterval = 0 the capture hands out pictures at most about every 16 ms)
struct IGraphicsCaptureSession5Min : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_MinUpdateInterval(long long* v) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MinUpdateInterval(long long v) = 0;
};
static const GUID kIID_Session5 = {0x67C0EA62, 0x1F85, 0x5061, {0x92, 0x5A, 0x23, 0x9B, 0xE0, 0xAC, 0x09, 0xCB}};
// 3 buffers (was 2): a picture that is still held while the next arrives does not make the capture skip one; TakeFrame always takes the newest
static const int kPoolBuffers = 3;
namespace inframe {
namespace {
void (*g_log)(const char*, ...) = nullptr;
#define LOG(...) do { if (g_log) g_log(__VA_ARGS__); } while (0)

// ---- game thread: the visual the WebView draws into
void* g_dqc = nullptr;                 // the dispatcher queue controller the compositor needs on this thread
ICompositor* g_compositor = nullptr;
IContainerVisual* g_root = nullptr;
IVisual* g_rootV = nullptr;
IContainerVisual* g_extra = nullptr;   // the second visual (CreateExtraVisual), a child of the root over the page
IVisual* g_extraV = nullptr;
std::atomic<int> g_w{0}, g_h{0};       // the visual's size (= the game window's client area)
std::atomic<bool> g_shown{false};
std::atomic<bool> g_failed{false};
DWORD g_gameThread = 0;

// ---- GL thread: capture and drawing
bool g_capTried = false;
ID3D11Device* g_dev = nullptr;
ID3D11DeviceContext* g_ctx = nullptr;
D3::IDirect3DDevice* g_rtDev = nullptr;
Cap::IGraphicsCaptureItem* g_item = nullptr;
Cap::IDirect3D11CaptureFramePool* g_pool = nullptr;
Cap::IGraphicsCaptureSession* g_session = nullptr;
int g_poolW = 0, g_poolH = 0;
int g_contentW = 0, g_contentH = 0;    // the part of the texture that holds the picture
bool g_have = false;                   // a picture arrived
ULONGLONG g_frames = 0;
// perf: time in the interop lock and in drawing the picture (summed; read and reset by Times)
double g_tLock = 0, g_tUnlock = 0, g_tQuad = 0, g_tTake = 0; unsigned g_tN = 0, g_tCopies = 0;
double Us() { static double inv = 0; LARGE_INTEGER c; if (!inv) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); inv = 1e6 / (double)f.QuadPart; } QueryPerformanceCounter(&c); return (double)c.QuadPart * inv; }

// GL
GLuint g_tex = 0; int g_texW = 0, g_texH = 0;
GLuint g_prog = 0; bool g_progTried = false;
bool g_interop = false;                // WGL_NV_DX_interop2
bool g_forceMemory = false;            // htmlui.ini in_frame_gpu=0 (ForceMemory)
int g_lockFails = 0;                   // the interop lock failed this many frames in a row
HANDLE g_ioDev = nullptr, g_ioObj = nullptr;
ID3D11Texture2D* g_shared = nullptr;   // interop: our texture GL reads (the capture's own buffers rotate)
// interop: GL's own copy of the picture. Locking the shared texture (wglDXLockObjectsNV / Unlock) makes the CPU wait for the graphics
// card - every frame that cost 1 - 9 ms (measured: pit 8.7 ms a frame, 168 -> 77 fps). So the shared texture is locked only when a
// new picture arrived (the page changed), copied into g_own, and every frame draws g_own without a lock.
GLuint g_own = 0; bool g_ownValid = false; bool g_dirty = false;
int g_copyWay = 0;   // 0 = glCopyImageSubData, 1 = blit between two framebuffers (AMD refuses the copy from the interop texture: GL 0x502)
GLuint g_fbo[2] = {0, 0};

ID3D11Texture2D* g_staging = nullptr;  // memory path

// ---- the mouse pointer (SetPointerImage / SetPointer on the game thread, drawn on the GL thread)
std::mutex g_ptrLock;                  // the picture waiting to be uploaded
std::vector<unsigned char> g_ptrPx;    // premultiplied BGRA
int g_ptrW = 0, g_ptrH = 0, g_ptrHx = 0, g_ptrHy = 0;
bool g_ptrNew = false;
std::atomic<HWND> g_ptrWnd{nullptr};   // nullptr = not shown
GLuint g_ptrTex = 0;
POINT g_ptrLast = {-1, -1}; std::atomic<unsigned> g_ptrMoves{0};

const IID kIID_DxgiAccess = {0xa9b3d012, 0x3df2, 0x4ee3, {0xb8, 0xd1, 0x86, 0x95, 0xf4, 0x57, 0xd3, 0xc1}};

template <class T> void rel(T*& p) { if (p) { p->Release(); p = nullptr; } }
HSTRING hs(const wchar_t* s) { HSTRING h = nullptr; WindowsCreateString(s, (UINT32)wcslen(s), &h); return h; }

// ---- GL functions past 1.1
typedef char GLchar;
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_TEXTURE0 0x84C0
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_FRAMEBUFFER 0x8D40
#define GL_SAMPLER_BINDING 0x8919
#define GL_PIXEL_UNPACK_BUFFER 0x88EC
#define GL_PIXEL_UNPACK_BUFFER_BINDING 0x88EF
#define GL_FRAMEBUFFER_SRGB 0x8DB9
#define GL_BGRA 0x80E1
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_ARRAY_BUFFER_BINDING 0x8894
#define GL_ARRAY_BUFFER 0x8892
#define GL_VERTEX_ARRAY_BINDING 0x85B5
#define WGL_ACCESS_READ_ONLY_NV 0x0000
typedef GLuint (APIENTRY* PCreateShader)(GLenum);
typedef void (APIENTRY* PShaderSource)(GLuint, GLsizei, const GLchar* const*, const GLint*);
typedef void (APIENTRY* PCompileShader)(GLuint);
typedef void (APIENTRY* PGetShaderiv)(GLuint, GLenum, GLint*);
typedef GLuint (APIENTRY* PCreateProgram)();
typedef void (APIENTRY* PAttachShader)(GLuint, GLuint);
typedef void (APIENTRY* PLinkProgram)(GLuint);
typedef void (APIENTRY* PGetProgramiv)(GLuint, GLenum, GLint*);
typedef void (APIENTRY* PUseProgram)(GLuint);
typedef GLint (APIENTRY* PGetUniformLocation)(GLuint, const GLchar*);
typedef void (APIENTRY* PUniform1i)(GLint, GLint);
typedef void (APIENTRY* PActiveTexture)(GLenum);
typedef void (APIENTRY* PBindFramebuffer)(GLenum, GLuint);
typedef void (APIENTRY* PBindSampler)(GLuint, GLuint);
typedef void (APIENTRY* PBindBuffer)(GLenum, GLuint);
typedef void (APIENTRY* PBindVertexArray)(GLuint);
typedef HANDLE (WINAPI* PDXOpenDevice)(void*);
typedef BOOL (WINAPI* PDXCloseDevice)(HANDLE);
typedef HANDLE (WINAPI* PDXRegisterObject)(HANDLE, void*, GLuint, GLenum, GLenum);
typedef BOOL (WINAPI* PDXUnregisterObject)(HANDLE, HANDLE);
typedef BOOL (WINAPI* PDXLockObjects)(HANDLE, GLint, HANDLE*);
typedef BOOL (WINAPI* PDXUnlockObjects)(HANDLE, GLint, HANDLE*);
typedef const char* (WINAPI* PGetExtStringARB)(HDC);
typedef void (APIENTRY* PGenFramebuffers)(GLsizei, GLuint*);
typedef void (APIENTRY* PFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef void (APIENTRY* PBlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
typedef GLenum (APIENTRY* PCheckFramebufferStatus)(GLenum);
typedef void (APIENTRY* PCopyImageSubData)(GLuint, GLenum, GLint, GLint, GLint, GLint, GLuint, GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei);
struct {
    PCreateShader createShader; PShaderSource shaderSource; PCompileShader compileShader; PGetShaderiv getShaderiv;
    PCreateProgram createProgram; PAttachShader attachShader; PLinkProgram linkProgram; PGetProgramiv getProgramiv;
    PUseProgram useProgram; PGetUniformLocation getUniformLocation; PUniform1i uniform1i; PActiveTexture activeTexture;
    PBindFramebuffer bindFramebuffer; PBindSampler bindSampler; PBindBuffer bindBuffer; PBindVertexArray bindVertexArray;
    PDXOpenDevice dxOpen; PDXCloseDevice dxClose; PDXRegisterObject dxRegister; PDXUnregisterObject dxUnregister;
    PDXLockObjects dxLock; PDXUnlockObjects dxUnlock;
    PCopyImageSubData copyImage;
    PGenFramebuffers genFramebuffers; PFramebufferTexture2D framebufferTexture2D; PBlitFramebuffer blitFramebuffer; PCheckFramebufferStatus checkFramebufferStatus;
} gl = {};
static HGLRC ownerContext = nullptr;
static int captureFailures = 0, resizeFailures = 0;
static ULONGLONG waitingForPicture = 0, missingContextSince = 0;
template <class T> void gp(T& f, const char* n) {
    auto p = wglGetProcAddress(n);
    auto address = reinterpret_cast<uintptr_t>(p);
    f = address <= 3 || address == UINTPTR_MAX ? nullptr : reinterpret_cast<T>(p);
}
static bool CanBlit() {
    return gl.genFramebuffers && gl.bindFramebuffer && gl.framebufferTexture2D &&
           gl.blitFramebuffer && gl.checkFramebufferStatus;
}
static void CaptureFailed() {
    if (++captureFailures >= 8) { LOG("in-frame: capture failed repeatedly, switching to window composition"); g_failed = true; }
}
using DeleteObject = void (APIENTRY*)(GLuint);
using DeleteFbos = void (APIENTRY*)(GLsizei, const GLuint*);
static DeleteObject deleteShader = nullptr, deleteProgram = nullptr;
static DeleteFbos deleteFbos = nullptr;

bool LoadGl(HDC dc) {
    gp(gl.createShader, "glCreateShader"); gp(gl.shaderSource, "glShaderSource"); gp(gl.compileShader, "glCompileShader");
    gp(gl.getShaderiv, "glGetShaderiv"); gp(gl.createProgram, "glCreateProgram"); gp(gl.attachShader, "glAttachShader");
    gp(gl.linkProgram, "glLinkProgram"); gp(gl.getProgramiv, "glGetProgramiv"); gp(gl.useProgram, "glUseProgram");
    gp(gl.getUniformLocation, "glGetUniformLocation"); gp(gl.uniform1i, "glUniform1i"); gp(gl.activeTexture, "glActiveTexture");
    gp(gl.bindFramebuffer, "glBindFramebuffer"); if (!gl.bindFramebuffer) gp(gl.bindFramebuffer, "glBindFramebufferEXT");
    gp(gl.copyImage, "glCopyImageSubData");   // (OpenGL 4.3: the interop picture copied into our own texture - see g_own)
    gp(gl.genFramebuffers, "glGenFramebuffers"); gp(gl.framebufferTexture2D, "glFramebufferTexture2D");   // (3.0: the same by a blit,
    gp(gl.blitFramebuffer, "glBlitFramebuffer"); gp(gl.checkFramebufferStatus, "glCheckFramebufferStatus");  // where the copy is refused)
    gp(gl.bindSampler, "glBindSampler"); gp(gl.bindBuffer, "glBindBuffer"); gp(gl.bindVertexArray, "glBindVertexArray");
    gp(deleteShader, "glDeleteShader"); gp(deleteProgram, "glDeleteProgram"); gp(deleteFbos, "glDeleteFramebuffers");
    if (!gl.createShader || !gl.shaderSource || !gl.compileShader || !gl.getShaderiv ||
        !gl.createProgram || !gl.attachShader || !gl.linkProgram || !gl.getProgramiv ||
        !gl.getUniformLocation || !gl.uniform1i || !gl.useProgram || !gl.activeTexture) { LOG("in-frame: OpenGL 2.0 functions missing"); return false; }
    PGetExtStringARB ext = nullptr; gp(ext, "wglGetExtensionsStringARB");
    const char* e = ext ? ext(dc) : nullptr;
    if (e && strstr(e, "WGL_NV_DX_interop2")) {
        gp(gl.dxOpen, "wglDXOpenDeviceNV"); gp(gl.dxClose, "wglDXCloseDeviceNV"); gp(gl.dxRegister, "wglDXRegisterObjectNV");
        gp(gl.dxUnregister, "wglDXUnregisterObjectNV"); gp(gl.dxLock, "wglDXLockObjectsNV"); gp(gl.dxUnlock, "wglDXUnlockObjectsNV");
    }
    return true;
}

GLuint Shader(GLenum type, const char* src) {
    GLuint s = gl.createShader(type); if (!s) return 0; gl.shaderSource(s, 1, &src, nullptr); gl.compileShader(s);
    GLint ok = 0; gl.getShaderiv(s, GL_COMPILE_STATUS, &ok); if (!ok && deleteShader) deleteShader(s); return ok ? s : 0;
}
bool Program() {
    if (g_progTried) return g_prog != 0;
    g_progTried = true;
    const GLuint vs = Shader(GL_VERTEX_SHADER, "#version 110\nvarying vec2 uv;\nvoid main() { uv = gl_MultiTexCoord0.xy; gl_Position = gl_Vertex; }\n");
    const GLuint fs = Shader(GL_FRAGMENT_SHADER, "#version 110\nuniform sampler2D t;\nvarying vec2 uv;\nvoid main() { gl_FragColor = texture2D(t, uv); }\n");
    GLuint p = vs && fs ? gl.createProgram() : 0;
    if (p) { gl.attachShader(p, vs); gl.attachShader(p, fs); gl.linkProgram(p); }
    if (deleteShader) { if (vs) deleteShader(vs); if (fs) deleteShader(fs); }
    if (!p) { LOG("in-frame: shader/program creation failed"); return false; }
    GLint ok = 0; gl.getProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { if (deleteProgram) deleteProgram(p); LOG("in-frame: shader not linked"); return false; }
    GLint cur = 0; glGetIntegerv(GL_CURRENT_PROGRAM, &cur);
    gl.useProgram(p); gl.uniform1i(gl.getUniformLocation(p, "t"), 0); gl.useProgram((GLuint)cur);
    g_prog = p; return true;
}

// the D3D11 device on the graphics card that runs the game's OpenGL (laptops: two cards - the interop needs the same one)
IDXGIAdapter1* GlAdapter() {
    const char* v = (const char*)glGetString(GL_VENDOR); std::string s = v ? v : "";
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    const UINT want = s.find("nvidia") != std::string::npos ? 0x10DE : (s.find("amd") != std::string::npos || s.find("ati ") != std::string::npos) ? 0x1002 :
                      s.find("intel") != std::string::npos ? 0x8086 : 0;
    typedef HRESULT (WINAPI* PCreateFactory)(REFIID, void**);
    PCreateFactory cf = (PCreateFactory)GetProcAddress(LoadLibraryW(L"dxgi.dll"), "CreateDXGIFactory1");
    IDXGIFactory1* f = nullptr; if (!cf || FAILED(cf(__uuidof(IDXGIFactory1), (void**)&f)) || !f) return nullptr;
    IDXGIAdapter1* pick = nullptr;
    for (UINT i = 0; want && !pick; i++) {
        IDXGIAdapter1* a = nullptr; if (f->EnumAdapters1(i, &a) == DXGI_ERROR_NOT_FOUND) break;
        DXGI_ADAPTER_DESC1 d; if (SUCCEEDED(a->GetDesc1(&d)) && (d.VendorId == want || (want == 0x1002 && d.VendorId == 0x1022))) pick = a; else a->Release();
    }
    f->Release();
    LOG("in-frame: OpenGL on \"%s\" (%s), %s", v ? v : "?", (const char*)glGetString(GL_RENDERER), pick ? "Direct3D on the same card" : "Direct3D on the default card");
    return pick;
}

bool StartCapture(HDC dc) {
    g_capTried = true;
    if (!g_rootV) return false;
    if (!LoadGl(dc) || !Program()) return false;
    IDXGIAdapter1* ad = GlAdapter();
    HRESULT h = D3D11CreateDevice(ad, ad ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                                  D3D11_SDK_VERSION, &g_dev, nullptr, &g_ctx);
    rel(ad);
    if (FAILED(h)) { LOG("in-frame: Direct3D 11 device 0x%08lx", h); return false; }
    IDXGIDevice* dx = nullptr; g_dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dx);
    typedef HRESULT (WINAPI* PFromDxgi)(IDXGIDevice*, IInspectable**);
    PFromDxgi fd = (PFromDxgi)GetProcAddress(GetModuleHandleW(L"d3d11.dll"), "CreateDirect3D11DeviceFromDXGIDevice");
    IInspectable* wd = nullptr; h = fd && dx ? fd(dx, &wd) : E_NOINTERFACE; rel(dx);
    if (SUCCEEDED(h)) h = wd->QueryInterface(__uuidof(D3::IDirect3DDevice), (void**)&g_rtDev);
    rel(wd);
    if (FAILED(h)) { LOG("in-frame: WinRT Direct3D device 0x%08lx", h); return false; }
    Cap::IGraphicsCaptureItemStatics* is = nullptr;
    HSTRING n = hs(RuntimeClass_Windows_Graphics_Capture_GraphicsCaptureItem);
    h = RoGetActivationFactory(n, __uuidof(Cap::IGraphicsCaptureItemStatics), (void**)&is); WindowsDeleteString(n);
    if (SUCCEEDED(h)) h = is->CreateFromVisual(g_rootV, &g_item);
    rel(is);
    if (FAILED(h) || !g_item) { LOG("in-frame: capture item 0x%08lx (Windows 10 1903 or newer needed)", h); return false; }
    Cap::IDirect3D11CaptureFramePoolStatics2* ps = nullptr;
    n = hs(RuntimeClass_Windows_Graphics_Capture_Direct3D11CaptureFramePool);
    h = RoGetActivationFactory(n, __uuidof(Cap::IDirect3D11CaptureFramePoolStatics2), (void**)&ps); WindowsDeleteString(n);
    g_poolW = g_w > 0 ? g_w.load() : 16; g_poolH = g_h > 0 ? g_h.load() : 16;
    ABI::Windows::Graphics::SizeInt32 sz = {g_poolW, g_poolH};
    if (SUCCEEDED(h)) h = ps->CreateFreeThreaded(g_rtDev, ABI::Windows::Graphics::DirectX::DirectXPixelFormat_B8G8R8A8UIntNormalized, kPoolBuffers, sz, &g_pool);
    rel(ps);
    if (SUCCEEDED(h)) h = g_pool->CreateCaptureSession(g_item, &g_session);
    if (SUCCEEDED(h)) {   // (no mouse pointer in the picture: the real one is on the screen anyway)
        Cap::IGraphicsCaptureSession2* s2 = nullptr;
        if (SUCCEEDED(g_session->QueryInterface(__uuidof(Cap::IGraphicsCaptureSession2), (void**)&s2)) && s2) { s2->put_IsCursorCaptureEnabled(false); s2->Release(); }
        IGraphicsCaptureSession5Min* s5 = nullptr;
        if (SUCCEEDED(g_session->QueryInterface(kIID_Session5, (void**)&s5)) && s5) {
            if (SUCCEEDED(s5->put_MinUpdateInterval(0))) LOG("in-frame: MinUpdateInterval set to 0"); else LOG("in-frame: MinUpdateInterval not available");
            s5->Release();
        } else LOG("in-frame: MinUpdateInterval not available");
        h = g_session->StartCapture();
    }
    if (FAILED(h)) { LOG("in-frame: capture 0x%08lx", h); return false; }
    g_interop = !g_forceMemory && gl.dxOpen && gl.dxClose && gl.dxRegister && gl.dxUnregister && gl.dxLock && gl.dxUnlock && (g_ioDev = gl.dxOpen(g_dev)) != nullptr;
    LOG("in-frame: capture started %dx%d, into OpenGL %s (game thread %lu, GL thread %lu)", g_poolW, g_poolH,
        g_interop ? "on the graphics card (WGL_NV_DX_interop2)" : "through memory", g_gameThread, GetCurrentThreadId());
    return true;
}

void DropTexture() {
    g_have = false;
    if (g_ioObj && gl.dxUnregister) { gl.dxUnregister(g_ioDev, g_ioObj); g_ioObj = nullptr; }
    rel(g_shared); rel(g_staging);
    if (g_tex) { glDeleteTextures(1, &g_tex); g_tex = 0; }
    if (g_own) { glDeleteTextures(1, &g_own); g_own = 0; }
    g_ownValid = false; g_dirty = false;
    g_texW = g_texH = 0;
}
bool EnsureTexture(int w, int h) {
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) return false;
    if (g_tex && w == g_texW && h == g_texH && (g_interop ? g_ioObj && g_shared : g_staging != nullptr)) return true;
    DropTexture();
    glGenTextures(1, &g_tex);
    if (!g_tex) return false;
    GLint was = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &was);
    glBindTexture(GL_TEXTURE_2D, g_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    D3D11_TEXTURE2D_DESC d = {}; d.Width = w; d.Height = h; d.MipLevels = 1; d.ArraySize = 1; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1;
    if (g_interop) {
        d.Usage = D3D11_USAGE_DEFAULT; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (SUCCEEDED(g_dev->CreateTexture2D(&d, nullptr, &g_shared))) g_ioObj = gl.dxRegister(g_ioDev, g_shared, g_tex, GL_TEXTURE_2D, WGL_ACCESS_READ_ONLY_NV);
        if (!g_ioObj) { LOG("in-frame: the graphics card path failed (%lu) - through memory from now on", GetLastError()); rel(g_shared); g_interop = false; }
        else if (gl.copyImage || (CanBlit())) {
            glGenTextures(1, &g_own);
            glBindTexture(GL_TEXTURE_2D, g_own);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
            for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; ++i) {}
            static bool told = false;
            if (!told) { told = true; LOG("in-frame: the picture is copied into an own texture when it changes (no lock in the other frames)"); }
        }
    }
    if (!g_interop) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE, nullptr);
        d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        g_dev->CreateTexture2D(&d, nullptr, &g_staging);
    }
    glBindTexture(GL_TEXTURE_2D, (GLuint)was);
    if (!g_interop && !g_staging) { DropTexture(); return false; }
    g_texW = w; g_texH = h;
    return true;
}

// the newest picture (if any) into the GL texture
void TakeFrame() {
    Cap::IDirect3D11CaptureFrame* f = nullptr, *last = nullptr;
    // Bound the drain even when the producer keeps refilling the queue.
    for (int i = 0; i < kPoolBuffers; ++i) {
        const HRESULT result = g_pool->TryGetNextFrame(&f);
        if (FAILED(result)) { CaptureFailed(); break; }
        if (!f) break; // an unchanged menu is normal
        if (last) last->Release();
        last = f; f = nullptr;
    }
    if (!last) return;
    ABI::Windows::Graphics::SizeInt32 cs = {}; last->get_ContentSize(&cs);
    D3::IDirect3DSurface* surf = nullptr; IDirect3DDxgiInterfaceAccess* acc = nullptr; ID3D11Texture2D* tex = nullptr;
    if (SUCCEEDED(last->get_Surface(&surf)) && surf && SUCCEEDED(surf->QueryInterface(kIID_DxgiAccess, (void**)&acc)) && acc)
        acc->GetInterface(__uuidof(ID3D11Texture2D), (void**)&tex);
    if (tex) {
        D3D11_TEXTURE2D_DESC d; tex->GetDesc(&d);
        if (EnsureTexture((int)d.Width, (int)d.Height)) {
            g_contentW = cs.Width > 0 && cs.Width <= (int)d.Width ? cs.Width : (int)d.Width;
            g_contentH = cs.Height > 0 && cs.Height <= (int)d.Height ? cs.Height : (int)d.Height;
            if (g_interop) {
                g_ctx->CopyResource(g_shared, tex);
                g_ctx->Flush(); captureFailures = 0; g_have = true; g_dirty = true;
            }
            else {
                g_ctx->CopyResource(g_staging, tex);
                D3D11_MAPPED_SUBRESOURCE m;
                if (SUCCEEDED(g_ctx->Map(g_staging, 0, D3D11_MAP_READ, 0, &m))) {
                    GLint was = 0, unpack = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &was);
                    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack); if (unpack && gl.bindBuffer) gl.bindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
                    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
                    glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)(m.RowPitch / 4));
                    glPixelStorei(GL_UNPACK_SKIP_ROWS, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
                    glBindTexture(GL_TEXTURE_2D, g_tex);
                    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, d.Width, d.Height, GL_BGRA, GL_UNSIGNED_BYTE, m.pData);
                    glPopClientAttrib();
                    glBindTexture(GL_TEXTURE_2D, (GLuint)was);
                    if (unpack && gl.bindBuffer) gl.bindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)unpack);
                    g_ctx->Unmap(g_staging, 0);
                    captureFailures = 0; g_have = true;
                } else CaptureFailed();
            }
            if (++g_frames == 1) LOG("in-frame: first picture %dx%d", g_contentW, g_contentH);
        } else CaptureFailed();
    } else CaptureFailed();
    rel(tex); rel(acc); rel(surf); last->Release();
}

// the shared (interop) texture -> g_own, while it is locked. GL_NO_ERROR when it worked.
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
GLenum CopyToOwn() {
    for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; ++i) {}
    if (g_copyWay == 0) {
        if (!gl.copyImage) return GL_INVALID_OPERATION;
        gl.copyImage(g_tex, GL_TEXTURE_2D, 0, 0, 0, 0, g_own, GL_TEXTURE_2D, 0, 0, 0, 0, g_texW, g_texH, 1);
        return glGetError();
    }
    // blit: everything the game may have set is put back (framebuffers, scissor, sRGB)
    GLint rd = 0, dr = 0; glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &rd); glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &dr);
    if (!g_fbo[0]) gl.genFramebuffers(2, g_fbo);
    glPushAttrib(GL_ENABLE_BIT | GL_SCISSOR_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_FRAMEBUFFER_SRGB);
    gl.bindFramebuffer(GL_READ_FRAMEBUFFER, g_fbo[0]);
    gl.framebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_tex, 0);
    gl.bindFramebuffer(GL_DRAW_FRAMEBUFFER, g_fbo[1]);
    gl.framebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_own, 0);
    GLenum e = GL_NO_ERROR;
    if (gl.checkFramebufferStatus && (gl.checkFramebufferStatus(GL_READ_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE || gl.checkFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)) e = 0x0506;
    else { gl.blitFramebuffer(0, 0, g_texW, g_texH, 0, 0, g_texW, g_texH, GL_COLOR_BUFFER_BIT, GL_NEAREST); e = glGetError(); }
    gl.framebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    gl.framebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    gl.bindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)rd); gl.bindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)dr);
    glPopAttrib();
    return e;
}

// The pointer over the layer, at the mouse's position right now. Called inside Quad: blending, program and texture unit 0 are set up, and
// everything is put back there. vw x vh = the viewport = the window's client area.
void DrawPointer(HWND wnd, int vw, int vh) {
    if (g_ptrWnd != wnd) return;
    POINT p;
    if (!GetCursorPos(&p) || !ScreenToClient(wnd, &p) || p.x < 0 || p.y < 0 || p.x >= vw || p.y >= vh) return;
    std::lock_guard<std::mutex> lk(g_ptrLock);
    if (g_ptrNew) {
        g_ptrNew = false;
        if (!g_ptrTex) glGenTextures(1, &g_ptrTex);
        GLint unpack = 0; glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack); if (unpack && gl.bindBuffer) gl.bindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); glPixelStorei(GL_UNPACK_SKIP_ROWS, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glBindTexture(GL_TEXTURE_2D, g_ptrTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, g_ptrW, g_ptrH, 0, GL_BGRA, GL_UNSIGNED_BYTE, g_ptrPx.data());
        glPopClientAttrib();
        if (unpack && gl.bindBuffer) gl.bindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)unpack);
    }
    if (!g_ptrTex) return;
    if (p.x != g_ptrLast.x || p.y != g_ptrLast.y) { g_ptrLast = p; g_ptrMoves++; }
    glBindTexture(GL_TEXTURE_2D, g_ptrTex);
    const float x0 = 2.f * (p.x - g_ptrHx) / vw - 1, x1 = 2.f * (p.x - g_ptrHx + g_ptrW) / vw - 1;
    const float y0 = 1 - 2.f * (p.y - g_ptrHy) / vh, y1 = 1 - 2.f * (p.y - g_ptrHy + g_ptrH) / vh;   // (row 0 = top)
    glBegin(GL_QUADS);
    glTexCoord2f(0, 1); glVertex2f(x0, y1);
    glTexCoord2f(1, 1); glVertex2f(x1, y1);
    glTexCoord2f(1, 0); glVertex2f(x1, y0);
    glTexCoord2f(0, 0); glVertex2f(x0, y0);
    glEnd();
}

void Quad(HWND wnd, GLuint pic) {
    RECT cr; GetClientRect(wnd, &cr);
    const int vw = cr.right - cr.left, vh = cr.bottom - cr.top;
    if (vw <= 0 || vh <= 0 || !g_texW || !g_texH) return;
    // everything the game may have set is put back afterwards
    GLint prog = 0, act = 0, fb = 0, samp = 0, tex = 0, ab = 0, vao = 0;
    glcap::TrackedState ts;
    if (glcap::trackedState(ts)) {   // (kept by the hooks of glcap: asking the driver makes it finish all queued work, every frame)
        prog = ts.prog; act = ts.activeTexture; fb = ts.drawFbo; tex = ts.tex0;
        if (gl.bindSampler) samp = ts.sampler0;
        if (gl.bindBuffer) ab = ts.arrayBuf;
        if (gl.bindVertexArray) vao = ts.vao;
        gl.activeTexture(GL_TEXTURE0);
    } else {
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog); glGetIntegerv(GL_ACTIVE_TEXTURE, &act); glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fb);
        gl.activeTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
        if (gl.bindSampler) glGetIntegerv(GL_SAMPLER_BINDING, &samp);
        if (gl.bindBuffer) glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &ab);
        if (gl.bindVertexArray) glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    }
    // A replacement OpenGL (Dirtworks RTX: draws the 3D scene smaller for DLSS and scales it up) follows the state by the calls it sees;
    // glPopAttrib puts the viewport back without a glViewport call, so it kept ours (the whole window) or the scene's - the picture then
    // showed at the scene's size in the bottom left. With such a replacement the viewport, scissor box and draw buffer are set back by
    // explicit calls as well (the queries cost a little, only there).
    const bool explicitBack = glcap::replacedGl();
    GLint oldVp[4] = {0, 0, 0, 0}, oldSc[4] = {0, 0, 0, 0}, oldDb = GL_BACK; GLboolean oldScOn = GL_FALSE;
    if (explicitBack) { glGetIntegerv(GL_VIEWPORT, oldVp); glGetIntegerv(GL_SCISSOR_BOX, oldSc); glGetIntegerv(GL_DRAW_BUFFER, &oldDb); oldScOn = glIsEnabled(GL_SCISSOR_TEST); }
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    if (fb && gl.bindFramebuffer) gl.bindFramebuffer(GL_FRAMEBUFFER, 0);
    if (samp) gl.bindSampler(0, 0);
    if (ab) gl.bindBuffer(GL_ARRAY_BUFFER, 0);
    if (vao) gl.bindVertexArray(0);
    glDrawBuffer(GL_BACK);
    glViewport(0, 0, vw, vh);
    glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST); glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_FRAMEBUFFER_SRGB);
    glDepthMask(GL_FALSE); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);   // (the picture is premultiplied)
    gl.useProgram(g_prog);
    glBindTexture(GL_TEXTURE_2D, pic);
    {   // the picture as big as the window (the normal case): every pixel taken exactly, no smoothing (text stays as sharp as the
        // page drew it); only while the sizes differ (a moment during a resize) it is scaled smoothly
        const GLint f = (g_contentW == vw && g_contentH == vh) ? GL_NEAREST : GL_LINEAR;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    }
    const float u = (float)g_contentW / g_texW, v = (float)g_contentH / g_texH;   // (row 0 of the picture is its top)
    glBegin(GL_QUADS);
    glTexCoord2f(0, v); glVertex2f(-1, -1);
    glTexCoord2f(u, v); glVertex2f(1, -1);
    glTexCoord2f(u, 0); glVertex2f(1, 1);
    glTexCoord2f(0, 0); glVertex2f(-1, 1);
    glEnd();
    DrawPointer(wnd, vw, vh);
    glPopAttrib();
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex);
    if (samp) gl.bindSampler(0, (GLuint)samp);
    if (ab) gl.bindBuffer(GL_ARRAY_BUFFER, (GLuint)ab);
    if (vao) gl.bindVertexArray((GLuint)vao);
    gl.useProgram((GLuint)prog);
    if (fb && gl.bindFramebuffer) gl.bindFramebuffer(GL_FRAMEBUFFER, (GLuint)fb);
    if (explicitBack) {   // (after the framebuffer is back: the draw buffer belongs to it)
        glDrawBuffer((GLenum)oldDb); glViewport(oldVp[0], oldVp[1], oldVp[2], oldVp[3]); glScissor(oldSc[0], oldSc[1], oldSc[2], oldSc[3]);
        if (oldScOn) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    }
    gl.activeTexture((GLenum)act);
}
}  // namespace

IUnknown* CreateVisual(void (*log)(const char*, ...)) {
    g_log = log;
    g_gameThread = GetCurrentThreadId();
    struct DQOpts { DWORD size; int threadType; int apartment; };   // (dispatcherqueue.h clashes with MinGW's WinRT headers)
    typedef HRESULT (WINAPI* PCreateDQ)(DQOpts, void**);
    PCreateDQ cdq = (PCreateDQ)GetProcAddress(LoadLibraryW(L"CoreMessaging.dll"), "CreateDispatcherQueueController");
    DQOpts o = {sizeof o, 2 /* DQTYPE_THREAD_CURRENT */, 2 /* DQTAT_COM_STA */};
    HRESULT h = cdq ? cdq(o, &g_dqc) : E_NOTIMPL;
    if (FAILED(h)) { LOG("in-frame: dispatcher queue 0x%08lx", h); return nullptr; }
    IInspectable* ci = nullptr; HSTRING n = hs(RuntimeClass_Windows_UI_Composition_Compositor);
    h = RoActivateInstance(n, &ci); WindowsDeleteString(n);
    if (SUCCEEDED(h)) h = ci->QueryInterface(__uuidof(ICompositor), (void**)&g_compositor);
    rel(ci);
    if (SUCCEEDED(h)) h = g_compositor->CreateContainerVisual(&g_root);
    if (SUCCEEDED(h)) h = g_root->QueryInterface(__uuidof(IVisual), (void**)&g_rootV);
    if (FAILED(h)) { LOG("in-frame: composition visual 0x%08lx", h); Shutdown(); return nullptr; }
    LOG("in-frame: composition visual ready");
    return g_rootV;
}

void SetSize(int w, int h) {
    if (!g_rootV || w <= 0 || h <= 0) return;
    ABI::Windows::Foundation::Numerics::Vector2 s = {(float)w, (float)h};
    g_rootV->put_Size(s);
    g_w = w; g_h = h;
}
void SetShown(bool on) { g_shown = on; }
IUnknown* CreateExtraVisual() {
    if (g_extraV) return g_extraV;
    if (!g_compositor || !g_root || g_failed) return nullptr;
    HRESULT h = g_compositor->CreateContainerVisual(&g_extra);
    if (SUCCEEDED(h)) h = g_extra->QueryInterface(__uuidof(IVisual), (void**)&g_extraV);
    IVisualCollection* ch = nullptr;
    if (SUCCEEDED(h)) h = g_root->get_Children(&ch);
    if (SUCCEEDED(h)) h = ch->InsertAtTop(g_extraV);   // (over the page's own visual)
    rel(ch);
    if (FAILED(h)) { LOG("in-frame: second visual 0x%08lx", h); rel(g_extraV); rel(g_extra); return nullptr; }
    LOG("in-frame: second visual ready (MXB-Mods browser)");
    return g_extraV;
}
void SetExtraRect(int x, int y, int w, int h) {
    if (!g_extraV || w <= 0 || h <= 0) return;
    ABI::Windows::Foundation::Numerics::Vector3 o = {(float)x, (float)y, 0.f}; g_extraV->put_Offset(o);
    ABI::Windows::Foundation::Numerics::Vector2 s = {(float)w, (float)h}; g_extraV->put_Size(s);
}
void SetExtraShown(bool on) { if (g_extraV) g_extraV->put_IsVisible(on ? TRUE : FALSE); }
bool Failed() { return g_failed; }
bool Active() { return g_rootV && !g_failed; }
unsigned long long Captured() { return g_frames; }
bool OnGpu() { return g_interop; }

void SetPointerImage(int w, int h, int hotX, int hotY, const unsigned char* bgra) {
    std::lock_guard<std::mutex> lk(g_ptrLock);
    g_ptrPx.assign(bgra, bgra + (size_t)w * h * 4);
    for (size_t i = 0; i < g_ptrPx.size(); i += 4) for (int k = 0; k < 3; k++) g_ptrPx[i + k] = (unsigned char)((g_ptrPx[i + k] * g_ptrPx[i + 3] + 127) / 255);
    g_ptrW = w; g_ptrH = h; g_ptrHx = std::clamp(hotX, 0, w - 1); g_ptrHy = std::clamp(hotY, 0, h - 1);
    g_ptrNew = true;
}
void SetPointer(HWND wnd, bool shown) { g_ptrWnd = shown ? wnd : nullptr; }
unsigned PointerMoves() { return g_ptrMoves.exchange(0); }

void Draw(HDC dc) {
    if (!g_rootV || g_failed) return;
    const HGLRC ctx = wglGetCurrentContext();
    if (!ctx || !dc || wglGetCurrentDC() != dc) {
        if (g_shown && g_w > 0 && g_h > 0) {
            const auto now = GetTickCount64();
            if (!missingContextSince) missingContextSince = now;
            else if (now - missingContextSince >= 5000) {
                LOG("in-frame: no usable GL context for 5s, switching to window composition");
                g_failed = true;
            }
        } else missingContextSince = 0;
        return;
    }
    missingContextSince = 0;
    if (ownerContext && ctx != ownerContext) {
        LOG("in-frame: GL context changed, switching to window composition"); g_failed = true; return;
    }
    ownerContext = ctx;
    if (!g_capTried && !StartCapture(dc)) { g_failed = true; LOG("in-frame: not available - the layer goes back onto the game window"); return; }
    if (!g_pool) return;
    if (FAILED(g_dev->GetDeviceRemovedReason())) { LOG("in-frame: device lost"); g_failed = true; return; }
    // the window changed its size: the capture's buffers too
    const int w = g_w, h = g_h;
    if (w == g_poolW && h == g_poolH) resizeFailures = 0;
    if (w > 0 && h > 0 && (w != g_poolW || h != g_poolH)) {
        ABI::Windows::Graphics::SizeInt32 sz = {w, h};
        if (SUCCEEDED(g_pool->Recreate(g_rtDev, ABI::Windows::Graphics::DirectX::DirectXPixelFormat_B8G8R8A8UIntNormalized, kPoolBuffers, sz))) {
            g_poolW = w; g_poolH = h; resizeFailures = 0; g_have = false; waitingForPicture = 0;
        } else if (++resizeFailures >= 8) {
            LOG("in-frame: capture resize failed repeatedly, switching to window composition");
            g_failed = true; return;
        }
    }
    const double ta = Us();
    TakeFrame();
    g_tTake += Us() - ta;
    if (g_shown && !g_have && w > 0 && h > 0) {
        const auto now = GetTickCount64();
        if (!waitingForPicture) waitingForPicture = now;
        else if (now - waitingForPicture > 5000) { LOG("in-frame: no picture, switching to window composition"); g_failed = true; }
    } else waitingForPicture = 0;
    if (!g_shown || !g_have) return;
    HWND wnd = WindowFromDC(dc);
    if (!wnd) return;
    // the graphics card path that fails while running (a driver whose interop locks fail - AMD / Intel were never tested): 30 frames in
    // a row and the layer goes through memory from then on - nothing at all was drawn before (an invisible interface)
    g_tN++;
    GLuint pic = g_tex; bool unlock = false;
    // (with g_own: only when a new picture arrived. Each copy still costs the lock and the unlock - measured on a Radeon 760M about
    // 1 + 4 ms, the unlock waits for the frame's queued OpenGL work; waiting for the Direct3D copy first did not change that)
    if (g_interop && (!g_own || g_dirty)) {
        const double tb = Us();
        const BOOL locked = gl.dxLock(g_ioDev, 1, &g_ioObj);
        g_tLock += Us() - tb;
        if (!locked) {
            if (++g_lockFails >= 30) { LOG("in-frame: the graphics card path does not lock (%lu) - through memory from now on", GetLastError()); DropTexture(); g_interop = false; g_lockFails = 0; return; }
            if (!g_own || !g_ownValid) return;   // (g_own: the last picture stays on the screen; the copy is tried again next frame)
        } else {
            g_lockFails = 0;
            if (g_own) {
                GLenum e = CopyToOwn();
                if (e != GL_NO_ERROR && g_copyWay == 0 && CanBlit()) {
                    LOG("in-frame: copying the picture refused (GL 0x%x) - by a framebuffer blit from now on", e);
                    g_copyWay = 1; e = CopyToOwn();
                }
                const double tu = Us();
                if (!gl.dxUnlock(g_ioDev, 1, &g_ioObj)) { g_failed = true; return; }
                g_tUnlock += Us() - tu; g_tCopies++;
                if (e != GL_NO_ERROR) {   // (a driver that cannot copy between these textures: the lock every frame, as before)
                    LOG("in-frame: copying the picture failed (GL 0x%x) - locked every frame from now on", e);
                    glDeleteTextures(1, &g_own); g_own = 0; g_ownValid = false;
                    return;
                }
                g_ownValid = true; g_dirty = false;
            } else unlock = true;
        }
    }
    if (g_interop && g_own) pic = g_own;
    const double tq = Us();
    Quad(wnd, pic);
    if (unlock && !gl.dxUnlock(g_ioDev, 1, &g_ioObj)) g_failed = true;
    g_tQuad += Us() - tq;
}
void Times(double& take, double& lock, double& unlock, double& quad, unsigned& n, unsigned& copies) {
    take = g_tTake; lock = g_tLock; unlock = g_tUnlock; quad = g_tQuad; n = g_tN; copies = g_tCopies;
    g_tTake = g_tLock = g_tUnlock = g_tQuad = 0; g_tN = g_tCopies = 0;
}

void ForceMemory(bool on) { g_forceMemory = on; }

void Shutdown() {
    // (GL objects: only while their context is current - at shutdown the game's context may be gone; the process ends or the
    // old core stays loaded, so they are left)
    if (g_session) { ABI::Windows::Foundation::IClosable* c = nullptr; if (SUCCEEDED(g_session->QueryInterface(__uuidof(ABI::Windows::Foundation::IClosable), (void**)&c)) && c) { c->Close(); c->Release(); } }
    if (g_pool) { ABI::Windows::Foundation::IClosable* c = nullptr; if (SUCCEEDED(g_pool->QueryInterface(__uuidof(ABI::Windows::Foundation::IClosable), (void**)&c)) && c) { c->Close(); c->Release(); } }
    rel(g_session); rel(g_pool); rel(g_item);
    if (ownerContext && ownerContext == wglGetCurrentContext()) {
        DropTexture();
        if (g_ptrTex) glDeleteTextures(1, &g_ptrTex);
        if (g_fbo[0] && deleteFbos) deleteFbos(2, g_fbo);
        if (g_prog && deleteProgram) deleteProgram(g_prog);
        if (g_ioDev && gl.dxClose) gl.dxClose(g_ioDev);
    }
    missingContextSince = waitingForPicture = 0; ownerContext = nullptr; gl = {}; g_ioDev = g_ioObj = nullptr;
    g_interop = false; g_lockFails = captureFailures = resizeFailures = g_copyWay = 0; g_frames = 0;
    rel(g_shared); rel(g_staging); rel(g_rtDev); rel(g_ctx); rel(g_dev);
    rel(g_extraV); rel(g_extra); rel(g_rootV); rel(g_root); rel(g_compositor);
    if (g_dqc) { ((IUnknown*)g_dqc)->Release(); g_dqc = nullptr; }
    g_capTried = false; g_have = false; g_tex = 0; g_own = 0; g_ptrTex = 0; { std::lock_guard<std::mutex> lk(g_ptrLock); g_ptrNew = !g_ptrPx.empty(); } g_ptrWnd = nullptr; g_ownValid = false; g_dirty = false; g_fbo[0] = g_fbo[1] = 0; g_texW = g_texH = 0; g_prog = 0; g_progTried = false; g_failed = false;
}
}  // namespace inframe
