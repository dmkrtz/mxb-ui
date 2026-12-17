// "Report a problem": a screenshot of the game as it was the moment before the report window opened (option "Send a
// screenshot of the game"). Taken when the report opens, before the page shows its window: the game's OpenGL image and the
// HTML layer (WebView2 CapturePreview) on top of it, made smaller (at most 1600 wide) and stored as JPEG in memory. It
// leaves the PC only if the player ticks the box and sends; it is dropped when the report window closes.
// Included by htmlui.cpp (Log, g_wv, HandlerBase); WIC does the image work.
#pragma once
#include <wincodec.h>
#include <atomic>
#include <string>
#include <vector>

namespace reportshot {

static std::vector<uint8_t> s_gl; static int s_glW = 0, s_glH = 0;   // BGRA, bottom-up (as glReadPixels gives it)
static IStream* s_html = nullptr;                                  // PNG of the HTML layer
static std::atomic<int> s_stage{0};   // 0 none, 1 GL wanted (game thread), 2 HTML wanted, 3 HTML asked, 4 composing, 5 ready, 6 failed
static ULONGLONG s_since = 0;
static std::string s_jpeg; static int s_w = 0, s_h = 0;

static void Drop() {
    if (s_html) { s_html->Release(); s_html = nullptr; }
    s_gl.clear(); s_gl.shrink_to_fit(); s_jpeg.clear(); s_jpeg.shrink_to_fit(); s_w = s_h = 0; s_stage = 0;
}
static void Request() { Drop(); s_since = GetTickCount64(); s_stage = 1; }
static bool Busy() { const int s = s_stage; return s >= 1 && s <= 4; }
static bool Ready() { return s_stage == 5; }

// the game thread, while it draws (the GL context is current): the game's image
static void GlFrame() {
    if (s_stage != 1) return;
    GLint vp[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, vp);
    if (vp[2] <= 0 || vp[3] <= 0 || vp[2] > 8192 || vp[3] > 8192) { s_stage = 6; return; }
    try {   // (a screenshot must never take the game down: not enough memory = no screenshot)
        s_glW = vp[2]; s_glH = vp[3];
        s_gl.resize((size_t)s_glW * s_glH * 4);
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, s_glW, s_glH, 0x80E1 /*GL_BGRA*/, GL_UNSIGNED_BYTE, s_gl.data());
        s_stage = 2;
    } catch (...) { s_gl.clear(); s_gl.shrink_to_fit(); s_glW = s_glH = 0; s_stage = 6; }
}

