// The game's sprites by handle: an image cell of a list (the replay's standings: the bike's team.tga, the rider's status P / chequered flag)
// holds a sprite handle of the game's own sprite table. The picture is read from the game's GL texture once (at the frame end, where the GL
// context is ours to use) and sent to the page as RGBA; the page draws it into the cell (widgets.js, MXB.sprite). Any failure leaves the
// cell empty - nothing here may ever take the game down (every game pointer is checked, GL state is put back).
#pragma once
#include <set>
#include <map>
namespace sprites {

static std::set<int> s_sent;               // handles whose picture the page has
static std::map<int, int> s_tries;         // handle -> failed attempts (the sprite may not be loaded yet)
static std::map<int, ULONGLONG> s_retryAt;

static std::string B64(const unsigned char* d, size_t n) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o; o.reserve((n + 2) / 3 * 4);
    for (size_t i = 0; i < n; i += 3) {
        unsigned v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        o += t[v >> 18 & 63]; o += t[v >> 12 & 63]; o += i + 1 < n ? t[v >> 6 & 63] : '='; o += i + 2 < n ? t[v & 63] : '=';
    }
    return o;
}
// the GL texture of a sprite handle (frame 0), 0 = unknown
static unsigned TextureOf(int handle) {
    if (!G.gSpriteMgr || !G.fnSpriteFind) return 0;
    const uintptr_t mgrAt = A(G.gSpriteMgr);
    if (!items::Readable(mgrAt)) return 0;
    const uintptr_t mgr = rd<uintptr_t>(mgrAt);
    if (!items::Readable(mgr) || !items::Readable(mgr + 8)) return 0;
    const int count = rd<int>(mgr);
    if (count <= 0 || count > 1000000) return 0;
    typedef uintptr_t (*FnFind)(uintptr_t, int);
    const uintptr_t res = ((FnFind)A(G.fnSpriteFind))(mgr, handle);
    if (!res || !items::Readable(res + 0x128) || !items::Readable(res + 0x108)) return 0;
    const uintptr_t frames = rd<uintptr_t>(res + 0x128);
    const int n = rd<int>(res + 0x108);
    if (!frames || n < 1 || n > 4096 || !items::Readable(frames + 8)) return 0;
    return rd<unsigned>(frames + 8);
}
// reads the texture (GL thread); false = not possible now
static bool Read(unsigned tex, int& w, int& h, std::vector<unsigned char>& px) {
    if (!tex || !glIsTexture(tex)) return false;
    GLint was = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &was);
    glBindTexture(GL_TEXTURE_2D, tex);
    GLint lw = 0, lh = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &lw);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &lh);
    bool ok = lw > 0 && lh > 0 && lw <= 512 && lh <= 512;
    if (ok) {
        typedef void (APIENTRY* BindBuffer)(GLenum, GLuint);
        BindBuffer bind = (BindBuffer)wglGetProcAddress("glBindBuffer");
        if ((ULONG_PTR)bind < 4 || (ULONG_PTR)bind == (ULONG_PTR)-1) bind = nullptr;
        GLint packBuf = 0, pack = 4;
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        if (bind) { glGetIntegerv(0x88ED /*GL_PIXEL_PACK_BUFFER_BINDING*/, &packBuf); bind(0x88EB, 0); }
        glPixelStorei(GL_PACK_ROW_LENGTH, 0); glPixelStorei(GL_PACK_SKIP_ROWS, 0); glPixelStorei(GL_PACK_SKIP_PIXELS, 0); glPixelStorei(GL_PACK_ALIGNMENT, 1);
        px.assign((size_t)lw * lh * 4, 0);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        if (bind) bind(0x88EB, (GLuint)packBuf);
        glPopClientAttrib();
        (void)pack;
        w = lw; h = lh;
    }
    glBindTexture(GL_TEXTURE_2D, (GLuint)was);
    return ok;
}
// at the frame end: the pictures of the handles lists have shown since the last frame
static void Flush() {
    auto& want = items::SpriteWants();
    if (want.empty()) return;
    std::vector<int> todo; todo.swap(want);
    const ULONGLONG now = GetTickCount64();
    int budget = 6;   // (a few per frame)
    for (int h : todo) {
        if (budget <= 0) break;
        if (s_sent.count(h)) continue;
        auto ra = s_retryAt.find(h); if (ra != s_retryAt.end() && now < ra->second) continue;
        if (s_tries[h] >= 5) continue;
        budget--;
        int w = 0, hh = 0; std::vector<unsigned char> px;
        if (!Read(TextureOf(h), w, hh, px)) { s_tries[h]++; s_retryAt[h] = now + 1500; if (s_tries[h] == 5) Log("sprite %d: not readable - the cell stays empty", h); continue; }
        std::string b = B64(px.data(), px.size());
        std::string m = "{\"type\":\"sprite\",\"h\":" + std::to_string(h) + ",\"w\":" + std::to_string(w) + ",\"ht\":" + std::to_string(hh) + ",\"d\":\"" + b + "\"}";
        std::wstring wm(m.begin(), m.end());
        PostJs(wm.c_str());
        s_sent.insert(h);
        Log("sprite %d: %dx%d sent to the page", h, w, hh);
    }
}
// the page was reloaded (theme change): it has none of them any more
static void Forget() { s_sent.clear(); s_tries.clear(); s_retryAt.clear(); }
}  // namespace sprites