static bool Compose() {
    IWICImagingFactory* f = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) return false;
    bool ok = false;
    const int W = s_glW, H = s_glH;
    if (W <= 0 || H <= 0 || s_gl.size() != (size_t)W * H * 4) { f->Release(); return false; }   // (no picture of the game was read)
    std::vector<uint8_t> img((size_t)W * H * 4);
    for (int y = 0; y < H; y++) memcpy(&img[(size_t)y * W * 4], &s_gl[(size_t)(H - 1 - y) * W * 4], (size_t)W * 4);   // (top-down)
    if (s_html) {   // the HTML layer over it (its own alpha), scaled to the game's image
        LARGE_INTEGER z = {}; s_html->Seek(z, STREAM_SEEK_SET, nullptr);
        IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICBitmapScaler* sc = nullptr; IWICFormatConverter* cv = nullptr;
        if (SUCCEEDED(f->CreateDecoderFromStream(s_html, nullptr, WICDecodeMetadataCacheOnDemand, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr)) &&
            SUCCEEDED(f->CreateBitmapScaler(&sc)) && SUCCEEDED(sc->Initialize(fr, W, H, WICBitmapInterpolationModeFant)) &&
            SUCCEEDED(f->CreateFormatConverter(&cv)) &&
            SUCCEEDED(cv->Initialize(sc, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
            std::vector<uint8_t> h((size_t)W * H * 4);
            if (SUCCEEDED(cv->CopyPixels(nullptr, W * 4, (UINT)h.size(), h.data())))
                for (size_t i = 0; i < h.size(); i += 4) {
                    const unsigned a = h[i + 3];
                    for (int c = 0; c < 3; c++) img[i + c] = (uint8_t)((h[i + c] * a + img[i + c] * (255 - a) + 127) / 255);
                }
        }
        if (cv) cv->Release(); if (sc) sc->Release(); if (fr) fr->Release(); if (dec) dec->Release();
    }
    for (size_t i = 3; i < img.size(); i += 4) img[i] = 255;
    // smaller (at most 1600 wide) and as JPEG
    int ow = W, oh = H; if (ow > 1600) { oh = (int)((double)H * 1600 / W + .5); ow = 1600; }
    IWICBitmap* bm = nullptr; IWICBitmapScaler* sc2 = nullptr; IStream* out = nullptr; IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* fe = nullptr; IPropertyBag2* bag = nullptr;
    if (SUCCEEDED(f->CreateBitmapFromMemory(W, H, GUID_WICPixelFormat32bppBGRA, W * 4, (UINT)img.size(), img.data(), &bm)) &&
        SUCCEEDED(f->CreateBitmapScaler(&sc2)) && SUCCEEDED(sc2->Initialize(bm, ow, oh, WICBitmapInterpolationModeFant)) &&
        SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &out)) && SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &enc)) &&
        SUCCEEDED(enc->Initialize(out, WICBitmapEncoderNoCache)) && SUCCEEDED(enc->CreateNewFrame(&fe, &bag))) {
        PROPBAG2 opt = {}; opt.pstrName = (LPOLESTR)L"ImageQuality";
        VARIANT v = {}; v.vt = VT_R4; v.fltVal = 0.82f;
        bag->Write(1, &opt, &v);
        WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
        IWICFormatConverter* cv2 = nullptr;
        if (SUCCEEDED(fe->Initialize(bag)) && SUCCEEDED(fe->SetSize(ow, oh)) && SUCCEEDED(fe->SetPixelFormat(&pf)) &&
            SUCCEEDED(f->CreateFormatConverter(&cv2)) &&
            SUCCEEDED(cv2->Initialize(sc2, pf, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(fe->WriteSource(cv2, nullptr)) && SUCCEEDED(fe->Commit()) && SUCCEEDED(enc->Commit())) {
            HGLOBAL g = nullptr;
            if (SUCCEEDED(GetHGlobalFromStream(out, &g))) {
                STATSTG st = {}; out->Stat(&st, STATFLAG_NONAME);
                const void* p = GlobalLock(g);
                if (p) { s_jpeg.assign((const char*)p, (size_t)st.cbSize.QuadPart); GlobalUnlock(g); s_w = ow; s_h = oh; ok = !s_jpeg.empty(); }
            }
        }
        if (cv2) cv2->Release();
    }
    if (bag) bag->Release(); if (fe) fe->Release(); if (enc) enc->Release(); if (out) out->Release(); if (sc2) sc2->Release(); if (bm) bm->Release();
    f->Release();
    return ok;
}
static DWORD WINAPI ComposeThread(void*) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    bool ok = false;
    try { ok = Compose(); } catch (...) { ok = false; s_jpeg.clear(); }   // (bad_alloc or any other C++ exception: no screenshot, no crash - reported 2026-12-17, issue #24)
    CoUninitialize();
    s_gl.clear(); s_gl.shrink_to_fit();
    if (s_html) { s_html->Release(); s_html = nullptr; }
    s_stage = ok ? 5 : 6;
    Log("report: screenshot %s (%dx%d, %d KB)", ok ? "taken" : "failed", s_w, s_h, (int)(s_jpeg.size() / 1024));
    return 0;
}
static void StartCompose() {
    s_stage = 4;
    HANDLE t = CreateThread(nullptr, 0, ComposeThread, nullptr, 0, nullptr);
    if (t) CloseHandle(t); else s_stage = 6;
}

static std::string Base64(const std::string& in) {
    static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o; o.reserve((in.size() + 2) / 3 * 4);
    for (size_t i = 0; i < in.size(); i += 3) {
        const unsigned b = ((unsigned char)in[i] << 16) | (i + 1 < in.size() ? (unsigned char)in[i + 1] << 8 : 0) | (i + 2 < in.size() ? (unsigned char)in[i + 2] : 0);
        o += k[(b >> 18) & 63]; o += k[(b >> 12) & 63];
        o += i + 1 < in.size() ? k[(b >> 6) & 63] : '='; o += i + 2 < in.size() ? k[b & 63] : '=';
    }
    return o;
}

}  // namespace reportshot
