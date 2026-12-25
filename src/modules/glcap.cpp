#include "glcap.h"
#include "graphics.h"

#include <windows.h>
#include <GL/gl.h>

#include <atomic>
#include <intrin.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include <mutex>
#include <unordered_map>

#include "MinHook.h"
#include "life.h"
#include "nativetext.h"

void logf(const char* fmt, ...);

namespace glcap {
bool skipDraw(GLuint s, GLuint e, GLsizei n, const void* i);
int graphicsDrawGroup();
namespace {

std::string g_file;
std::atomic<int> g_state{0};  // 0 idle, 1 armed (wait for swap), 2 capturing
FILE* g_out = nullptr;
long g_lines = 0;
const long kMaxLines = 400000;
// our own GL calls (overlay) are not logged. A thread_local costs here: MinGW emulates it (__emutls_get_address -> pthread_getspecific with
// a lock) and every hooked GL call of the game asked it. So: a plain counter says whether ANY thread is inside; only then the thread's own
// count is looked at (the game's calls come when nobody is inside - almost always - and read one plain int).
std::atomic<int> g_insideAny{0};
thread_local int t_insideTls = 0;
struct InsideVar {
    operator int() const { return g_insideAny.load(std::memory_order_relaxed) ? t_insideTls : 0; }
    InsideVar& operator++() { ++t_insideTls; g_insideAny.fetch_add(1, std::memory_order_relaxed); return *this; }
    InsideVar& operator--() { --t_insideTls; g_insideAny.fetch_sub(1, std::memory_order_relaxed); return *this; }
} t_inside;
unsigned long long g_nCalls = 0;   // (hooked GL calls of the game, for the sampling profile - src/prof.h; read from another thread: a rough number is enough)

std::mutex g_texMx;
std::unordered_map<unsigned, std::pair<int, int>> g_texSize;
GLuint g_bound2D = 0;

// Quad assembly for nativetext (always on, game calls only).
GLenum g_mode = 0;
int g_nv = 0;
float g_uv[4][2], g_xy[4][2], g_lastUv[2];
bool g_tex2D = false;
unsigned g_sizeTex = ~0u; int g_sizeW = 0, g_sizeH = 0;  // cache for the bound texture

bool g_quadsWanted = false;   // a font is loaded (nativetext): only then the game's glyph quads are put together (set once a frame)
inline void vtx(float x, float y) {
    if (!g_quadsWanted) return;
    if (t_inside || g_nv >= 4) { if (!t_inside) ++g_nv; return; }
    g_uv[g_nv][0] = g_lastUv[0]; g_uv[g_nv][1] = g_lastUv[1];
    g_xy[g_nv][0] = x; g_xy[g_nv][1] = y;
    ++g_nv;
}

bool on() { return g_state == 2 && g_out && t_inside == 0 && g_lines < kMaxLines; }
#define LOG(...) do { if (on()) { fprintf(g_out, __VA_ARGS__); fputc('\n', g_out); ++g_lines; } } while (0)

// ---- hooked functions ----
#define DECL(ret, name, params) using name##_t = ret(APIENTRY*) params; name##_t o_##name = nullptr;
DECL(void, glBindTexture, (GLenum, GLuint))
DECL(void, glDeleteTextures, (GLsizei, const GLuint*))
DECL(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*))
DECL(void, glBegin, (GLenum))
DECL(void, glEnd, ())
DECL(void, glVertex2f, (GLfloat, GLfloat))
DECL(void, glVertex2i, (GLint, GLint))
DECL(void, glVertex3f, (GLfloat, GLfloat, GLfloat))
DECL(void, glVertex2fv, (const GLfloat*))
DECL(void, glVertex3fv, (const GLfloat*))
DECL(void, glTexCoord2f, (GLfloat, GLfloat))
DECL(void, glTexCoord2fv, (const GLfloat*))
DECL(void, glColor4ub, (GLubyte, GLubyte, GLubyte, GLubyte))
DECL(void, glColor4f, (GLfloat, GLfloat, GLfloat, GLfloat))
DECL(void, glColor4fv, (const GLfloat*))
DECL(void, glDrawArrays, (GLenum, GLint, GLsizei))
DECL(void, glDrawElements, (GLenum, GLsizei, GLenum, const void*))
DECL(void, glVertexPointer, (GLint, GLenum, GLsizei, const void*))
DECL(void, glTexCoordPointer, (GLint, GLenum, GLsizei, const void*))
DECL(void, glColorPointer, (GLint, GLenum, GLsizei, const void*))
DECL(void, glOrtho, (GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble))
DECL(void, glLoadMatrixf, (const GLfloat*))
DECL(void, glCallList, (GLuint))
DECL(void, glEnable, (GLenum))
DECL(void, glDisable, (GLenum))
DECL(void, glBlendFunc, (GLenum, GLenum))
DECL(void, glMatrixMode, (GLenum))
DECL(void, glFrustum, (GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble))
DECL(void, glLoadMatrixd, (const GLdouble*))
DECL(void, glMultMatrixf, (const GLfloat*))
DECL(void, glMultMatrixd, (const GLdouble*))
DECL(void, glViewport, (GLint, GLint, GLsizei, GLsizei))
DECL(void, glLoadIdentity, ())
DECL(void, glClear, (GLbitfield))
DECL(void, glPushMatrix, ())
DECL(void, glPopMatrix, ())
DECL(void, glTexGeni, (GLenum, GLenum, GLint))
DECL(void, glTexGenfv, (GLenum, GLenum, const GLfloat*))
DECL(void, glTexGendv, (GLenum, GLenum, const GLdouble*))
DECL(void, glLightfv, (GLenum, GLenum, const GLfloat*))
DECL(void, glClearColor, (GLclampf, GLclampf, GLclampf, GLclampf))
DECL(void, glFogfv, (GLenum, const GLfloat*))

// ---- menu background (the Scene panel's colour) ----
// The menus' backdrop is a dome (16 x 2048 gradient texture) and a floor plate
// (2048 x 2048 texture, the dirt patch in its middle). With a colour of ours:
//  - the dome texture becomes that colour,
//  - the floor texture keeps its pattern and the dirt, tinted towards the colour,
//    and fades into the colour towards the plate's edges - in every mip level
//    (from afar the game samples the smaller ones),
//  - the floor is drawn without the light it gets regardless of its texture: the
//    game's floor shader adds the material's ambient (1.0) untextured, which shows
//    the whole plate as a grey square on a dark colour (see floorLighting).
// Both textures are recognised by their draws in the main pass (the floor: the large
// square texture from the dome's vertex buffer), so this also works after a core swap. The
// originals are kept in files and come back when the colour is switched off.
std::mutex g_bgMx;
bool g_bgWant = false, g_bgApplied = false;
float g_bgCol[3] = {0, 0, 0}, g_bgAppliedCol[3] = {-1, -1, -1};
int g_drawsAfterClear = 0;     // main-pass draws since its depth clear
bool g_awaitFloor = false;     // the main pass just cleared its depth: dome, then floor follow
GLuint g_floorTexSeen = 0, g_domeTexSeen = 0, g_domeBuf = 0;   // (the backdrop model's vertex buffer)
// The clear colour (seen outside the dome) and the fog colour (distant things fade into
// it - the floor too) follow our colour; the game's own are kept and come back.
float g_gameClear[4] = {0.5f, 0.5f, 0.5f, 1}, g_gameFog[4] = {0.5f, 0.5f, 0.5f, 1};
bool g_gameFogKnown = false;
void APIENTRY h_glClearColor(GLclampf r, GLclampf g, GLclampf b, GLclampf a) { ++g_nCalls;
    LOG("ClearColor %.3f %.3f %.3f %.3f (ours %d)", r, g, b, a, (int)g_bgApplied);
    if (!t_inside) {
        g_gameClear[0] = r; g_gameClear[1] = g; g_gameClear[2] = b; g_gameClear[3] = a;
        if (g_bgApplied) { o_glClearColor(g_bgCol[0], g_bgCol[1], g_bgCol[2], a); return; }
    }
    o_glClearColor(r, g, b, a);
}
void APIENTRY h_glFogfv(GLenum p, const GLfloat* v) { ++g_nCalls;
    LOG("Fogfv 0x%x %.3f %.3f %.3f %.3f (ours %d)", p, v ? v[0] : 0, v ? v[1] : 0, v ? v[2] : 0, v ? v[3] : 0, (int)g_bgApplied);
    if (!t_inside && p == GL_FOG_COLOR && v) {
        memcpy(g_gameFog, v, sizeof g_gameFog);
        g_gameFogKnown = true;
        if (g_bgApplied) { const GLfloat c[4] = {g_bgCol[0], g_bgCol[1], g_bgCol[2], v[3]}; o_glFogfv(p, c); return; }
    }
    o_glFogfv(p, v);
}
struct Recolour {
    const char* name;
    GLuint tex = 0;
    int w = 0, h = 0;
    std::vector<unsigned char> orig;
};
Recolour g_dome{"backdrop_dome"}, g_floor{"backdrop_floor"};
uint64_t g_backdropGeneration = 0;   // GL names can be reused, even at the same dimensions
// The game's own pixels: from the file of an earlier run (a swapped core may find the texture
// recoloured already); only the very first time read from GL (bound texture, GL thread).
std::string originalFile(const Recolour& r) {
    return g_file.substr(0, g_file.find_last_of("\\/")) + "\\" + r.name + "_" + std::to_string(r.w) + "x" + std::to_string(r.h) + ".rgba";
}
bool loadOriginalFile(const Recolour& r, std::vector<unsigned char>& px) {   // (any thread)
    const size_t n = (size_t)r.w * r.h * 4;
    px.resize(n);
    bool have = false;
    if (FILE* in = fopen(originalFile(r).c_str(), "rb")) { have = fread(px.data(), 1, n, in) == n; fclose(in); }
    if (!have) px.clear();
    return have;
}
void loadOriginalGL(Recolour& r) {   // (GL thread, texture bound; no file yet)
    r.orig.resize((size_t)r.w * r.h * 4);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, r.orig.data());
    if (FILE* out = fopen(originalFile(r).c_str(), "wb")) { fwrite(r.orig.data(), 1, r.orig.size(), out); fclose(out); }
}
// Game uploads may leave row strides or pixel-buffer bindings behind. Our CPU
// pointers must never be interpreted as offsets into the game's transfer buffer.
struct PixelTransfer {
    using BindBuffer = void(APIENTRY*)(GLenum, GLuint);
    BindBuffer bind = (BindBuffer)wglGetProcAddress("glBindBuffer");
    GLint pack = 0, unpack = 0;
    PixelTransfer() {
        if ((ULONG_PTR)bind < 4 || (ULONG_PTR)bind == (ULONG_PTR)-1) bind = nullptr;
        glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        if (bind) {
            glGetIntegerv(0x88ED /*GL_PIXEL_PACK_BUFFER_BINDING*/, &pack);
            glGetIntegerv(0x88EF /*GL_PIXEL_UNPACK_BUFFER_BINDING*/, &unpack);
            bind(0x88EB /*GL_PIXEL_PACK_BUFFER*/, 0);
            bind(0x88EC /*GL_PIXEL_UNPACK_BUFFER*/, 0);
        }
        for (GLenum p : {GL_PACK_ROW_LENGTH, GL_PACK_SKIP_ROWS, GL_PACK_SKIP_PIXELS,
                         GL_UNPACK_ROW_LENGTH, GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_PIXELS}) glPixelStorei(p, 0);
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    }
    ~PixelTransfer() {
        glPopClientAttrib();
        if (bind) { bind(0x88EB, pack); bind(0x88EC, unpack); }
    }
};
// Level 0 and all smaller mip levels (each a 2x2 average of the one above) - computed off the
// GL thread; uploaded on it as far as the texture has those levels.
using Levels = std::vector<std::vector<unsigned char>>;
Levels mips(std::vector<unsigned char> px, int w, int h) {
    Levels out;
    out.push_back(std::move(px));
    for (int level = 1; level < 16 && (w > 1 || h > 1); ++level) {
        const std::vector<unsigned char>& cur = out.back();
        const int nw = (std::max)(1, w / 2), nh = (std::max)(1, h / 2);
        std::vector<unsigned char> next((size_t)nw * nh * 4, 0);
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x) {
                const int x0 = (std::min)(w - 1, 2 * x), x1 = (std::min)(w - 1, 2 * x + 1);
                const int y0 = (std::min)(h - 1, 2 * y), y1 = (std::min)(h - 1, 2 * y + 1);
                for (int c = 0; c < 4; ++c) {
                    const int sum = cur[((size_t)y0 * w + x0) * 4 + c] + cur[((size_t)y0 * w + x1) * 4 + c] +
                                    cur[((size_t)y1 * w + x0) * 4 + c] + cur[((size_t)y1 * w + x1) * 4 + c];
                    next[((size_t)y * nw + x) * 4 + c] = (unsigned char)((sum + 2) / 4);
                }
            }
        out.push_back(std::move(next));
        w = nw; h = nh;
    }
    return out;
}
void uploadLevels(const Recolour& r, const Levels& lv) {   // (GL thread, texture bound)
    int w = r.w, h = r.h;
    for (size_t level = 0; level < lv.size(); ++level) {
        {
            GLint lw = 0, lh = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, (GLint)level, GL_TEXTURE_WIDTH, &lw);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, (GLint)level, GL_TEXTURE_HEIGHT, &lh);
            if (lw != w || lh != h) break;   // no (more) mip levels
        }
        glTexSubImage2D(GL_TEXTURE_2D, (GLint)level, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, lv[level].data());
        w = (std::max)(1, w / 2); h = (std::max)(1, h / 2);
    }
}
// The floor in our colour: the grey ground tinted to a floor tone a little lighter than
// the colour (its pattern stays), the dirt (coloured pixels) as it is, and towards the
// plate's edges everything fades into the colour itself; the floor's light is scaled to
// exactly 1 where it is unshadowed (floorLighting), so the edge shows as the colour.
constexpr double kFloorGain = 1.0;
std::vector<unsigned char> tintedFloor(const Recolour& r, const float col[3]) {
    const size_t n = r.orig.size();
    const unsigned char* o = r.orig.data();
    auto dirtOf = [&](size_t i) {   // 0 = grey ground, 1 = dirt
        const double mx = (std::max)({(double)o[i], (double)o[i + 1], (double)o[i + 2]});
        const double mn = (std::min)({(double)o[i], (double)o[i + 1], (double)o[i + 2]});
        const double sat = mx > 1 ? (mx - mn) / mx : 0;
        return (std::min)(1.0, (std::max)(0.0, (sat - 0.06) / 0.14));
    };
    double sum = 0;
    for (size_t i = 0; i < n; i += 4) sum += (o[i] + o[i + 1] + o[i + 2]) / 3.0;
    const double avg = sum / (n / 4) + 1e-3;
    double tone[3];
    for (int c = 0; c < 3; ++c) tone[c] = col[c] + (1 - col[c]) * 0.10;
    std::vector<unsigned char> px(n);
    for (size_t i = 0; i < n; i += 4) {
        const size_t p = i / 4;
        const double u = (p % r.w + 0.5) / r.w * 2 - 1, v = (p / r.w + 0.5) / r.h * 2 - 1, rad = sqrt(u * u + v * v);
        const double fade = rad <= 0.45 ? 1.0 : rad >= 0.95 ? 0.0 : 0.5 + 0.5 * cos((rad - 0.45) / 0.5 * 3.14159265);
        const double l = (o[i] + o[i + 1] + o[i + 2]) / 3.0, keep = dirtOf(i);
        for (int c = 0; c < 3; ++c) {
            const double own = o[i + c] / 255.0, ground = tone[c] * (l / avg);
            const double surface = (ground + (own - ground) * keep) * kFloorGain;
            const double out = col[c] + (surface - col[c]) * fade;
            px[i + c] = (unsigned char)(std::min)(255.0, (std::max)(0.0, out * 255.0));
        }
        px[i + 3] = o[i + 3];
    }
    return px;
}
struct Prep {
    uint64_t generation = 0;
    bool want = false;
    float col[3] = {};
    GLuint dome = 0, floor = 0;
    Levels d, f;
    std::vector<unsigned char> origD, origF;
};
Prep g_prep;                       // pixels worked out off the GL thread
std::atomic<int> g_prepState{0};   // 0 none, 1 being worked out, 2 ready
void applyBackdropColour() {
    if (!o_glBindTexture || !o_glClearColor || !o_glFogfv) return;   // (GL hooks not in place yet)
    std::lock_guard<std::mutex> lk(g_bgMx);
    if (!g_bgWant && !g_bgApplied) return;   // (no own colour wanted and none put on: nothing to do - the textures are looked up when it is switched on)
    // the textures, as seen drawn (sizes asked from GL: also right after a core swap)
    auto adopt = [](Recolour& r, GLuint seen, bool square) {
        int w = 0, h = 0;
        if (!seen || r.tex == seen || !textureSize(seen, w, h)) return;
        if (square ? (w != h || w < 1024 || w > 4096) : (w != 16 || h != 2048)) return;
        r.tex = seen; r.w = w; r.h = h; r.orig.clear();
        ++g_backdropGeneration;
    };
    // the game draws the backdrop with other textures now (came back from another menu): those get the colour - the old ones were
    // left behind coloured, the new ones stayed grey (the colour counted as applied)
    if (g_bgApplied && ((g_domeTexSeen && g_domeTexSeen != g_dome.tex) || (g_floorTexSeen && g_floorTexSeen != g_floor.tex))) {
        g_bgApplied = false; g_bgAppliedCol[0] = -1; ++g_backdropGeneration;
        logf("glcap: backdrop drawn with other textures (dome %u -> %u, floor %u -> %u) - colour again", g_dome.tex, g_domeTexSeen, g_floor.tex, g_floorTexSeen);
        g_dome = Recolour{"backdrop_dome"}; g_floor = Recolour{"backdrop_floor"};
    }
    if (!g_bgApplied) { adopt(g_dome, g_domeTexSeen, false); adopt(g_floor, g_floorTexSeen, true); }
    const bool want = g_bgWant;
    if (!want && !g_bgApplied) return;
    if (want && g_bgApplied && !memcmp(g_bgAppliedCol, g_bgCol, sizeof g_bgCol)) return;
    if (!g_dome.tex || !g_floor.tex) return;   // not seen yet
    // The pixels (16 MB for the floor, its mip levels) are worked out by a thread of ours, not
    // on the game's thread (that showed as a hang of 0.4 - 0.9 s); here they are only uploaded.
    const bool ready = g_prepState == 2 && g_prep.generation == g_backdropGeneration && g_prep.want == want && g_prep.dome == g_dome.tex && g_prep.floor == g_floor.tex &&
                       (!want || !memcmp(g_prep.col, g_bgCol, sizeof g_bgCol));
    if (!ready) {
        if (g_prepState == 1) return;   // (being worked out)
        ++t_inside;
        GLint prev0 = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev0);
        PixelTransfer transfer;
        for (Recolour* r : {&g_dome, &g_floor}) {   // the very first run: the game's pixels from GL, once
            if (!r->orig.empty() || GetFileAttributesA(originalFile(*r).c_str()) != INVALID_FILE_ATTRIBUTES) continue;   // (the file: read by the worker)
            o_glBindTexture(GL_TEXTURE_2D, r->tex);
            loadOriginalGL(*r);
        }
        o_glBindTexture(GL_TEXTURE_2D, (GLuint)prev0);
        --t_inside;
        g_prepState = 1;
        Prep job;
        job.generation = g_backdropGeneration;
        job.want = want; job.dome = g_dome.tex; job.floor = g_floor.tex;
        memcpy(job.col, g_bgCol, sizeof g_bgCol);
        life::spawn([job, dome = g_dome, floor = g_floor]() mutable {
            for (Recolour* r : {&dome, &floor})
                if (r->orig.empty() && !loadOriginalFile(*r, r->orig)) r->orig.assign((size_t)r->w * r->h * 4, 128);
            job.origD = dome.orig; job.origF = floor.orig;   // (kept for the next colour)
            if (job.want) {
                std::vector<unsigned char> px(dome.orig.size());
                for (size_t i = 0; i < px.size(); i += 4) {
                    for (int c = 0; c < 3; ++c) px[i + c] = (unsigned char)(job.col[c] * 255.f + 0.5f);
                    px[i + 3] = dome.orig[i + 3];
                }
                job.d = mips(std::move(px), dome.w, dome.h);
                job.f = mips(tintedFloor(floor, job.col), floor.w, floor.h);
            } else {
                job.d = mips(dome.orig, dome.w, dome.h);
                job.f = mips(floor.orig, floor.w, floor.h);
            }
            std::lock_guard<std::mutex> lk(g_bgMx);
            g_prep = std::move(job);
            g_prepState = 2;
        });
        return;
    }
    ++t_inside;
    GLint prev = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
    PixelTransfer transfer;
    o_glBindTexture(GL_TEXTURE_2D, g_dome.tex);
    uploadLevels(g_dome, g_prep.d);
    o_glBindTexture(GL_TEXTURE_2D, g_floor.tex);
    uploadLevels(g_floor, g_prep.f);
    o_glBindTexture(GL_TEXTURE_2D, (GLuint)prev);
    --t_inside;
    if (g_dome.orig.empty()) g_dome.orig.swap(g_prep.origD);   // (the game's pixels, for the next colour)
    if (g_floor.orig.empty()) g_floor.orig.swap(g_prep.origF);
    g_prepState = 0;
    g_prep = Prep{};
    if (want) {
        memcpy(g_bgAppliedCol, g_bgCol, sizeof g_bgCol);
        g_bgApplied = true;
        ++t_inside;
        o_glClearColor(g_bgCol[0], g_bgCol[1], g_bgCol[2], 1);
        { const GLfloat c[4] = {g_bgCol[0], g_bgCol[1], g_bgCol[2], 1}; o_glFogfv(GL_FOG_COLOR, c); }
        --t_inside;
        logf("glcap: menu backdrop: colour %.2f %.2f %.2f (dome %u, floor %u %dx%d)", g_bgCol[0], g_bgCol[1], g_bgCol[2],
             g_dome.tex, g_floor.tex, g_floor.w, g_floor.h);
    } else {
        g_bgApplied = false;
        g_bgAppliedCol[0] = -1;
        ++t_inside;
        o_glClearColor(g_gameClear[0], g_gameClear[1], g_gameClear[2], g_gameClear[3]);
        if (g_gameFogKnown) o_glFogfv(GL_FOG_COLOR, g_gameFog);
        --t_inside;
        logf("glcap: menu backdrop back to the game's own");
    }
}

// ---- scene shift ----
// Moves the game's 3D view on screen (in NDC units, +x right, +y up) by
// adjusting perspective projections: x_ndc' = x_ndc + sx. Orthographic
// matrices (2D UI, shadow maps) are left alone. Only while active (main menu).
std::atomic<bool> g_shiftActive{false};
std::atomic<float> g_shiftX{0.f}, g_shiftY{0.f}, g_zoom{1.f};
GLenum g_matMode = GL_MODELVIEW;
std::atomic<int> g_shiftHits{0};   // perspective matrices adjusted (diagnostic)

inline bool shifting() {
    return g_shiftActive && t_inside == 0 && g_matMode == GL_PROJECTION;
}
template <class T> bool isPerspective(const T* m) {
    return m[15] > -1e-4 && m[15] < 1e-4 && m[11] < -0.5;   // w = -z
}
template <class T> void shiftMatrix(const T* in, T* out) {
    for (int i = 0; i < 16; ++i) out[i] = in[i];
    // x' = zoom * x + sx * w (same for y): scales the image around the
    // screen centre, then moves it.
    const T sx = (T)g_shiftX.load(), sy = (T)g_shiftY.load(), z = (T)g_zoom.load();
    for (int c = 0; c < 4; ++c) {
        out[c * 4 + 0] = z * in[c * 4 + 0] + sx * in[c * 4 + 3];
        out[c * 4 + 1] = z * in[c * 4 + 1] + sy * in[c * 4 + 3];
    }
    ++g_shiftHits;
}

// ---- camera takeover ----
// The game loads every object's modelview (camera * object) with
// glLoadMatrixf. We find a static reference object in the 3D pass (the
// matrix most meshes share, normally the bike) and express the camera
// relative to it: yaw/pitch/distance around a look-at point, with "up" =
// world up. Then every modelview M becomes  L(cam) * G^-1 * M  (G = the
// reference frame as the game sees it), which gives our camera no matter
// where the game's camera is. With no camera of our own we still use this to
// glide over the game's own camera jumps (screen changes).
constexpr bool kMatrixCamera = false;
// The sun as the game hands it to GL (world direction + diffuse colour of
// GL_LIGHT0 in the 3D pass); used to find the game's own sun values.
std::mutex g_sunMx;
float g_sunDir[3] = {0, 0, 0}, g_sunCol[3] = {0, 0, 0};
bool g_sunSeen = false;
// Shadow receiver: the game projects the bike's shadow onto a small piece of
// ground (object-linear texgen). In our menus it is drawn larger (x/z scale
// around its origin), with its planes compensated so the shadow stays put.
std::atomic<float> g_rcvScale{1.f};
bool g_rcvScaled = false;   // current modelview already scaled
// Outside the shadow map the receiver must not darken anything: its shadow
// textures get a black border (clamp-to-border) while in our menus; the
// original wrap modes are restored afterwards.
struct WrapSave { GLuint tex; GLint s, t; GLfloat border[4]; };
std::vector<WrapSave> g_wrapSaved;
bool g_wrapRestore = false;
void borderShadowTexture() {
    GLint bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    const GLuint tex = (GLuint)bound;
    if (!tex) return;
    const auto saved = std::find_if(g_wrapSaved.begin(), g_wrapSaved.end(), [tex](const WrapSave& w) { return w.tex == tex; });
    if (saved == g_wrapSaved.end()) {
        WrapSave w{tex, 0, 0, {}};
        glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, &w.s);
        glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, &w.t);
        glGetTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, w.border);
        g_wrapSaved.push_back(w);
    }
    // The game can reset sampler parameters between passes/frames. Saving once
    // must not prevent enforcing the border again on the next receiver draw.
    const GLfloat black[4] = {0, 0, 0, 0};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, black);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812D);   // GL_CLAMP_TO_BORDER
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812D);
}
void restoreWraps() {   // render thread, outside the game's drawing
    if (g_wrapSaved.empty()) return;
    GLint bound = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    for (const WrapSave& w : g_wrapSaved) {
        if (!glIsTexture(w.tex)) continue;
        o_glBindTexture(GL_TEXTURE_2D, w.tex);
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, w.border);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, w.s);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, w.t);
    }
    o_glBindTexture(GL_TEXTURE_2D, (GLuint)bound);
    g_wrapSaved.clear();
}
bool g_persp = false;                 // current projection is a perspective one
struct MvRec { float m[16]; };
// on the track (an event): the menu scene (the smart camera, the menu background (dome / floor textures, its colour, the sampled backdrop) and the rider in the menu are of no use -
// none of that is looked at then (it asked for the texture sizes at every draw). Set by the scene module (setInEvent).
std::atomic<bool> g_inEventGl{false};
std::atomic<bool> g_menuSceneGl{true};   // the 3D scene of the main menu / bike selection / profiles (the scene module's screen groups) - the smart camera only works there
inline bool smartCamOff() { return g_inEventGl || !g_menuSceneGl; }
std::vector<MvRec> g_frameMv;         // this frame's original 3D modelviews
float g_X[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
float g_Xinv[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
bool g_useX = false;                  // apply g_X to modelviews this frame
// Is the current modelview one we changed (camera * X)? Eye-space data the
// game specifies under such a matrix (texgen planes, lights) is already in
// our camera's space; under an unchanged one it must be converted.
bool g_mvAltered = false;
bool g_mvStack[64]; int g_mvDepth = 0;
int g_refIdx = -1, g_refCount = 0;    // reference: first draw index + mesh count

std::mutex g_camMx;                   // targets (set from the window thread)
bool g_camHas = false; Cam g_camTarget;
float g_tShiftX = 0, g_tShiftY = 0, g_tZoom = 1;

bool g_takeover = false;              // we drive the camera (or glide)
Cam g_cur, g_gPrev; bool g_gPrevValid = false;
Cam g_gameNow; bool g_gameNowValid = false;
LARGE_INTEGER g_lastSwap{};
// Backdrop: the game's grey studio wall only covers what its own camera sees;
// from other angles the clear colour (black) shows. While we drive the camera
// the colour clear is followed by a gradient sampled from the game's own
// picture (right edge, read back now and then while the game's view is up).
int g_vpW = 0, g_vpH = 0;             // current viewport
int g_vpX = 0, g_vpY = 0;             // ... its origin (diagnosis: a viewport that is left over smaller than the window draws the picture small in the bottom left corner)
int g_vpMaxW = 0, g_vpMaxH = 0;       // the main viewport the game set in the frame that was drawn last (diagnosis only; see h_glViewport)
int g_vpFrameW = 0, g_vpFrameH = 0;   // ... in the frame being drawn
int g_vpSet[8][2] = {}, g_vpSetN = 0;  // the different viewport sizes of the frame being drawn (diagnosis only)
int g_fullW = 0, g_fullH = 0;         // CURRENT drawable size, not the largest past viewport
static BOOL CALLBACK diagMonitorCb(HMONITOR m, HDC, LPRECT, LPARAM lp) {
    MONITORINFOEXW mi{}; mi.cbSize = sizeof mi; if (!GetMonitorInfoW(m, &mi)) return TRUE;
    DEVMODEW dm{}; dm.dmSize = sizeof dm; const bool have = EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) != 0;
    typedef UINT (WINAPI* FnDpiM)(HMONITOR, int, UINT*, UINT*); static FnDpiM dpiM = (FnDpiM)GetProcAddress(LoadLibraryW(L"shcore.dll"), "GetDpiForMonitor");
    UINT dx = 0, dy = 0; if (dpiM) dpiM(m, 0, &dx, &dy);
    char line[200]; _snprintf_s(line, sizeof line, _TRUNCATE, "%s[%ld,%ld %ldx%ld mode %lux%lu@%lu dpi %u]", (mi.dwFlags & MONITORINFOF_PRIMARY) ? "*" : "", mi.rcMonitor.left, mi.rcMonitor.top,
        mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, have ? (unsigned long)dm.dmPelsWidth : 0ul, have ? (unsigned long)dm.dmPelsHeight : 0ul, have ? (unsigned long)dm.dmDisplayFrequency : 0ul, dx);
    *(std::string*)lp += line; return TRUE;
}
// What a report needs to tell why the game's picture is small or misplaced (the window, the screen, the scaling, the game's own viewport): written
// whenever the drawable size changes and when the game's largest viewport differs from the window's client area (see diagFrame).
static void windowDiag(HWND window) {
    RECT wr{}, cr{}; GetWindowRect(window, &wr); GetClientRect(window, &cr);
    HMONITOR mon = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST); MONITORINFOEXW mi{}; mi.cbSize = sizeof mi; GetMonitorInfoW(mon, &mi);
    // the modes of the monitor the game is on (not the primary one)
    DEVMODEW dm{}; dm.dmSize = sizeof dm; const bool haveMode = EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) != 0;
    typedef UINT (WINAPI* FnDpiW)(HWND); typedef int (WINAPI* FnAwC)(HANDLE); typedef HANDLE (WINAPI* FnCtx)(HWND); typedef HANDLE (WINAPI* FnSetCtx)(HANDLE);
    HMODULE u = GetModuleHandleW(L"user32.dll");
    FnDpiW dpiW = (FnDpiW)GetProcAddress(u, "GetDpiForWindow"); FnCtx ctx = (FnCtx)GetProcAddress(u, "GetWindowDpiAwarenessContext"); FnAwC aw = (FnAwC)GetProcAddress(u, "GetAwarenessFromDpiAwarenessContext");
    FnSetCtx setCtx = (FnSetCtx)GetProcAddress(u, "SetThreadDpiAwarenessContext");
    // the display's own modes: the desktop's saved mode, the largest the screen offers and whether the current one is a fullscreen game's leftover
    DEVMODEW reg{}; reg.dmSize = sizeof reg; const bool haveReg = EnumDisplaySettingsW(mi.szDevice, ENUM_REGISTRY_SETTINGS, &reg) != 0;
    unsigned long bigW = 0, bigH = 0, bigHz = 0, nModes = 0;
    for (DWORD i = 0; i < 20000; i++) { DEVMODEW m{}; m.dmSize = sizeof m; if (!EnumDisplaySettingsW(mi.szDevice, i, &m)) break; ++nModes; if ((unsigned long long)m.dmPelsWidth * m.dmPelsHeight > (unsigned long long)bigW * bigH || ((unsigned long long)m.dmPelsWidth * m.dmPelsHeight == (unsigned long long)bigW * bigH && m.dmDisplayFrequency > bigHz)) { bigW = m.dmPelsWidth; bigH = m.dmPelsHeight; bigHz = m.dmDisplayFrequency; } }
    logf("glcap: display %ls: current mode %lux%lu @%luHz, desktop's saved mode %lux%lu, largest of %lu modes %lux%lu @%luHz, monitor at %ld,%ld%s", mi.szDevice,
         haveMode ? (unsigned long)dm.dmPelsWidth : 0ul, haveMode ? (unsigned long)dm.dmPelsHeight : 0ul, haveMode ? (unsigned long)dm.dmDisplayFrequency : 0ul,
         haveReg ? (unsigned long)reg.dmPelsWidth : 0ul, haveReg ? (unsigned long)reg.dmPelsHeight : 0ul, nModes, bigW, bigH, bigHz, mi.rcMonitor.left, mi.rcMonitor.top,
         (haveMode && haveReg && (dm.dmPelsWidth != reg.dmPelsWidth || dm.dmPelsHeight != reg.dmPelsHeight)) ? " - the game changed the display mode (a fullscreen game's mode, not the desktop's)" : "");
    {   // what Windows applies to the game's exe (compatibility mode, "disable fullscreen optimisations", the DPI override, run as administrator - people set them
        // hoping for a faster game), the foreground window and the mouse pointer
        wchar_t exe[MAX_PATH] = L""; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::string flags;
        for (HKEY root : { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE }) {
            wchar_t val[512] = L""; DWORD n = sizeof val - 2, type = 0; HKEY k = nullptr;
            if (RegOpenKeyExW(root, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers", 0, KEY_READ, &k) == ERROR_SUCCESS) {
                if (RegQueryValueExW(k, exe, nullptr, &type, (LPBYTE)val, &n) == ERROR_SUCCESS && type == REG_SZ && *val) {
                    char u[1024]; WideCharToMultiByte(CP_UTF8, 0, val, -1, u, sizeof u, nullptr, nullptr); flags += std::string(flags.empty() ? "" : "; ") + (root == HKEY_CURRENT_USER ? "user: " : "all users: ") + u;
                }
                RegCloseKey(k);
            }
        }
        wchar_t cl[256] = L""; if (!GetEnvironmentVariableW(L"MXBUI_COMPAT_LAYER", cl, 256)) GetEnvironmentVariableW(L"__COMPAT_LAYER", cl, 256);
        char cu[512] = ""; if (*cl) WideCharToMultiByte(CP_UTF8, 0, cl, -1, cu, sizeof cu, nullptr, nullptr);
        CURSORINFO ci{}; ci.cbSize = sizeof ci; const bool haveCi = GetCursorInfo(&ci) != 0;
        logf("glcap: exe flags [%s] in effect [%s] | foreground window %s | mouse pointer flags %lu", flags.empty() ? "none" : flags.c_str(), *cu ? cu : "none",
             GetForegroundWindow() == window ? "is the game" : "is another program's", haveCi ? (unsigned long)ci.flags : 99ul);
    }
    const LONG_PTR st = GetWindowLongPtrW(window, GWL_STYLE);
    logf("glcap: window rect %ld,%ld-%ld,%ld client %ldx%ld style 0x%llx %s%s | monitor %ldx%ld work %ldx%ld | screen mode %lux%lu | window DPI %u awareness %d | the game's main viewport %dx%d",
         wr.left, wr.top, wr.right, wr.bottom, cr.right, cr.bottom, (unsigned long long)st, (st & WS_CAPTION) ? "captioned" : "no caption", IsZoomed(window) ? " maximised" : "",
         mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, mi.rcWork.right - mi.rcWork.left, mi.rcWork.bottom - mi.rcWork.top,
         haveMode ? (unsigned long)dm.dmPelsWidth : 0ul, haveMode ? (unsigned long)dm.dmPelsHeight : 0ul, dpiW ? dpiW(window) : 0u, (ctx && aw) ? aw(ctx(window)) : -1, g_vpMaxW, g_vpMaxH);
    // The same window as a per-monitor-aware program sees it. A DPI-unaware game is told scaled-down sizes (a 3840x2160 screen at 150 % reads as 2560x1440),
    // while its OpenGL surface can still be the real size - the picture would then fill only a corner (bottom left, OpenGL counts from there).
    if (setCtx) {
        if (HANDLE old = setCtx((HANDLE)-4)) {   // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2, for this thread and this call only
            RECT pw{}, pc{}; GetWindowRect(window, &pw); GetClientRect(window, &pc);
            HMONITOR pm = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST); MONITORINFO pi{}; pi.cbSize = sizeof pi; GetMonitorInfoW(pm, &pi);
            std::string all; EnumDisplayMonitors(nullptr, nullptr, diagMonitorCb, (LPARAM)&all);
            logf("glcap: physical view: window rect %ld,%ld-%ld,%ld client %ldx%ld | monitor %ldx%ld at %ld,%ld work %ldx%ld | window DPI %u (%u %%) | monitors: %s | virtual screen %dx%d",
                 pw.left, pw.top, pw.right, pw.bottom, pc.right, pc.bottom, pi.rcMonitor.right - pi.rcMonitor.left, pi.rcMonitor.bottom - pi.rcMonitor.top, pi.rcMonitor.left, pi.rcMonitor.top,
                 pi.rcWork.right - pi.rcWork.left, pi.rcWork.bottom - pi.rcWork.top, dpiW ? dpiW(window) : 0u, dpiW ? dpiW(window) * 100 / 96 : 0u, all.c_str(), GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN));
            if (pc.right > cr.right * 105 / 100 || pc.bottom > cr.bottom * 105 / 100)
                logf("glcap: the window is %ldx%ld on the screen but the game is told %ldx%ld (DPI scaling, the game is DPI-unaware)", pc.right, pc.bottom, cr.right, cr.bottom);
            setCtx(old);
        }
    }
    GLint vp[4] = {0, 0, 0, 0}, md[2] = {0, 0}; glGetIntegerv(GL_VIEWPORT, vp); glGetIntegerv(GL_MAX_VIEWPORT_DIMS, md);
    logf("glcap: OpenGL: current viewport %d,%d %dx%d (max %dx%d), renderer %s", vp[0], vp[1], vp[2], vp[3], md[0], md[1], (const char*)glGetString(GL_RENDERER));
}
// A graphics mod that replaces the game's OpenGL (a proxy opengl32.dll beside mxbikes.exe, e.g. Dirtworks RTX: it draws the game into its own buffer, may draw it
// smaller for DLSS and shows the picture through Vulkan) changes what the hooks of this module see and where the picture ends up. Written once per window change:
// that such a file is there, and - from the mod's own log - the lines that tell the picture sizes it works with (no names, no ids).
static std::atomic<bool> g_diagNow{false};
static std::atomic<bool> g_replacedGl{false};   // the game runs on a replacement opengl32.dll beside it (Dirtworks RTX ...)
static void proxyDiag(bool recent = false) {   // recent: the last lines of the mod log whatever they say (a report: what it did just now)
    wchar_t exe[MAX_PATH] = L""; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe; dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);
    HANDLE h = CreateFileW((dir + L"opengl32.dll").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER sz{}; GetFileSizeEx(h, &sz); CloseHandle(h);
    HMODULE gl = GetModuleHandleW(L"opengl32.dll"); wchar_t path[MAX_PATH] = L""; if (gl) GetModuleFileNameW(gl, path, MAX_PATH);
    const bool beside = gl && _wcsnicmp(path, dir.c_str(), dir.size()) == 0;
    g_replacedGl = beside;
    logf("glcap: an opengl32.dll lies beside the game (%lld KB), the game loaded %s one", (long long)(sz.QuadPart / 1024), beside ? "THAT (a replacement of the game's OpenGL)" : "Windows'");
    if (!beside) return;
    HANDLE lg = CreateFileW((dir + L"dirtworks-rtx\\dirtworks-rtx.log").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (lg == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER ls{}; GetFileSizeEx(lg, &ls); const LONGLONG take = ls.QuadPart > 60000 ? 60000 : ls.QuadPart;
    LARGE_INTEGER pos; pos.QuadPart = ls.QuadPart - take; SetFilePointerEx(lg, pos, nullptr, FILE_BEGIN);
    std::string buf((size_t)take, ' '); DWORD got = 0; ReadFile(lg, &buf[0], (DWORD)take, &got, nullptr); CloseHandle(lg); buf.resize(got);
    static const char* keys[] = { "window size", "picture buffer", "scene pass", "DLSS", "Dirtworks 0.", "render context", "present", "Vulkan card", "swapchain", "dashboard", "HDR:" };
    std::vector<std::string> lines; size_t a = 0;
    while (a < buf.size()) { size_t e = buf.find('\n', a); if (e == std::string::npos) e = buf.size(); std::string ln = buf.substr(a, e - a); a = e + 1;
        for (const char* k : keys) if (ln.find("PC:") == std::string::npos && ln.find(k) != std::string::npos) { lines.push_back(ln.substr(0, 220)); break; } }
    if (recent) {   // the newest lines, without the periodic speed lines
        lines.clear(); a = 0;
        while (a < buf.size()) { size_t e = buf.find('\n', a); if (e == std::string::npos) e = buf.size(); std::string ln = buf.substr(a, e - a); a = e + 1;
            if (ln.size() > 8 && ln.find("regular check") == std::string::npos && ln.find("frames presented") == std::string::npos) lines.push_back(ln.substr(0, 260)); }
        for (size_t i = lines.size() > 25 ? lines.size() - 25 : 0; i < lines.size(); i++) logf("glcap: Dirtworks log (report): %s", lines[i].c_str());
        return;
    }
    for (size_t i = lines.size() > 10 ? lines.size() - 10 : 0; i < lines.size(); i++) logf("glcap: Dirtworks log: %s", lines[i].c_str());
}
void updateDrawableSize() {
    RECT rc{};
    const HWND window = WindowFromDC(wglGetCurrentDC());
    if (window && GetClientRect(window, &rc) && rc.right > 0 && rc.bottom > 0) {
        if (g_fullW != rc.right || g_fullH != rc.bottom) {
            logf("glcap: drawable size %dx%d -> %ldx%ld", g_fullW, g_fullH, rc.right, rc.bottom);
            windowDiag(window);
            proxyDiag();
        }
        g_fullW = rc.right; g_fullH = rc.bottom;
    }
}
float g_bg[3][3] = {{.5f, .54f, .58f}, {.40f, .42f, .44f}, {.32f, .32f, .33f}};   // top, middle, bottom
int g_bgCountdown = 30;

void sampleBackdrop() {
    if (g_fullW <= 0) return;
    const float ys[3] = {0.95f, 0.55f, 0.12f};
    for (int i = 0; i < 3; ++i) {
        unsigned char px[4] = {0, 0, 0, 0};
        glReadPixels((int)(g_fullW * 0.985f), (int)(g_fullH * ys[i]), 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        for (int k = 0; k < 3; ++k) g_bg[i][k] = px[k] / 255.f;
    }
}
void drawBackdrop() {
    ++t_inside;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_TEXTURE_2D); glDisable(GL_BLEND);
    glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glDisable(GL_TEXTURE_GEN_S); glDisable(GL_TEXTURE_GEN_T);
    const float ys[3] = {0.9f, 0.1f, -0.76f};   // NDC of the sample rows
    glBegin(GL_QUADS);
    // top strip (above the first sample uses its colour), then two gradients, then bottom
    const float band[5] = {1.f, ys[0], ys[1], ys[2], -1.f};
    const int col[5] = {0, 0, 1, 2, 2};
    for (int i = 0; i < 4; ++i) {
        glColor3fv(g_bg[col[i]]);     glVertex2f(-1, band[i]); glVertex2f(1, band[i]);
        glColor3fv(g_bg[col[i + 1]]); glVertex2f(1, band[i + 1]); glVertex2f(-1, band[i + 1]);
    }
    glEnd();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glPopAttrib();
    --t_inside;
}

inline void mul(const float* a, const float* b, float* o) {   // o = a * b (column-major)
    float r[16];
    for (int c = 0; c < 4; ++c)
        for (int rr = 0; rr < 4; ++rr)
            r[c * 4 + rr] = a[rr] * b[c * 4] + a[4 + rr] * b[c * 4 + 1] + a[8 + rr] * b[c * 4 + 2] + a[12 + rr] * b[c * 4 + 3];
    memcpy(o, r, sizeof r);
}
struct V3 { float x, y, z; };
inline V3 v3(float x, float y, float z) { return {x, y, z}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 scl(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline V3 norm(V3 a) { float l = sqrtf(dot(a, a)); return l > 1e-8f ? scl(a, 1 / l) : a; }

// Reference frame G (rigid, eye space): columns A, U (world up), B, origin.
bool refFrame(const float* F, float* G) {
    V3 col[3];
    for (int k = 0; k < 3; ++k) col[k] = norm(v3(F[k * 4], F[k * 4 + 1], F[k * 4 + 2]));
    // the bike's own up axis (model y) and length axis (model z): fixed, so a
    // steep view can't swap them (which one looks most "up" on screen changes)
    const int up = 1;
    V3 u = col[up];
    if (u.y < 0) u = scl(u, -1);
    u.x = 0;                       // the game camera has no roll: world up is in the eye's YZ plane
    if (dot(u, u) < 0.25f) return false;
    u = norm(u);
    V3 a = col[2];
    a = norm(sub(a, scl(u, dot(a, u))));
    V3 b = cross(a, u);
    const float g[16] = {a.x, a.y, a.z, 0, u.x, u.y, u.z, 0, b.x, b.y, b.z, 0, F[12], F[13], F[14], 1};
    memcpy(G, g, sizeof g);
    return true;
}
void rigidInverse(const float* G, float* o) {
    for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) o[c * 4 + r] = G[r * 4 + c];
    o[3] = o[7] = o[11] = 0; o[15] = 1;
    for (int r = 0; r < 3; ++r) o[12 + r] = -(G[r * 4] * G[12] + G[r * 4 + 1] * G[13] + G[r * 4 + 2] * G[14]);
}
// The game's camera, expressed as our parameters (exact when it has no roll).
// centre: middle of the scene's objects, in eye space (the orbit pivot).
Cam gameCam(const float* G, V3 centre) {
    V3 a = v3(G[0], G[1], G[2]), u = v3(G[4], G[5], G[6]), b = v3(G[8], G[9], G[10]), t = v3(G[12], G[13], G[14]);
    V3 e = v3(-dot(a, t), -dot(u, t), -dot(b, t));    // eye in G coords
    V3 f = v3(-a.z, -u.z, -b.z);                      // view direction in G coords
    V3 cr = sub(centre, t);
    V3 cg = v3(dot(a, cr), dot(u, cr), dot(b, cr));   // centre in G coords
    float d = dot(sub(cg, e), f);                    // closest point to the centre on the view ray
    if (d < 0.3f) d = 0.3f;
    V3 T = add(e, scl(f, d));
    V3 rel = sub(e, T);
    Cam c;
    c.dist = d;
    float sp = rel.y / d; sp = sp > 1 ? 1 : sp < -1 ? -1 : sp;
    c.pitch = asinf(sp);
    c.yaw = atan2f(rel.x, rel.z);
    c.tx = T.x; c.ty = T.y; c.tz = T.z;
    return c;
}
void viewOf(const Cam& c, float* L) {
    const float p = c.pitch > 1.4f ? 1.4f : c.pitch < -1.4f ? -1.4f : c.pitch;
    V3 T = v3(c.tx, c.ty, c.tz);
    V3 e = add(T, scl(v3(cosf(p) * sinf(c.yaw), sinf(p), cosf(p) * cosf(c.yaw)), c.dist));
    V3 f = norm(sub(T, e)), s = norm(cross(f, v3(0, 1, 0))), u = cross(s, f);
    const float l[16] = {s.x, u.x, -f.x, 0, s.y, u.y, -f.y, 0, s.z, u.z, -f.z, 0,
                         -dot(s, e), -dot(u, e), dot(f, e), 1};
    memcpy(L, l, sizeof l);
}
float angDiff(float a, float b) {   // a - b, shortest way
    float d = fmodf(a - b + 3.14159265f, 6.2831853f);
    if (d < 0) d += 6.2831853f;
    return d - 3.14159265f;
}
bool camClose(const Cam& a, const Cam& b, float ang, float rel) {
    const float r = rel * (a.dist > 0.1f ? a.dist : 0.1f);
    return fabsf(angDiff(a.yaw, b.yaw)) < ang && fabsf(a.pitch - b.pitch) < ang && fabsf(a.dist - b.dist) < r &&
           fabsf(a.tx - b.tx) < r && fabsf(a.ty - b.ty) < r && fabsf(a.tz - b.tz) < r;
}
void ease(Cam& c, const Cam& t, float k) {
    c.yaw += angDiff(t.yaw, c.yaw) * k;
    c.pitch += (t.pitch - c.pitch) * k;
    c.dist += (t.dist - c.dist) * k;
    c.tx += (t.tx - c.tx) * k; c.ty += (t.ty - c.ty) * k; c.tz += (t.tz - c.tz) * k;
}

// Reference object of this frame: the same one as before if it is still
// there (same draw position and mesh count), else the matrix most meshes use.
const float* findReference() {
    struct Grp { int first, count; };
    std::unordered_map<std::string, Grp> groups;
    groups.reserve(g_frameMv.size());
    std::vector<std::string> keys(g_frameMv.size());
    for (size_t i = 0; i < g_frameMv.size(); ++i) {
        keys[i].assign((const char*)g_frameMv[i].m, sizeof(float) * 16);
        auto it = groups.find(keys[i]);
        if (it == groups.end()) groups.emplace(keys[i], Grp{(int)i, 1});
        else ++it->second.count;
    }
    const Grp* best = nullptr;
    for (auto& kv : groups) {
        const Grp& g = kv.second;
        if (g.first == g_refIdx && g.count == g_refCount) { best = &g; break; }
        if (g.count >= 2 && (!best || g.count > best->count || (g.count == best->count && g.first < best->first))) best = &g;
    }
    if (!best) return nullptr;
    g_refIdx = best->first; g_refCount = best->count;
    return g_frameMv[best->first].m;
}

// Transition bridge: when the game switches its camera (another menu uses
// another camera set), we render a glide from the old view to the new one for
// a moment, then hand back to the game's camera. Only right after it was
// armed (our UI is about to switch screens, or Esc was pressed).
std::atomic<double> g_armUntil{0};
bool g_trans = false;
float g_transU = 0, g_transDur = 0.9f;
Cam g_transFrom;
float g_hwNow = 0, g_hwPrev = 0, g_hwFrom = 0;   // frustum half-width / near (field of view)
std::atomic<float> g_rollDeg{0.f};
std::atomic<float> g_zoomMain{1.f};             // camera swings: field of view of the main view             // camera swing: tilt of the main view (projection only)
std::atomic<float> g_fovScale{1.f};             // applied to the frustum while bridging
double qpcSec() { LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); return double(n.QuadPart) / f.QuadPart; }
// last frame's 3D objects in the reference frame (diagnostics / smart camera)
std::mutex g_objMx;
std::vector<V3> g_objPos;
std::vector<int> g_objCount;
V3 g_eyeNow{0, 0, 0}, g_fwdNow{0, 0, 1};   // the game's camera in the same frame
// debug view: last frame's objects as drawn (eye space), the projection, the reference frame
struct Mat16 { float m[16]; };
std::vector<Mat16> g_objMat;
float g_projRec[16], g_projLast[16];
float g_GLast[16];
bool g_projValid = false;
bool g_viewValid = false;
Cam lerpCam(const Cam& a, const Cam& b, float u) {
    Cam c;
    c.yaw = a.yaw + angDiff(b.yaw, a.yaw) * u;
    c.pitch = a.pitch + (b.pitch - a.pitch) * u;
    c.dist = a.dist + (b.dist - a.dist) * u;
    c.tx = a.tx + (b.tx - a.tx) * u; c.ty = a.ty + (b.ty - a.ty) * u; c.tz = a.tz + (b.tz - a.tz) * u;
    return c;
}

void camFrame() {
    LARGE_INTEGER now, fq;
    QueryPerformanceCounter(&now); QueryPerformanceFrequency(&fq);
    float dt = g_lastSwap.QuadPart ? float(now.QuadPart - g_lastSwap.QuadPart) / fq.QuadPart : 0.016f;
    g_lastSwap = now;
    if (dt > 0.1f) dt = 0.1f;   // after a hang (loading): continue, don't jump
    const float k = 1 - expf(-dt / 0.11f);   // ~0.4 s to settle

    bool has; Cam target; float tx, ty, tz;
    { std::lock_guard<std::mutex> lk(g_camMx); has = g_camHas; target = g_camTarget; tx = g_tShiftX; ty = g_tShiftY; tz = g_tZoom; }

    // screen shift / zoom glide too
    float sx = g_shiftX, sy = g_shiftY, z = g_zoom;
    sx += (tx - sx) * k; sy += (ty - sy) * k; z += (tz - z) * k;
    if (fabsf(sx - tx) < 1e-4f && fabsf(sy - ty) < 1e-4f && fabsf(z - tz) < 1e-4f) { sx = tx; sy = ty; z = tz; }
    g_shiftX = sx; g_shiftY = sy; g_zoom = z;
    g_shiftActive = sx != 0 || sy != 0 || z != 1;
    if (smartCamOff()) {   // outside the menu scene (the track, the pit, settings ...): the smart camera (reference object, orbit, the objects of the scene) is for the menu and the bike selection only
        g_frameMv.clear();
        g_useX = false; g_takeover = false; g_gPrevValid = false; g_gameNowValid = false;
        return;
    }

    // The game's eye space looks along +z (its projection ends with a z flip,
    // glMultMatrixf(diag(1,1,-1))). Our camera maths uses the usual -z, so it
    // runs in S-space (S = diag(1,1,-1)): F -> S*F, and X = S * X' * S.
    const float* F0 = g_frameMv.empty() ? nullptr : findReference();
    float Fs[16];
    const float* F = nullptr;
    if (F0) { memcpy(Fs, F0, sizeof Fs); for (int c = 0; c < 4; ++c) Fs[c * 4 + 2] = -Fs[c * 4 + 2]; F = Fs; }
    float G[16];
    if (!F || !refFrame(F, G)) {   // no 3D scene (loading, 2D screen)
        g_frameMv.clear();
        g_useX = false; g_takeover = false; g_gPrevValid = false; g_gameNowValid = false;
        return;
    }
    // Pivot: the middle of the objects near the reference (bike + rider), not
    // the reference's own origin (that can be the ground's, far away).
    V3 centre = v3(0, 0, 0); int nc = 0;
    {
        const V3 r = v3(F[12], F[13], F[14]);
        for (const MvRec& o : g_frameMv) {
            V3 p = v3(o.m[12], o.m[13], -o.m[14]);   // S-space
            V3 dd = sub(p, r);
            if (dot(dd, dd) < 9.f) { centre = add(centre, p); ++nc; }   // within 3 m
        }
        centre = nc ? scl(centre, 1.f / nc) : r;
    }
    {   // objects in G coords (x right, y up, z), grouped by matrix, for the smart camera
        std::lock_guard<std::mutex> lk(g_objMx);
        g_objPos.clear(); g_objCount.clear(); g_objMat.clear();
        memcpy(g_projLast, g_projRec, sizeof g_projLast); memcpy(g_GLast, G, sizeof g_GLast);
        const V3 a = v3(G[0], G[1], G[2]), u = v3(G[4], G[5], G[6]), b = v3(G[8], G[9], G[10]), t = v3(G[12], G[13], G[14]);
        for (size_t i = 0; i < g_frameMv.size(); ++i) {
            const float* m = g_frameMv[i].m;
            if (i > 0 && !memcmp(m, g_frameMv[i - 1].m, sizeof(float) * 16)) { ++g_objCount.back(); continue; }
            const V3 p = sub(v3(m[12], m[13], -m[14]), t);
            g_objPos.push_back(v3(dot(a, p), dot(u, p), dot(b, p)));
            g_objCount.push_back(1);
            Mat16 mm; memcpy(mm.m, m, sizeof mm.m); g_objMat.push_back(mm);
        }
    }
    g_frameMv.clear();
    const Cam game = gameCam(G, centre);
    {
        std::lock_guard<std::mutex> lk(g_objMx);
        const V3 a = v3(G[0], G[1], G[2]), u = v3(G[4], G[5], G[6]), b = v3(G[8], G[9], G[10]), t = v3(G[12], G[13], G[14]);
        g_eyeNow = v3(-dot(a, t), -dot(u, t), -dot(b, t));
        g_fwdNow = v3(-a.z, -u.z, -b.z);
        g_viewValid = !g_trans;   // (while bridging, the measured view is the game's, not what is shown)
    }
    g_gameNow = game; g_gameNowValid = true;
    (void)has; (void)target;
    // The native orbit already glides. Bridging it a second time by replacing
    // modelviews changes lighting/shadow space during Main <-> Bike transitions.
    // Keep measuring the view for smart-camera targets, but never take it over.
    if (!kMatrixCamera) {
        g_trans = false; g_useX = false; g_takeover = false; g_fovScale = 1.f;
        g_gPrev = game; g_gPrevValid = true; g_hwPrev = g_hwNow;
        return;
    }
    // Bridge a camera switch of the game (armed shortly before by the UI / Esc).
    const bool jump = g_gPrevValid && !camClose(game, g_gPrev, 0.05f, 0.05f);
    if (!g_trans && jump && qpcSec() < g_armUntil) {
        g_trans = true; g_transU = 0;
        g_transFrom = g_gPrev;   // the view before the switch
        g_hwFrom = g_hwPrev > 0 ? g_hwPrev : g_hwNow;
        g_armUntil = 0;
    }
    if (g_trans) {
        g_transU += (dt > 0.033f ? 0.033f : dt) / g_transDur;
        if (g_transU >= 1) { g_trans = false; g_fovScale = 1; }
        else {
            const float u = g_transU * g_transU * (3 - 2 * g_transU);
            g_cur = lerpCam(g_transFrom, game, u);
            const float hw = g_hwFrom + (g_hwNow - g_hwFrom) * u;
            g_fovScale = g_hwNow > 0 ? hw / g_hwNow : 1.f;
        }
    }
    g_takeover = g_trans;
    g_hwPrev = g_hwNow;
    g_gPrev = game; g_gPrevValid = true;
    if (g_takeover) {
        float L[16], Gi[16];
        viewOf(g_cur, L);
        rigidInverse(G, Gi);
        float Xs[16], Xsi[16];
        mul(L, Gi, Xs);
        rigidInverse(Xs, Xsi);
        // back from S-space: negate row 2 and column 2 (S * M * S)
        for (int i = 0; i < 16; ++i) {
            const int r = i % 4, c = i / 4;
            const float sgn = ((r == 2) != (c == 2)) ? -1.f : 1.f;
            g_X[i] = Xs[i] * sgn; g_Xinv[i] = Xsi[i] * sgn;
        }
        g_useX = true;
    } else {
        g_useX = false;
    }
}

constexpr int kUnits = 32;
GLuint g_unitTex[kUnits] = {};   // the 2D texture bound per texture unit (kept by h_glBindTexture, never asked from the driver)
int g_activeUnit = 0;
// The state our own code needs and the game sets through hooked calls: kept here, so the render path asks the driver for nothing (every
// glGet* makes the driver finish all queued work - with "threaded optimisation" on, the game's thread waits for the driver thread each time:
// glActiveTexture's old query alone took ~60 % of the game thread). Read from GL once (g_stateKnown) and compared every 600 frames.
GLuint g_boundArray = 0, g_boundElem = 0;   // (the array / element buffer bound - noted by the buffer hooks)
GLuint g_curProg = 0, g_drawFbo = 0, g_vao = 0, g_sampler0 = 0;
bool g_stateKnown = false;
unsigned long long g_swapFrame = 0;
GLuint g_sizeFast[4096] = {};   // texture ids whose size is known (render thread only): the bind hook asks no lock for them
std::atomic<bool> g_projOnce{false};       // viewScale(): read the projection once
unsigned long long g_projAskedFrame = 0;   // frame in which the debug view last asked for the projection (it is only read back then)
std::unordered_map<unsigned, unsigned long long> g_texMiss;   // texture -> frame in which its size could not be read (guarded by g_texMx)
// A texture name is not an asset identity. Loading a track destroys menu
// textures, then reuses their names for loading sprites, fonts and shadow maps.
// Forget both recognition and pending uploads before that name can be reused.
void forgetTexture(GLuint tex) {
    if (!tex) return;
    { std::lock_guard<std::mutex> lk(g_texMx); g_texSize.erase(tex); g_texMiss.erase(tex); }
    if (g_sizeFast[tex & 4095] == tex) g_sizeFast[tex & 4095] = 0;
    g_sizeTex = ~0u;
    nativetext::forgetTexture(tex);
    std::erase_if(g_wrapSaved, [tex](const WrapSave& w) { return w.tex == tex; });
    std::lock_guard<std::mutex> lk(g_bgMx);
    const bool dome = tex == g_dome.tex || tex == g_domeTexSeen;
    const bool floor = tex == g_floor.tex || tex == g_floorTexSeen;
    if (!dome && !floor) return;
    ++g_backdropGeneration;
    if (dome) { g_dome = Recolour{"backdrop_dome"}; g_domeTexSeen = 0; g_domeBuf = 0; }
    if (floor) { g_floor = Recolour{"backdrop_floor"}; g_floorTexSeen = 0; }
    g_bgApplied = false;
    g_bgAppliedCol[0] = -1;
    // Do not cancel a running worker by resetting its state: its result carries
    // the old generation and will be discarded by applyBackdropColour().
    if (o_glClearColor) o_glClearColor(g_gameClear[0], g_gameClear[1], g_gameClear[2], g_gameClear[3]);
    if (o_glFogfv && g_gameFogKnown) o_glFogfv(GL_FOG_COLOR, g_gameFog);
    logf("glcap: backdrop texture %u invalidated (generation %llu)", tex, (unsigned long long)g_backdropGeneration);
}
void APIENTRY h_glDeleteTextures(GLsizei n, const GLuint* ids) { ++g_nCalls;
    if (!t_inside && ids) for (GLsizei i = 0; i < n; ++i) {
        forgetTexture(ids[i]);
        for (GLuint& bound : g_unitTex) if (bound == ids[i]) bound = 0;
        if (g_bound2D == ids[i]) g_bound2D = 0;
    }
    o_glDeleteTextures(n, ids);
}
void APIENTRY h_glBindTexture(GLenum t, GLuint id) { ++g_nCalls;
    if (t == GL_TEXTURE_2D && t_inside == 0) { g_bound2D = id; if (g_activeUnit >= 0 && g_activeUnit < kUnits) g_unitTex[g_activeUnit] = id; }
    (void)g_awaitFloor;   // (the floor texture is found at the draws now, see skipDraw)
    int w = 0, h = 0;
    if (on()) { textureSize(id, w, h); LOG("BindTexture %u (%dx%d)", id, w, h); }
    o_glBindTexture(t, id);
    if (t == GL_TEXTURE_2D && id && !t_inside && g_sizeFast[id & 4095] != id && !textureSize(id, w, h)) {   // (uploaded before this core was loaded)
        static std::unordered_map<GLuint, bool> asked;
        if (!asked[id]) {
            asked[id] = true;
            GLint tw = 0, th = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tw);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &th);
            if (tw > 0 && th > 0) { std::lock_guard<std::mutex> lk(g_texMx); g_texSize[id] = {tw, th}; }
        }
    }
}
void APIENTRY h_glTexImage2D(GLenum t, GLint lvl, GLint ifmt, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const void* p) { ++g_nCalls;
    if (t == GL_TEXTURE_2D && lvl == 0 && t_inside == 0) {
        GLint bound = (GLint)g_bound2D;
        if (!g_stateKnown) glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
        forgetTexture((GLuint)bound);   // redefinition also replaces the image without deleting its name
        std::lock_guard<std::mutex> lk(g_texMx);
        g_texSize[(GLuint)bound] = {w, h};
        g_sizeTex = ~0u;
    }
    LOG("TexImage2D lvl%d %dx%d fmt=0x%x", lvl, w, h, f);
    o_glTexImage2D(t, lvl, ifmt, w, h, b, f, ty, p);
}
void APIENTRY h_glBegin(GLenum m) { if (!t_inside) { ++g_nCalls; graphics::beforeImmediate();g_mode = m; g_nv = 0; } LOG("Begin 0x%x", m); o_glBegin(m); }
void APIENTRY h_glEnd() { ++g_nCalls;
    LOG("End");
    o_glEnd();
    if (!g_quadsWanted || t_inside || g_mode != GL_QUADS || g_nv != 4 || !g_tex2D || !g_bound2D) return;
    if (g_sizeTex != g_bound2D) {
        g_sizeTex = g_bound2D;
        if (!textureSize(g_bound2D, g_sizeW, g_sizeH)) {
            // uploaded before this core was loaded (hot reload): ask GL for the size
            GLint w = 0, h = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);
            g_sizeW = w; g_sizeH = h;
            if (w > 0 && h > 0) { std::lock_guard<std::mutex> lk(g_texMx); g_texSize[g_bound2D] = {w, h}; }
        }
    }
    nativetext::onGlyphQuad(g_bound2D, g_sizeW, g_sizeH, g_uv, g_xy);
}
void APIENTRY h_glVertex2f(GLfloat x, GLfloat y) { ++g_nCalls; vtx(x, y); LOG("V2f %.5f %.5f", x, y); o_glVertex2f(x, y); }
void APIENTRY h_glVertex2i(GLint x, GLint y) { ++g_nCalls; LOG("V2i %d %d", x, y); o_glVertex2i(x, y); }
void APIENTRY h_glVertex3f(GLfloat x, GLfloat y, GLfloat z) { ++g_nCalls; vtx(x, y); LOG("V3f %.5f %.5f %.5f", x, y, z); o_glVertex3f(x, y, z); }
void APIENTRY h_glVertex2fv(const GLfloat* v) { ++g_nCalls; vtx(v[0], v[1]); LOG("V2fv %.5f %.5f", v[0], v[1]); o_glVertex2fv(v); }
void APIENTRY h_glVertex3fv(const GLfloat* v) { ++g_nCalls; vtx(v[0], v[1]); LOG("V3fv %.5f %.5f %.5f", v[0], v[1], v[2]); o_glVertex3fv(v); }
void APIENTRY h_glTexCoord2f(GLfloat s, GLfloat t) { ++g_nCalls; if (g_quadsWanted && !t_inside) { g_lastUv[0] = s; g_lastUv[1] = t; } LOG("T2f %.5f %.5f", s, t); o_glTexCoord2f(s, t); }
void APIENTRY h_glTexCoord2fv(const GLfloat* v) { ++g_nCalls; if (g_quadsWanted && !t_inside) { g_lastUv[0] = v[0]; g_lastUv[1] = v[1]; } LOG("T2fv %.5f %.5f", v[0], v[1]); o_glTexCoord2fv(v); }
void APIENTRY h_glColor4ub(GLubyte r, GLubyte g, GLubyte b, GLubyte a) { ++g_nCalls; LOG("C4ub %u %u %u %u", r, g, b, a); o_glColor4ub(r, g, b, a); }
void APIENTRY h_glColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a) { ++g_nCalls; LOG("C4f %.3f %.3f %.3f %.3f", r, g, b, a); o_glColor4f(r, g, b, a); }
void APIENTRY h_glColor4fv(const GLfloat* v) { ++g_nCalls; LOG("C4fv %.3f %.3f %.3f %.3f", v[0], v[1], v[2], v[3]); o_glColor4fv(v); }
void APIENTRY h_glDrawArrays(GLenum m, GLint first, GLsizei n) { ++g_nCalls;
    if(!t_inside&&g_persp&&g_vpW==g_fullW&&g_vpH==g_fullH)graphics::observe();
    LOG("DrawArrays 0x%x first=%d n=%d tex=%u", m, first, n, g_bound2D);
    if (!t_inside && n > 0 && skipDraw((GLuint)first, (GLuint)(first + n - 1), n, nullptr)) return;
    o_glDrawArrays(m, first, n);
    if(!t_inside&&graphics::needsSubjectMask()){int group=graphicsDrawGroup();if(group>=0)graphics::objectDraw(group,[=]{o_glDrawArrays(m,first,n);});}
}
void APIENTRY h_glDrawElements(GLenum m, GLsizei n, GLenum t, const void* i) { ++g_nCalls;
    if(!t_inside&&g_persp&&g_vpW==g_fullW&&g_vpH==g_fullH)graphics::observe();
    LOG("DrawElements 0x%x n=%d type=0x%x idx=%p tex=%u", m, n, t, i, g_bound2D);
    if (!t_inside && n > 0 && skipDraw(0, 0, n, i)) return;
    o_glDrawElements(m, n, t, i);
    if(!t_inside&&graphics::needsSubjectMask()){int group=graphicsDrawGroup();if(group>=0)graphics::objectDraw(group,[=]{o_glDrawElements(m,n,t,i);});}
}
void APIENTRY h_glVertexPointer(GLint s, GLenum t, GLsizei st, const void* p) { ++g_nCalls; LOG("VertexPointer size=%d type=0x%x stride=%d ptr=%p", s, t, st, p); o_glVertexPointer(s, t, st, p); }
void APIENTRY h_glTexCoordPointer(GLint s, GLenum t, GLsizei st, const void* p) { ++g_nCalls; LOG("TexCoordPointer size=%d type=0x%x stride=%d ptr=%p", s, t, st, p); o_glTexCoordPointer(s, t, st, p); }
void APIENTRY h_glColorPointer(GLint s, GLenum t, GLsizei st, const void* p) { ++g_nCalls; LOG("ColorPointer size=%d type=0x%x stride=%d ptr=%p", s, t, st, p); o_glColorPointer(s, t, st, p); }
void APIENTRY h_glOrtho(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f) { ++g_nCalls;
    if(!t_inside&&g_matMode==GL_PROJECTION&&g_vpW==g_fullW&&g_vpH==g_fullH)graphics::finish();
    if (!t_inside && g_matMode == GL_PROJECTION) g_persp = false;
    LOG("Ortho %.2f %.2f %.2f %.2f %.2f %.2f", l, r, b, t, n, f); o_glOrtho(l, r, b, t, n, f);
}
// The rider walking out / in: his body and add-ons shifted by an offset in the
// bike's model space (x: sideways, away from the bike; y: a little bob).
std::atomic<bool> g_riderShift{false};
float g_riderOff[2] = {0, 0};   // (distance along his side, height)
float g_riderSide = 1;          // which side of the bike he stands on (+1 / -1, model x)
float g_curAnchor[16];          // the anchor of the current rider part's pass
float g_curRel[3];              // the current rider part's position relative to the bike (model space)
// ---- the rider posed by us (walking): joints and the body segments between them ----
// Model space of the bike. Vertices are bound to their two nearest segments in
// the pose at the start ("old") and follow them as they move ("now").
std::mutex g_poseMx;
bool g_poseOn = false;
std::atomic<bool> g_nativeRiderAnimation{false};
std::vector<float> g_jOld, g_jNow;           // joints x, y, z
std::vector<std::pair<int, int>> g_segs;     // joint index pairs
std::vector<float> g_segR;                   // their thickness (radius, m): distances are measured relative to it
struct Bind { unsigned char s[2]; float w[2]; };
std::unordered_map<GLuint, std::vector<Bind>> g_binds;   // per buffer: one per vertex (bound on first sight)
struct SegX { float R[9]; float a0[3], a1[3]; };          // rigid move of a segment: v' = a1 + R (v - a0)
std::vector<SegX> g_segX;
inline float segDist(const float* p, const float* a, const float* b) {
    float ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, ap[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
    const float l = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
    float t = l > 1e-9f ? (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / l : 0;
    t = (std::max)(0.f, (std::min)(1.f, t));
    const float dx = ap[0] - ab[0] * t, dy = ap[1] - ab[1] * t, dz = ap[2] - ab[2] * t;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

bool g_passFirstValid = false;   // (the current pass' first 3D object, see classifyModelview)
void (*g_classify)(const GLfloat* m) = nullptr;   // = classifyModelview (defined further down)
bool g_curRiderPart = false;   // the current modelview (main pass) is a rider part (see classifyModelview)
void APIENTRY h_glLoadMatrixf(const GLfloat* m) { ++g_nCalls;
    if(!t_inside&&g_matMode==GL_PROJECTION&&!isPerspective(m)&&g_vpW==g_fullW&&g_vpH==g_fullH)graphics::finish();
    LOG("LoadMatrixf %.3f %.3f %.3f %.3f | %.3f %.3f %.3f | m11=%.3f mode=0x%x", m[0], m[5], m[10], m[15], m[12], m[13], m[14], m[11], g_matMode);
    if (!t_inside && g_matMode == GL_PROJECTION) g_persp = isPerspective(m);
    if (!t_inside && g_matMode == GL_MODELVIEW) { g_mvAltered = false; g_rcvScaled = false; }
    if (!t_inside && g_matMode == GL_MODELVIEW) { g_curRiderPart = false; if (g_classify && !smartCamOff() && !g_persp && g_vpW != g_fullW) g_classify(m); }
    if (!t_inside && g_matMode == GL_MODELVIEW && g_persp && !smartCamOff()) {   // a 3D object (the smart camera is for the menu scene only - see camFrame)
        if (g_classify) g_classify(m);
        if (g_frameMv.empty() && g_vpW == g_fullW && ((g_projAskedFrame && g_swapFrame - g_projAskedFrame < 180) || g_projOnce.exchange(false))) { glGetFloatv(GL_PROJECTION_MATRIX, g_projRec); g_projValid = true; }
        if (g_frameMv.size() < 8192) { MvRec r; memcpy(r.m, m, sizeof r.m); g_frameMv.push_back(r); }
        if (g_useX) { GLfloat o[16]; mul(g_X, m, o); o_glLoadMatrixf(o); g_mvAltered = true; return; }
    }
    if (shifting() && isPerspective(m)) { GLfloat o[16]; shiftMatrix(m, o); o_glLoadMatrixf(o); return; }
    if (!t_inside && g_matMode == GL_MODELVIEW && g_curRiderPart && g_poseOn) {   // a rider part while we pose him
        std::lock_guard<std::mutex> lk(g_poseMx);
        if (!g_segX.empty()) {
            int best = 0; float bd = 1e9f;
            for (size_t k = 0; k < g_segs.size(); ++k) {
                const float d = segDist(g_curRel, &g_jOld[3 * g_segs[k].first], &g_jOld[3 * g_segs[k].second]);
                if (d < bd) { bd = d; best = (int)k; }
            }
            const SegX& x = g_segX[best];
            // X in model space as a GL (column major) matrix
            float X[16] = {x.R[0], x.R[3], x.R[6], 0, x.R[1], x.R[4], x.R[7], 0, x.R[2], x.R[5], x.R[8], 0, 0, 0, 0, 1};
            for (int i = 0; i < 3; ++i) X[12 + i] = x.a1[i] - (x.R[3 * i] * x.a0[0] + x.R[3 * i + 1] * x.a0[1] + x.R[3 * i + 2] * x.a0[2]);
            float Ai[16], t1[16], t2[16], o[16];
            rigidInverse(g_curAnchor, Ai);
            mul(Ai, m, t1);          // the part in bike model space
            mul(X, t1, t2);          // moved with its segment
            mul(g_curAnchor, t2, o); // back
            o_glLoadMatrixf(o);
            return;
        }
    }
    if (!t_inside && g_matMode == GL_MODELVIEW && g_curRiderPart && g_riderShift) {   // a rider part while he walks
        GLfloat o[16];
        memcpy(o, m, sizeof o);
        const float ox = g_riderSide * g_riderOff[0], oy = g_riderOff[1];   // (bike model space, through its anchor)
        for (int k = 0; k < 3; ++k) o[12 + k] += g_curAnchor[k] * ox + g_curAnchor[4 + k] * oy;
        o_glLoadMatrixf(o);
        return;
    }
    o_glLoadMatrixf(m);
}
void APIENTRY h_glLoadMatrixd(const GLdouble* m) { ++g_nCalls;
    if(!t_inside&&g_matMode==GL_PROJECTION&&!isPerspective(m)&&g_vpW==g_fullW&&g_vpH==g_fullH)graphics::finish();
    LOG("LoadMatrixd %.3f %.3f %.3f %.3f | m11=%.3f mode=0x%x", m[0], m[5], m[10], m[15], m[11], g_matMode);
    if (!t_inside && g_matMode == GL_PROJECTION) g_persp = isPerspective(m);
    if (shifting() && isPerspective(m)) { GLdouble o[16]; shiftMatrix(m, o); o_glLoadMatrixd(o); return; }
    o_glLoadMatrixd(m);
}
void APIENTRY h_glMultMatrixf(const GLfloat* m) { ++g_nCalls;
    LOG("MultMatrixf %.3f %.3f %.3f %.3f | m11=%.3f mode=0x%x", m[0], m[5], m[10], m[15], m[11], g_matMode);
    if (!t_inside && g_matMode == GL_PROJECTION && isPerspective(m)) g_persp = true;
    if (shifting() && isPerspective(m)) { GLfloat o[16]; shiftMatrix(m, o); o_glMultMatrixf(o); return; }
    o_glMultMatrixf(m);
}
void APIENTRY h_glMultMatrixd(const GLdouble* m) { ++g_nCalls;
    LOG("MultMatrixd %.3f %.3f %.3f %.3f | m11=%.3f mode=0x%x", m[0], m[5], m[10], m[15], m[11], g_matMode);
    if (!t_inside && g_matMode == GL_PROJECTION && isPerspective(m)) g_persp = true;
    if (shifting() && isPerspective(m)) { GLdouble o[16]; shiftMatrix(m, o); o_glMultMatrixd(o); return; }
    o_glMultMatrixd(m);
}
void APIENTRY h_glFrustum(GLdouble l, GLdouble r, GLdouble b, GLdouble t, GLdouble n, GLdouble f) { ++g_nCalls;
    LOG("Frustum %.4f %.4f %.4f %.4f %.3f %.1f mode=0x%x", l, r, b, t, n, f, g_matMode);
    if (!t_inside && g_matMode == GL_PROJECTION) {
        g_persp = true;
        if (g_vpW == g_fullW && n > 0) g_hwNow = float((r - l) / 2 / n);
        const float fs = g_fovScale;
        if (fs != 1.f) { const GLdouble cx = (l + r) / 2, cy = (b + t) / 2; l = cx + (l - cx) * fs; r = cx + (r - cx) * fs; b = cy + (b - cy) * fs; t = cy + (t - cy) * fs; }
        const float zm = g_zoomMain;
        if (zm != 1.f && g_vpW == g_fullW && g_vpH == g_fullH) {
            const GLdouble cx = (l + r) / 2, cy = (b + t) / 2;
            l = cx + (l - cx) * zm; r = cx + (r - cx) * zm; b = cy + (b - cy) * zm; t = cy + (t - cy) * zm;
        }
        const float roll = g_rollDeg;
        if (roll != 0.f && g_vpW == g_fullW && g_vpH == g_fullH && t != b) {
            // a rotation of the picture around its centre (aspect corrected), before the frustum
            const float a = float((r - l) / (t - b)), c = cosf(roll * 3.14159265f / 180.f), sn = sinf(roll * 3.14159265f / 180.f);
            const GLfloat R[16] = {c, sn * a, 0, 0, -sn / a, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            o_glMultMatrixf(R);
        }
    }
    if (shifting()) {   // narrower window = zoom; off-axis window = shift
        const GLdouble z = g_zoom, cx = (l + r) / 2, cy = (b + t) / 2;
        const GLdouble hw = (r - l) / (2 * z), hh = (t - b) / (2 * z);
        const GLdouble dx = g_shiftX * hw, dy = g_shiftY * hh;
        l = cx - hw - dx; r = cx + hw - dx; b = cy - hh - dy; t = cy + hh - dy;
        ++g_shiftHits;
    }
    o_glFrustum(l, r, b, t, n, f);
}
void APIENTRY h_glMatrixMode(GLenum m) { ++g_nCalls; if (!t_inside) g_matMode = m; LOG("MatrixMode 0x%x", m); o_glMatrixMode(m); }
void (*g_frameStart)() = nullptr;   // called once per frame before the game draws (first viewport)
bool g_frameBegun = false;
void APIENTRY h_glViewport(GLint x, GLint y, GLsizei w, GLsizei h) { ++g_nCalls;
    if (!t_inside) g_passFirstValid = false;   // a new pass: its first object is its anchor
    if (!t_inside && !g_frameBegun) { g_frameBegun = true; updateDrawableSize(); if (auto f = g_frameStart) f(); }
    if (!t_inside) { g_vpX = x; g_vpY = y; g_vpW = w; g_vpH = h; if (w >= 1000 && h >= 500 && (long long)w * h > (long long)g_vpFrameW * g_vpFrameH && !(w == 2 * h) && !(w == h)) { g_vpFrameW = w; g_vpFrameH = h; }   // (square / 2:1 sizes are the shadow and mirror maps)
        bool known = false; for (int i = 0; i < g_vpSetN; i++) if (g_vpSet[i][0] == w && g_vpSet[i][1] == h) known = true;
        if (!known && g_vpSetN < 8) { g_vpSet[g_vpSetN][0] = w; g_vpSet[g_vpSetN][1] = h; ++g_vpSetN; } }
    LOG("Viewport %d %d %d %d", x, y, w, h); o_glViewport(x, y, w, h);
}
void APIENTRY h_glClear(GLbitfield m) { ++g_nCalls;
    LOG("Clear 0x%x", m);
    if (!t_inside && m == GL_DEPTH_BUFFER_BIT && g_vpW == g_fullW && g_vpH == g_fullH) { g_awaitFloor = true; g_drawsAfterClear = 0; }
    o_glClear(m);
    if (!t_inside && (m & GL_COLOR_BUFFER_BIT) && g_useX && g_vpW == g_fullW && g_vpH == g_fullH) drawBackdrop();
}
void APIENTRY h_glLoadIdentity() { ++g_nCalls;
    if (!t_inside && g_matMode == GL_MODELVIEW) { g_mvAltered = false; g_rcvScaled = false; }
    LOG("LoadIdentity mode=0x%x", g_matMode); o_glLoadIdentity();
}
void APIENTRY h_glPushMatrix() { ++g_nCalls;
    if (!t_inside && g_matMode == GL_MODELVIEW && g_mvDepth < 64) g_mvStack[g_mvDepth++] = g_mvAltered;
    LOG("PushMatrix mode=0x%x", g_matMode); o_glPushMatrix();
}
void APIENTRY h_glPopMatrix() { ++g_nCalls;
    if (!t_inside && g_matMode == GL_MODELVIEW && g_mvDepth > 0) { g_mvAltered = g_mvStack[--g_mvDepth]; g_rcvScaled = false; }
    LOG("PopMatrix mode=0x%x", g_matMode); o_glPopMatrix();
}
void APIENTRY h_glTexGeni(GLenum c, GLenum p, GLint v) { ++g_nCalls; LOG("TexGeni 0x%x 0x%x 0x%x", c, p, v); o_glTexGeni(c, p, v); }
// Eye-linear texgen (the game's projected shadows): planes given in the
// game's eye space are moved into ours:  p' = p * X^-1.
inline bool fixEye() { return g_useX && !t_inside && g_persp && !g_mvAltered; }
void APIENTRY h_glTexGenfv(GLenum c, GLenum p, const GLfloat* v) { ++g_nCalls;
    LOG("TexGenfv 0x%x 0x%x %.4f %.4f %.4f %.4f altered=%d", c, p, v[0], v[1], v[2], v[3], (int)g_mvAltered);
    const float k = g_rcvScale;
    if (p == GL_OBJECT_PLANE && k != 1.f && !t_inside && g_persp && g_matMode == GL_MODELVIEW) {
        borderShadowTexture();
        if (!g_rcvScaled) {   // geometry k times larger on the ground (x/z) ...
            const GLfloat S[16] = {k, 0, 0, 0, 0, 1, 0, 0, 0, 0, k, 0, 0, 0, 0, 1};
            o_glMultMatrixf(S);
            g_rcvScaled = true;
        }
        const GLfloat o[4] = {v[0] * k, v[1], v[2] * k, v[3]};   // ... same texture spot in the world: p' = p * S
        o_glTexGenfv(c, p, o);
        return;
    }
    if (p == GL_EYE_PLANE && fixEye()) {
        GLfloat o[4];
        for (int j = 0; j < 4; ++j) o[j] = v[0] * g_Xinv[j * 4] + v[1] * g_Xinv[j * 4 + 1] + v[2] * g_Xinv[j * 4 + 2] + v[3] * g_Xinv[j * 4 + 3];
        o_glTexGenfv(c, p, o); return;
    }
    o_glTexGenfv(c, p, v);
}
void APIENTRY h_glTexGendv(GLenum c, GLenum p, const GLdouble* v) { ++g_nCalls;
    LOG("TexGendv 0x%x 0x%x %.4f %.4f %.4f %.4f altered=%d", c, p, v[0], v[1], v[2], v[3], (int)g_mvAltered);
    if (p == GL_EYE_PLANE && fixEye()) {
        GLdouble o[4];
        for (int j = 0; j < 4; ++j) o[j] = v[0] * g_Xinv[j * 4] + v[1] * g_Xinv[j * 4 + 1] + v[2] * g_Xinv[j * 4 + 2] + v[3] * g_Xinv[j * 4 + 3];
        o_glTexGendv(c, p, o); return;
    }
    o_glTexGendv(c, p, v);
}
// Light positions / directions given in the game's eye space: q' = X * q.
void APIENTRY h_glLightfv(GLenum l, GLenum p, const GLfloat* v) { ++g_nCalls;
    if (p == GL_POSITION || p == GL_SPOT_DIRECTION || p == GL_DIFFUSE || p == GL_AMBIENT) {
        // where the game keeps it: the vector's address and the calling code (exe offsets)
        const auto exe = (const char*)GetModuleHandleA(nullptr);
        const char* ret = (const char*)__builtin_return_address(0);
        LOG("Lightfv 0x%x 0x%x %.4f %.4f %.4f %.4f altered=%d ptr=%p (exe%+lld) caller=exe%+lld", l, p, v[0], v[1], v[2], v[3],
            (int)g_mvAltered, (const void*)v, (long long)((const char*)v - exe), (long long)(ret - exe));
    }
    if (l == GL_LIGHT0 && !t_inside && g_persp && (p == GL_POSITION ? v[3] == 0.f : p == GL_DIFFUSE)) {
        std::lock_guard<std::mutex> lk(g_sunMx);
        float* d = p == GL_POSITION ? g_sunDir : g_sunCol;
        d[0] = v[0]; d[1] = v[1]; d[2] = v[2];
        if (p == GL_POSITION) g_sunSeen = true;
    }
    if ((p == GL_POSITION || p == GL_SPOT_DIRECTION) && fixEye()) {
        const float w = p == GL_POSITION ? v[3] : 0.f;
        GLfloat o[4];
        for (int i = 0; i < 3; ++i) o[i] = g_X[i] * v[0] + g_X[4 + i] * v[1] + g_X[8 + i] * v[2] + g_X[12 + i] * w;
        o[3] = w;
        o_glLightfv(l, p, o); return;
    }
    o_glLightfv(l, p, v);
}
void APIENTRY h_glCallList(GLuint l) { ++g_nCalls; LOG("CallList %u", l); o_glCallList(l); }
void APIENTRY h_glEnable(GLenum c) { ++g_nCalls; if (c == GL_TEXTURE_2D && !t_inside) g_tex2D = true; LOG("Enable 0x%x", c); o_glEnable(c); }
void APIENTRY h_glDisable(GLenum c) { ++g_nCalls; if (c == GL_TEXTURE_2D && !t_inside) g_tex2D = false; LOG("Disable 0x%x", c); o_glDisable(c); }
void APIENTRY h_glBlendFunc(GLenum s, GLenum d) { ++g_nCalls; LOG("BlendFunc 0x%x 0x%x", s, d); o_glBlendFunc(s, d); }

template <class T>
int hook(HMODULE gl, const char* name, T detour, T* orig) {
    void* target = (void*)GetProcAddress(gl, name);
    if (!target) return 0;
    // queued, all switched on at once below (MH_ApplyQueued): MinHook stops the game's threads for every switch - 42 times cost
    // 1.6 s at the start on an ARM laptop (x64 emulation), the game window stayed black meanwhile
    if (MH_CreateHook(target, (void*)detour, (void**)orig) != MH_OK || MH_QueueEnableHook(target) != MH_OK) return 0;
    return 1;
}

}  // namespace

std::atomic<bool> g_installed{false};   // install() done: the o_gl* originals are set
bool install(const std::string& file) {
    g_file = file;
    HMODULE gl = GetModuleHandleA("opengl32.dll");
    if (!gl) gl = LoadLibraryA("opengl32.dll");
    int n = 0;
#define H(name) n += hook(gl, #name, h_##name, &o_##name)
    H(glBindTexture); H(glDeleteTextures); H(glTexImage2D); H(glBegin); H(glEnd); H(glVertex2f); H(glVertex2i); H(glVertex3f);
    H(glVertex2fv); H(glVertex3fv); H(glTexCoord2f); H(glTexCoord2fv); H(glColor4ub); H(glColor4f); H(glColor4fv);
    H(glDrawArrays); H(glDrawElements); H(glVertexPointer); H(glTexCoordPointer); H(glColorPointer);
    H(glOrtho); H(glLoadMatrixf); H(glCallList); H(glEnable); H(glDisable); H(glBlendFunc);
    H(glMatrixMode); H(glFrustum); H(glLoadMatrixd); H(glMultMatrixf); H(glMultMatrixd); H(glViewport);
    H(glLoadIdentity); H(glClear); H(glPushMatrix); H(glPopMatrix); H(glTexGeni); H(glTexGenfv); H(glTexGendv); H(glLightfv);
    H(glClearColor); H(glFogfv);
#undef H
    if (n > 0 && MH_ApplyQueued() != MH_OK) { logf("glcap: switching the GL hooks on failed"); n = 0; }
    logf("glcap: %d GL functions hooked (F10 captures one frame to %s)", n, file.c_str());
    g_installed = true;
    return n > 0;
}

void requestDiag() { g_diagNow = true; }
bool replacedGl() { return g_replacedGl; }
// The same test as proxyDiag, without logging, usable at plugin start (the game links opengl32.dll statically: it is loaded before any plugin).
bool detectReplacedGl() {
    wchar_t exe[MAX_PATH] = L""; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe; dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);
    if (GetFileAttributesW((dir + L"opengl32.dll").c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    HMODULE gl = GetModuleHandleW(L"opengl32.dll"); wchar_t path[MAX_PATH] = L""; if (gl) GetModuleFileNameW(gl, path, MAX_PATH);
    const bool beside = gl && _wcsnicmp(path, dir.c_str(), dir.size()) == 0;
    if (beside) g_replacedGl = true;
    return beside;
}
void arm() { int idle = 0; if (g_state.compare_exchange_strong(idle, 1)) logf("glcap: armed"); }

void setMenuBackground(bool on, float r, float g, float b, bool noDirt) {
    std::lock_guard<std::mutex> lk(g_bgMx);
    g_bgWant = on;
    (void)noDirt;   // ("remove the dirt" was dropped: it never looked right)
    g_bgCol[0] = r; g_bgCol[1] = g; g_bgCol[2] = b;
}

void setFrameStart(void (*fn)()) { g_frameStart = fn; }

// ---- extension functions (from the driver, not opengl32's exports) ----
// Buffer uploads: animated models (the rider) get new vertices every frame.
using BufData_t = void(APIENTRY*)(GLenum, ptrdiff_t, const void*, GLenum);
using BufSub_t = void(APIENTRY*)(GLenum, ptrdiff_t, ptrdiff_t, const void*);
using BindBuf_t = void(APIENTRY*)(GLenum, GLuint);
using Map_t = void*(APIENTRY*)(GLenum, GLenum);
using DrawRange_t = void(APIENTRY*)(GLenum, GLuint, GLuint, GLsizei, GLenum, const void*);
using ActiveTex_t = void(APIENTRY*)(GLenum);
using DeleteBuf_t = void(APIENTRY*)(GLsizei, const GLuint*);
DeleteBuf_t o_deleteBuf = nullptr, o_deleteBufA = nullptr;
void forgetBuffer(GLuint buffer);
void APIENTRY h_deleteBuf(GLsizei n, const GLuint* buffers) {
    if (!t_inside && buffers) for (GLsizei i = 0; i < n; ++i) forgetBuffer(buffers[i]);
    o_deleteBuf(n, buffers);
}
void APIENTRY h_deleteBufA(GLsizei n, const GLuint* buffers) {
    if (!t_inside && buffers) for (GLsizei i = 0; i < n; ++i) forgetBuffer(buffers[i]);
    o_deleteBufA(n, buffers);
}
ActiveTex_t o_activeTex = nullptr, o_activeTexA = nullptr;
// (state notes - see g_stateKnown: the hooks only keep the value and pass the call on)
using UseProg_t = void(APIENTRY*)(GLuint);
using BindFbo_t = void(APIENTRY*)(GLenum, GLuint);
using BindVao_t = void(APIENTRY*)(GLuint);
using BindSmp_t = void(APIENTRY*)(GLuint, GLuint);
UseProg_t o_useProg = nullptr, o_useProgA = nullptr;
BindFbo_t o_bindFbo = nullptr, o_bindFboE = nullptr;
BindVao_t o_bindVao = nullptr;
BindSmp_t o_bindSmp = nullptr;
bool g_stateHooksOk = false;
void APIENTRY h_useProg(GLuint p) { g_curProg = p; o_useProg(p); }
void APIENTRY h_useProgA(GLuint p) { g_curProg = p; o_useProgA(p); }
void APIENTRY h_bindFbo(GLenum t, GLuint f) { if (t == 0x8D40 || t == 0x8CA9) g_drawFbo = f; o_bindFbo(t, f); }
void APIENTRY h_bindFboE(GLenum t, GLuint f) { if (t == 0x8D40 || t == 0x8CA9) g_drawFbo = f; o_bindFboE(t, f); }
void APIENTRY h_bindVao(GLuint v) { g_vao = v; o_bindVao(v); }
void APIENTRY h_bindSmp(GLuint unit, GLuint smp) { if (unit == 0) g_sampler0 = smp; o_bindSmp(unit, smp); }
// read once from the driver (the first frame) and compared every 600 frames; a difference is taken over and counted in the log
void syncState() {
    GLint act = 0, tex = 0, prog = 0, fbo = 0, vao = 0, smp = 0, ab = 0;
    glGetIntegerv(0x84E0 /*GL_ACTIVE_TEXTURE*/, &act); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex); glGetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &prog);
    glGetIntegerv(0x8CA6 /*GL_DRAW_FRAMEBUFFER_BINDING*/, &fbo);
    if (o_bindVao) glGetIntegerv(0x85B5 /*GL_VERTEX_ARRAY_BINDING*/, &vao);
    if (o_bindSmp) glGetIntegerv(0x8919 /*GL_SAMPLER_BINDING*/, &smp);
    glGetIntegerv(0x8894 /*GL_ARRAY_BUFFER_BINDING*/, &ab);
    const int unit = act - 0x84C0;
    static int diffs = 0, lines = 0;
    if (g_stateKnown) {
        const bool differs = unit != g_activeUnit || (unit >= 0 && unit < kUnits && (GLuint)tex != g_unitTex[unit]) || (GLuint)prog != g_curProg || (GLuint)fbo != g_drawFbo ||
                             (GLuint)vao != g_vao || (GLuint)smp != g_sampler0 || (GLuint)ab != g_boundArray;
        if (differs) { ++diffs; if (lines < 8) { ++lines; logf("glcap: tracked GL state differed (unit %d/%d tex %u/%u prog %u/%u fbo %u/%u vao %u/%u smp %u/%u buf %u/%u) - taken over, %d so far", g_activeUnit, unit,
                         unit >= 0 && unit < kUnits ? g_unitTex[unit] : 0u, (unsigned)tex, g_curProg, (unsigned)prog, g_drawFbo, (unsigned)fbo, g_vao, (unsigned)vao, g_sampler0, (unsigned)smp, g_boundArray, (unsigned)ab, diffs); } }
    }
    g_activeUnit = unit; if (unit >= 0 && unit < kUnits) g_unitTex[unit] = (GLuint)tex; g_bound2D = (GLuint)tex;
    g_curProg = (GLuint)prog; g_drawFbo = (GLuint)fbo; g_vao = (GLuint)vao; g_sampler0 = (GLuint)smp; g_boundArray = (GLuint)ab;
    g_stateKnown = true;
}
void trackActiveTexture(GLenum u) {
    g_activeUnit = (int)u - 0x84C0;
    if (g_stateKnown) g_bound2D = (g_activeUnit >= 0 && g_activeUnit < kUnits) ? g_unitTex[g_activeUnit] : 0;
    else {   // (before the first frame: the state is not read yet - the old way, a few calls only)
        GLint bound = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
        g_bound2D = (GLuint)bound;
        if (g_activeUnit >= 0 && g_activeUnit < kUnits) g_unitTex[g_activeUnit] = g_bound2D;
    }
    g_sizeTex = ~0u;
}
void APIENTRY h_activeTex(GLenum u) { o_activeTex(u); if (!t_inside) trackActiveTexture(u); }
void APIENTRY h_activeTexA(GLenum u) { o_activeTexA(u); if (!t_inside) trackActiveTexture(u); }
// compressed uploads (DDS: the game's backdrop textures can come this way): a new image in a texture name like glTexImage2D - the
// menu colour must be put on again (the backdrop turned grey again after the server browser / settings)
typedef void (APIENTRY* CompTex_t)(GLenum, GLint, GLenum, GLsizei, GLsizei, GLint, GLsizei, const void*);
CompTex_t o_compTex = nullptr, o_compTexA = nullptr;
static void compressedUpload(GLenum t, GLint lvl, GLsizei w, GLsizei h) {
    if (t != GL_TEXTURE_2D || lvl != 0 || t_inside) return;
    GLint bound = (GLint)g_bound2D;
    if (!g_stateKnown) glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    forgetTexture((GLuint)bound);
    std::lock_guard<std::mutex> lk(g_texMx);
    g_texSize[(GLuint)bound] = {w, h};
    g_sizeTex = ~0u;
}
void APIENTRY h_compTex(GLenum t, GLint l, GLenum f, GLsizei w, GLsizei h, GLint b, GLsizei n, const void* d) { compressedUpload(t, l, w, h); o_compTex(t, l, f, w, h, b, n, d); }
void APIENTRY h_compTexA(GLenum t, GLint l, GLenum f, GLsizei w, GLsizei h, GLint b, GLsizei n, const void* d) { compressedUpload(t, l, w, h); o_compTexA(t, l, f, w, h, b, n, d); }
BufData_t o_bufData = nullptr, o_bufDataA = nullptr;
BufSub_t o_bufSub = nullptr, o_bufSubA = nullptr;
BindBuf_t o_bindBuf = nullptr, o_bindBufA = nullptr;
Map_t o_map = nullptr, o_mapA = nullptr;
DrawRange_t o_drawRange = nullptr, o_drawRangeE = nullptr;
std::atomic<long> g_nBufData{0}, g_nBufSub{0}, g_nMap{0}, g_nDrawRange{0}, g_nBind{0};
std::atomic<long long> g_bytesData{0}, g_bytesSub{0};
std::mutex g_bufMx;
std::unordered_map<GLuint, std::pair<long, long long>> g_bufUploads;   // buffer -> (uploads, bytes) this window
std::unordered_map<GLuint, bool> g_animBuf;   // buffers of animated models (the rider), from the last window
long g_frames = 0;
std::atomic<bool> g_hideAnimated{false};
long g_frameNo = 0;
// Is this upload the rider? Positions come first (float x, y, z, tightly packed;
// the game's VertexPointer has offset 0, stride 0) in the bike's model space;
// the rider stands beside the bike: his vertices lie off its centre line
// (model x), animated bike parts (forks, shock, ...) on it.
bool riderVertices(const void* d, ptrdiff_t off, ptrdiff_t n) {
    if (off != 0 || !d || n < 24 * 16) return false;
    const float* f = (const float*)d;
    const size_t k = (std::min)((size_t)(n / 24), (size_t)4000);   // (at least positions + normals in the buffer)
    double sx = 0; size_t c = 0, side = 0;
    for (size_t i = 0; i < k; ++i) {
        const float x = f[3 * i], y = f[3 * i + 1], z = f[3 * i + 2];
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || fabsf(x) > 5 || fabsf(y) > 5 || fabsf(z) > 5) continue;
        sx += x; ++c;
        if (fabsf(x) > 0.18f) ++side;
    }
    const bool rider = c > 16 && fabs(sx / c) > 0.2 && side > c * 6 / 10;
    if (rider) g_riderSide = sx > 0 ? 1.f : -1.f;
    return rider;
}
std::vector<float> g_shifted;
std::unordered_map<GLuint, size_t> g_posCount;   // buffer -> number of positions at its start (the normals follow)
size_t positionCount(const float* f, size_t triplets) {
    auto unit = [&](size_t k) { const double l = f[3 * k] * f[3 * k] + f[3 * k + 1] * f[3 * k + 1] + f[3 * k + 2] * f[3 * k + 2]; return l > 0.96 && l < 1.04; };
    for (size_t i = 32; i + 24 < triplets; ++i) {
        bool run = true;
        for (size_t k = 0; k < 24 && run; ++k) run = unit(i + k);
        if (run && !unit(i - 1)) return i;
    }
    return triplets;
}
// The rider's upload while he walks: his positions moved by the offset.
const void* shiftUpload(GLenum t, ptrdiff_t off, ptrdiff_t n, const void* d, bool rider) {
    if (!g_riderShift || !rider || off != 0 || t != 0x8892 || !d || n < 12) return d;
    const size_t triplets = (size_t)n / 12;
    size_t& pc = g_posCount[g_boundArray];
    if (!pc || pc > triplets) pc = positionCount((const float*)d, triplets);
    g_shifted.assign((const float*)d, (const float*)d + n / 4);
    for (size_t i = 0; i < pc; ++i) { g_shifted[3 * i] += g_riderSide * g_riderOff[0]; g_shifted[3 * i + 1] += g_riderOff[1]; }
    return g_shifted.data();
}
bool g_lastUploadRider = false;
std::unordered_map<GLuint, bool> g_riderBuffers;
// ---- pose helpers ----
void rotBetween(const float* u0, const float* u1, float* R) {   // the smallest rotation taking unit u0 to unit u1
    const float c = u0[0] * u1[0] + u0[1] * u1[1] + u0[2] * u1[2];
    float v[3] = {u0[1] * u1[2] - u0[2] * u1[1], u0[2] * u1[0] - u0[0] * u1[2], u0[0] * u1[1] - u0[1] * u1[0]};
    if (c < -0.999f) { R[0] = -1; R[1] = 0; R[2] = 0; R[3] = 0; R[4] = 1; R[5] = 0; R[6] = 0; R[7] = 0; R[8] = -1; return; }
    const float k = 1.f / (1.f + c);
    R[0] = v[0] * v[0] * k + c;        R[1] = v[0] * v[1] * k - v[2]; R[2] = v[0] * v[2] * k + v[1];
    R[3] = v[1] * v[0] * k + v[2];     R[4] = v[1] * v[1] * k + c;    R[5] = v[1] * v[2] * k - v[0];
    R[6] = v[2] * v[0] * k - v[1];     R[7] = v[2] * v[1] * k + v[0]; R[8] = v[2] * v[2] * k + c;
}
void updateSegX() {   // (g_poseMx held)
    g_segX.resize(g_segs.size());
    for (size_t k = 0; k < g_segs.size(); ++k) {
        const float* a0 = &g_jOld[3 * g_segs[k].first], * b0 = &g_jOld[3 * g_segs[k].second];
        const float* a1 = &g_jNow[3 * g_segs[k].first], * b1 = &g_jNow[3 * g_segs[k].second];
        float d0[3] = {b0[0] - a0[0], b0[1] - a0[1], b0[2] - a0[2]}, d1[3] = {b1[0] - a1[0], b1[1] - a1[1], b1[2] - a1[2]};
        const float l0 = sqrtf(d0[0] * d0[0] + d0[1] * d0[1] + d0[2] * d0[2]) + 1e-6f, l1 = sqrtf(d1[0] * d1[0] + d1[1] * d1[1] + d1[2] * d1[2]) + 1e-6f;
        for (int i = 0; i < 3; ++i) { d0[i] /= l0; d1[i] /= l1; }
        SegX& x = g_segX[k];
        rotBetween(d0, d1, x.R);
        memcpy(x.a0, a0, sizeof x.a0); memcpy(x.a1, a1, sizeof x.a1);
    }
}
void bindVertices(const float* pos, size_t nv, std::vector<Bind>& out) {   // (g_poseMx held)
    // nearest segment relative to its thickness (an arm lying on the chest is still the
    // arm); blended only with a segment that shares a joint with it (no arm <-> torso)
    out.resize(nv);
    const size_t ns = g_segs.size();
    std::vector<float> d(ns);
    for (size_t i = 0; i < nv; ++i) {
        int s1 = 0;
        for (size_t k = 0; k < ns; ++k) {
            d[k] = segDist(&pos[3 * i], &g_jOld[3 * g_segs[k].first], &g_jOld[3 * g_segs[k].second]) / (g_segR.size() == ns ? g_segR[k] : 0.08f);
            if (d[k] < d[s1]) s1 = (int)k;
        }
        int s2 = s1; float d2 = 1e9f;
        for (size_t k = 0; k < ns; ++k) {
            if ((int)k == s1) continue;
            const auto& a1 = g_segs[s1]; const auto& a2 = g_segs[k];
            const bool adjacent = a1.first == a2.first || a1.first == a2.second || a1.second == a2.first || a1.second == a2.second;
            if (adjacent && d[k] < d2) { d2 = d[k]; s2 = (int)k; }
        }
        float w1 = 1.f / powf(d[s1] + 0.05f, 4.f), w2 = s2 == s1 ? 0.f : 1.f / powf(d2 + 0.05f, 4.f);
        const float sum = w1 + w2;
        out[i] = Bind{{(unsigned char)s1, (unsigned char)s2}, {w1 / sum, w2 / sum}};
    }
}
void moveVertex(const Bind& b, const float* v, float* o) {   // (g_poseMx held)
    o[0] = o[1] = o[2] = 0;
    for (int k = 0; k < 2; ++k) {
        const SegX& x = g_segX[b.s[k]];
        const float r[3] = {v[0] - x.a0[0], v[1] - x.a0[1], v[2] - x.a0[2]};
        for (int i = 0; i < 3; ++i) o[i] += b.w[k] * (x.a1[i] + x.R[3 * i] * r[0] + x.R[3 * i + 1] * r[1] + x.R[3 * i + 2] * r[2]);
    }
}
void turnNormal(const Bind& b, const float* n, float* o) {
    o[0] = o[1] = o[2] = 0;
    for (int k = 0; k < 2; ++k) {
        const SegX& x = g_segX[b.s[k]];
        for (int i = 0; i < 3; ++i) o[i] += b.w[k] * (x.R[3 * i] * n[0] + x.R[3 * i + 1] * n[1] + x.R[3 * i + 2] * n[2]);
    }
    const float l = sqrtf(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]) + 1e-9f;
    o[0] /= l; o[1] /= l; o[2] /= l;
}
// The rider's upload while we pose him: positions (and normals) follow our joints.
const void* poseUpload(ptrdiff_t off, ptrdiff_t n, const void* d) {
    std::lock_guard<std::mutex> lk(g_poseMx);
    if (!g_poseOn || off != 0 || !d || n < 12 || g_segX.empty()) return nullptr;
    const size_t triplets = (size_t)n / 12;
    size_t& pc = g_posCount[g_boundArray];
    if (!pc || pc > triplets) pc = positionCount((const float*)d, triplets);
    const size_t nv = pc;
    auto& binds = g_binds[g_boundArray];
    if (binds.size() != nv) bindVertices((const float*)d, nv, binds);
    g_shifted.assign((const float*)d, (const float*)d + n / 4);
    const float* src = (const float*)d;
    for (size_t i = 0; i < nv; ++i) moveVertex(binds[i], &src[3 * i], &g_shifted[3 * i]);
    if (triplets >= 2 * nv)   // the normals follow the positions
        for (size_t i = 0; i < nv; ++i) turnNormal(binds[i], &src[3 * (nv + i)], &g_shifted[3 * (nv + i)]);
    return g_shifted.data();
}
void classifyUpload(GLenum t, ptrdiff_t off, ptrdiff_t n, const void* d) {
    g_lastUploadRider = false;
    if (t_inside || (!g_hideAnimated && !g_riderShift && !g_poseOn && !g_nativeRiderAnimation && !graphics::needsSubjectMask()) || t != 0x8892 || n <= 0) return;
    std::lock_guard<std::mutex> lk(g_bufMx);
    // Detect from real positions, then suppress draws in ALL passes. Uploading
    // zeros destroyed the shared geometry and depended on which upload happened
    // to win a frame (and could not restore a model that stopped updating).
    auto& rider = g_riderBuffers[g_boundArray];
    if (off == 0 && !rider && riderVertices(d, off, n)) {
        rider = true;
        logf("glcap: rider vertex buffer %u identified (%lld bytes)", g_boundArray, (long long)n);
    }
    g_lastUploadRider = rider;
}
void noteUpload(GLenum t, long long n) {
    if (t != 0x8892) return;   // GL_ARRAY_BUFFER
    std::lock_guard<std::mutex> lk(g_bufMx);
    auto& e = g_bufUploads[g_boundArray]; ++e.first; e.second += n;
}
void APIENTRY h_bufData(GLenum t, ptrdiff_t n, const void* d, GLenum u) {
    ++g_nBufData; g_bytesData += n;
    if (!t_inside && (t == 0x8892 || t == 0x8893)) forgetBuffer(t == 0x8892 ? g_boundArray : g_boundElem);
    noteUpload(t, n); classifyUpload(t, 0, n, d); o_bufData(t, n, d, u);
}
void APIENTRY h_bufDataA(GLenum t, ptrdiff_t n, const void* d, GLenum u) {
    ++g_nBufData; g_bytesData += n;
    if (!t_inside && (t == 0x8892 || t == 0x8893)) forgetBuffer(t == 0x8892 ? g_boundArray : g_boundElem);
    noteUpload(t, n); classifyUpload(t, 0, n, d); o_bufDataA(t, n, d, u);
}
void APIENTRY h_bufSub(GLenum t, ptrdiff_t o, ptrdiff_t n, const void* d) {
    ++g_nBufSub; g_bytesSub += n; noteUpload(t, n);
    classifyUpload(t, o, n, d);
    const void* posed = g_lastUploadRider ? poseUpload(o, n, d) : nullptr;
    o_bufSub(t, o, n, posed ? posed : shiftUpload(t, o, n, d, g_lastUploadRider));
}
void APIENTRY h_bufSubA(GLenum t, ptrdiff_t o, ptrdiff_t n, const void* d) {
    ++g_nBufSub; g_bytesSub += n; noteUpload(t, n);
    classifyUpload(t, o, n, d);
    const void* posed = g_lastUploadRider ? poseUpload(o, n, d) : nullptr;
    o_bufSubA(t, o, n, posed ? posed : shiftUpload(t, o, n, d, g_lastUploadRider));
}
void APIENTRY h_bindBuf(GLenum t, GLuint b) { ++g_nBind; if (t == 0x8892) g_boundArray = b; else if (t == 0x8893) g_boundElem = b; o_bindBuf(t, b); }
void APIENTRY h_bindBufA(GLenum t, GLuint b) { ++g_nBind; if (t == 0x8892) g_boundArray = b; else if (t == 0x8893) g_boundElem = b; o_bindBufA(t, b); }
void* APIENTRY h_map(GLenum t, GLenum a) { ++g_nMap; return o_map(t, a); }
void* APIENTRY h_mapA(GLenum t, GLenum a) { ++g_nMap; return o_mapA(t, a); }
// Rider add-ons (helmet, boots, protection, ...): rigid parts with their own
// matrix. In the main pass a part whose matrix sits in the rider's area is
// noted by its draw call; that call is skipped in every pass while hiding.
float g_riderMin[3], g_riderMax[3];
bool g_riderBoxValid = false;
struct DrawSig { GLuint s, e; GLsizei n; const void* i; GLuint elem, arr; bool operator==(const DrawSig& o) const {
    return s == o.s && e == o.e && n == o.n && i == o.i && elem == o.elem && arr == o.arr; } };
struct DrawSigHash { size_t operator()(const DrawSig& d) const {
    return std::hash<const void*>()(d.i) ^ (d.n * 2654435761u) ^ (d.s * 40503u) ^ (d.elem << 16) ^ d.arr; } };
std::atomic<bool> g_forgetRiderParts{false};   // (set when the suppression ends: its guesses are forgotten)
std::unordered_map<DrawSig, long, DrawSigHash> g_riderDraws;   // -> frame last seen as a rider part
// Shadow draws can change the index count/range while using the same model.
// Asset identity is the vertex/index buffer pair, not the complete draw call.
std::unordered_map<uint64_t, bool> g_riderMeshes;
uint64_t meshKey(GLuint vertices, GLuint indices) { return (uint64_t(vertices) << 32) | indices; }
void forgetBuffer(GLuint buffer) {
    if (!buffer) return;
    g_riderBuffers.erase(buffer);
    g_posCount.erase(buffer);
    { std::lock_guard<std::mutex> lk(g_poseMx); g_binds.erase(buffer); }
    std::erase_if(g_riderDraws, [buffer](const auto& entry) { return entry.first.arr == buffer || entry.first.elem == buffer; });
    std::erase_if(g_riderMeshes, [buffer](const auto& entry) { return GLuint(entry.first >> 32) == buffer || GLuint(entry.first) == buffer; });
    if (g_domeBuf == buffer) g_domeBuf = 0;
}
// Per pass (viewport size + kind): the matrix used most is the bike's origin in
// that pass (most of the bike is drawn with it). A part's position relative to
// it is the same in every pass - the main view and the light's (shadows).
struct PassMode { float m[16]; bool valid = false; };
std::unordered_map<long long, PassMode> g_passMode;                                       // from the last frame
std::unordered_map<long long, std::unordered_map<long long, std::pair<int, PassMode>>> g_passCount;   // this frame
long long passKey() { return ((long long)g_vpW << 32) | ((long long)g_vpH << 1) | (g_persp ? 1 : 0); }
long long matKey(const GLfloat* m) {
    long long k = 1469598103934665603LL;
    for (int i : {0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14}) k = (k ^ (long long)lrintf(m[i] * 2000)) * 1099511628211LL;
    return k;
}
void endFramePasses() {
    if (g_forgetRiderParts.exchange(false)) { g_riderDraws.clear(); g_riderMeshes.clear(); }
    for (auto& pk : g_passCount) {
        int best = 0; const PassMode* bm = nullptr;
        for (auto& mk : pk.second) if (mk.second.first > best) { best = mk.second.first; bm = &mk.second.second; }
        if (bm && best >= 3) { g_passMode[pk.first] = *bm; g_passMode[pk.first].valid = true; }
    }
    g_passCount.clear();
}
float g_passFirst[16];
void classifyModelview(const GLfloat* m) {   // a 3D object's modelview (main or shadow pass)
    g_curRiderPart = false;
    if (!g_passFirstValid) { memcpy(g_passFirst, m, sizeof g_passFirst); g_passFirstValid = true; }
    const long long key = passKey();
    {   // count it for this frame's mode
        auto& e = g_passCount[key][matKey(m)];
        if (++e.first == 1) memcpy(e.second.m, m, sizeof e.second.m);
    }
    if (!g_riderBoxValid) { LOG("  (no rider box)"); return; }
    const float* o = nullptr;
    // The first main-pass modelview is the world/bike anchor of THIS view.
    // A reference from the last frame contains the old camera transform: during
    // an orbit the same helmet otherwise alternates between rider and non-rider.
    if (g_passFirstValid) o = g_passFirst;
    if (!o) { LOG("  (no mode for pass %dx%d)", g_vpW, g_vpH); return; }
    const float v[3] = {m[12] - o[12], m[13] - o[13], m[14] - o[14]};
    // relative to the bike's origin, in its model space (x across the bike, y up, z along)
    const float mx = o[0] * v[0] + o[1] * v[1] + o[2] * v[2];
    const float my = o[4] * v[0] + o[5] * v[1] + o[6] * v[2];
    const float mz = o[8] * v[0] + o[9] * v[1] + o[10] * v[2];
    // the rider's area (reference frame = (model z, model y, model x)); signs differ between frames: by size
    const float along = (std::max)(fabsf(g_riderMin[0]), fabsf(g_riderMax[0]));
    const float side = (std::max)(fabsf(g_riderMin[2]), fabsf(g_riderMax[2]));
    const bool in = !(fabsf(mz) > along || my < g_riderMin[1] || my > g_riderMax[1]) && !(fabsf(mx) < 0.15f || fabsf(mx) > side);
    LOG("  rel %.3f %.3f %.3f (pass %dx%d %s) rider=%d box along %.2f side %.2f y %.2f..%.2f", mx, my, mz, g_vpW, g_vpH,
        g_persp ? "persp" : "ortho", (int)in, along, side, g_riderMin[1], g_riderMax[1]);
    if (!in) return;
    g_curRiderPart = true;
    memcpy(g_curAnchor, o, sizeof g_curAnchor);
    g_curRel[0] = mx; g_curRel[1] = my; g_curRel[2] = mz;
}
long g_frameNo2 = 0;
// developer: the active uniforms of a shader program, with their values (logged on the GL thread)
std::atomic<int> g_listProg{0};
void listProgram(int id) { g_listProg = id; }
void doListProgram() {
    const int id = g_listProg.exchange(0);
    if (!id) return;
    typedef void(APIENTRY * GetProgramiv)(GLuint, GLenum, GLint*);
    typedef void(APIENTRY * GetActiveUniform)(GLuint, GLuint, GLsizei, GLsizei*, GLint*, GLenum*, char*);
    typedef GLint(APIENTRY * GetUniformLocation)(GLuint, const char*);
    typedef void(APIENTRY * GetUniformfv)(GLuint, GLint, GLfloat*);
    auto gpi = (GetProgramiv)wglGetProcAddress("glGetProgramiv");
    auto gau = (GetActiveUniform)wglGetProcAddress("glGetActiveUniform");
    auto gul = (GetUniformLocation)wglGetProcAddress("glGetUniformLocation");
    auto guf = (GetUniformfv)wglGetProcAddress("glGetUniformfv");
    if (!gpi || !gau || !gul || !guf) { logf("program %d: GL 2 functions missing", id); return; }
    GLint n = 0;
    gpi(id, 0x8B86 /*GL_ACTIVE_UNIFORMS*/, &n);
    logf("program %d: %d uniforms", id, n);
    {   // its shaders' source (to see how it lights)
        typedef void(APIENTRY * GetAttached)(GLuint, GLsizei, GLsizei*, GLuint*);
        typedef void(APIENTRY * GetSource)(GLuint, GLsizei, GLsizei*, char*);
        auto gas = (GetAttached)wglGetProcAddress("glGetAttachedShaders");
        auto gss = (GetSource)wglGetProcAddress("glGetShaderSource");
        GLuint sh[8]; GLsizei cnt = 0;
        if (gas && gss) {
            gas(id, 8, &cnt, sh);
            for (int k = 0; k < cnt; ++k) {
                std::vector<char> src(65536);
                GLsizei len = 0;
                gss(sh[k], (GLsizei)src.size(), &len, src.data());
                const std::string f = g_file.substr(0, g_file.find_last_of("\\/")) + "\\shader_" + std::to_string(id) + "_" + std::to_string(k) + ".txt";
                if (FILE* o = fopen(f.c_str(), "wb")) { fwrite(src.data(), 1, len, o); fclose(o); }
                logf("  shader %u: %d chars -> %s", sh[k], (int)len, f.c_str());
            }
        }
    }
    for (GLint k = 0; k < n && k < 64; ++k) {
        char name[128] = "";
        GLint size = 0; GLenum type = 0; GLsizei len = 0;
        gau(id, k, sizeof name, &len, &size, &type, name);
        const GLint loc = gul(id, name);
        GLfloat v[16] = {};
        if (loc >= 0 && (type == GL_FLOAT || type == 0x8B50 || type == 0x8B51 || type == 0x8B52)) guf(id, loc, v);
        logf("  %s type 0x%x size %d loc %d = %.3f %.3f %.3f %.3f", name, type, size, loc, v[0], v[1], v[2], v[3]);
    }
}
std::atomic<int> g_logDraws{0};   // developer: log the next main-pass draws (after its depth clear)
void logNextDraws(int n) { g_logDraws = n; }
bool skipDraw(GLuint s, GLuint e, GLsizei n, const void* i) {
    if(!t_inside&&g_persp&&g_vpW==g_fullW&&g_vpH==g_fullH)graphics::observe();
    const DrawSig d{s, e, n, i, g_boundElem, g_boundArray};
    if (g_logDraws > 0 && g_persp && g_vpW == g_fullW && g_drawsAfterClear < 40) {
        int w = 0, h = 0;
        textureSize(g_unitTex[0], w, h);
        GLint prog = 0; glGetIntegerv(0x8B8D, &prog);
        logf("draw #%d: tex0 %u (%dx%d) tex1 %u, vertices %u..%u, %d idx, buf %u, prog %d", g_drawsAfterClear, g_unitTex[0], w, h,
             g_unitTex[1], s, e, n, g_boundArray, prog);
        if (g_drawsAfterClear == 39) --g_logDraws;
    }
    // the backdrop: the dome (16 x 2048 texture) and the floor (a large square texture) are
    // one model - the floor is the large square texture drawn from the dome's vertex buffer
    // (the order of the draws changes with the view; the bike's parts use other buffers)
    if (!g_inEventGl && g_persp && g_vpW == g_fullW && g_unitTex[0] && g_boundArray) {   // (the menu background: not on the track)
        int w = 0, h = 0;
        if (textureSize(g_unitTex[0], w, h)) {
            if (w == 16 && h == 2048) {
                if (g_domeTexSeen != g_unitTex[0] || g_domeBuf != g_boundArray) logf("glcap: dome texture %u (buffer %u)", g_unitTex[0], g_boundArray);
                g_domeTexSeen = g_unitTex[0]; g_domeBuf = g_boundArray;
            } else if (g_boundArray == g_domeBuf && w == h && w >= 1024 && e >= s && e - s + 1 > 100) {
                if (g_floorTexSeen != g_unitTex[0]) logf("glcap: floor texture %u (%dx%d, buffer %u)", g_unitTex[0], w, h, g_boundArray);
                g_floorTexSeen = g_unitTex[0];
            }
        }
    }
    if (g_persp && g_vpW == g_fullW) ++g_drawsAfterClear;
    // The game uses separate welded shadow meshes for boots/helmet/etc.
    // Recognise those in THEIR current shadow pass too; they cannot be found by
    // matching visible-model buffer IDs. Cache both identities for stable hiding.
    const bool mainPass = g_persp && g_vpW == g_fullW && g_vpH == g_fullH;
    const bool shadowPass = !g_persp && (g_vpW != g_fullW || g_vpH != g_fullH);
    if (!g_nativeRiderAnimation && (g_hideAnimated || g_riderShift || g_poseOn) && (mainPass || shadowPass) && g_curRiderPart)
    {
        g_riderDraws[d] = g_frameNo;
        if (g_boundArray && g_boundElem) {
            const auto key = meshKey(g_boundArray, g_boundElem);
            if (!g_riderMeshes.contains(key))
                logf("glcap: rider %s mesh identified (vertices %u, indices %u)", shadowPass ? "shadow" : "visible", g_boundArray, g_boundElem);
            g_riderMeshes[key] = true;
        }
    }
    const bool attachment = g_riderMeshes.contains(meshKey(g_boundArray, g_boundElem));
    LOG("DrawMesh %dx%d %s vertices=%u indices=%u range=%u..%u count=%d offset=%p rider=%d attachment=%d hidden=%d",
        g_vpW, g_vpH, g_persp ? "main" : "shadow", g_boundArray, g_boundElem, s, e, n, i,
        int(g_curRiderPart), int(attachment), int(g_hideAnimated.load()));
    if (g_hideAnimated && (g_riderBuffers.contains(g_boundArray) && g_riderBuffers.at(g_boundArray))) return true;
    if (g_hideAnimated && (attachment || g_riderDraws.contains(d))) return true;
    return false;
}
// With our colour on the floor, the plate must show exactly its texture's colour where it
// is unshadowed (the texture fades into our colour at its edges): the game lights it with
// ambient + sun x cos (more or less than 1 depending on the sun) - scaled here to exactly 1
// for both of its parts (shader and fixed function, each with its own cosine), without
// emission / specular. Shadowed spots keep the ambient share: the shadows stay.
struct FloorMat { GLfloat amb[4], dif[4], emi[4], spe[4]; };
// The cosine of the sun on the plate, as each part of the floor computes it:
//  - the shader (shader_3: diffuse = dot(normalize(LightPosition), normalize(gl_NormalMatrix * gl_Normal)),
//    LightPosition a uniform in eye space),
//  - fixed function: light 0's position (eye space) against the normal in eye space.
// The plate's normal is model y: in eye space the modelview's second column.
static float plateCos(GLint prog) {
    GLfloat mv[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    float n[3] = {mv[4], mv[5], mv[6]};
    const float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (nl < 1e-6f) return 0.7f;
    GLfloat l[4] = {0, 1, 0, 0};
    bool have = false;
    if (prog) {
        typedef GLint(APIENTRY * GetUniformLocation)(GLuint, const char*);
        typedef void(APIENTRY * GetUniformfv)(GLuint, GLint, GLfloat*);
        static auto gul = (GetUniformLocation)wglGetProcAddress("glGetUniformLocation");
        static auto guf = (GetUniformfv)wglGetProcAddress("glGetUniformfv");
        const GLint loc = gul && guf ? gul(prog, "LightPosition") : -1;
        if (loc >= 0) { guf(prog, loc, l); have = true; }
    }
    if (!have) glGetLightfv(GL_LIGHT0, GL_POSITION, l);
    const float ll = sqrtf(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
    return ll > 1e-6f ? (std::max)(0.f, (n[0] * l[0] + n[1] * l[1] + n[2] * l[2]) / (nl * ll)) : 0.7f;
}
static bool floorLighting(FloorMat& m) {
    if (t_inside || !g_persp || g_vpW != g_fullW || g_vpH != g_fullH ||
        !g_bgApplied || !g_floor.tex || g_unitTex[0] != g_floor.tex || g_boundArray != g_domeBuf) return false;
    GLint prog = 0;
    glGetIntegerv(0x8B8D /*GL_CURRENT_PROGRAM*/, &prog);
    glGetMaterialfv(GL_FRONT, GL_AMBIENT, m.amb);
    glGetMaterialfv(GL_FRONT, GL_DIFFUSE, m.dif);
    glGetMaterialfv(GL_FRONT, GL_EMISSION, m.emi);
    glGetMaterialfv(GL_FRONT, GL_SPECULAR, m.spe);
    GLfloat la[4] = {1, 1, 1, 1}, ld[4] = {1, 1, 1, 1};
    glGetLightfv(GL_LIGHT0, GL_AMBIENT, la);
    glGetLightfv(GL_LIGHT0, GL_DIFFUSE, ld);
    const float cosL = plateCos(prog);
    // unshadowed light = ambient + sun * cos: scaled to exactly 1 (shadowed spots keep
    // the ambient share - the shadows stay)
    GLfloat amb[4] = {0, 0, 0, m.amb[3]}, dif[4] = {0, 0, 0, m.dif[3]};
    float L[3];
    // Beyond its shadow map (the plate's outer part) the shader finds the sun about half
    // blocked (measured in the game: edge light 0.84 of the unshadowed, same for grey,
    // blue and red): the shader part is scaled for that light, so the edge is exactly 1
    // (nearer the bike the clamp to 1 holds it; shadows keep the ambient share).
    constexpr float kBeyondShadowMap = 0.57f;
    const float sunShare = prog ? kBeyondShadowMap : 1.f;
    for (int c = 0; c < 3; ++c) {
        L[c] = m.amb[c] * la[c] + m.dif[c] * ld[c] * cosL * sunShare;
        const float k = L[c] > 0.01f ? 1.f / L[c] : 1.f;
        amb[c] = m.amb[c] * k; dif[c] = m.dif[c] * k;
    }
    static int logged = 0;
    if (!(logged & (prog ? 1 : 2))) {
        logged |= prog ? 1 : 2;
        logf("glcap: floor light (%s) %.3f %.3f %.3f (ambient %.2f x %.2f, diffuse %.2f x %.2f, cos %.3f) -> 1",
             prog ? "shader" : "fixed", L[0], L[1], L[2], m.amb[0], la[0], m.dif[0], ld[0], cosL);
    }
    static const GLfloat zero[4] = {0, 0, 0, 1};
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, amb);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, dif);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, zero);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    return true;
}
static void floorRestore(const FloorMat& m) {
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, m.amb);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, m.dif);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, m.emi);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, m.spe);
}
int graphicsDrawGroup(){
    if(!g_persp||g_vpW!=g_fullW||g_vpH!=g_fullH)return -1;
    if(g_boundArray&&g_boundArray==g_domeBuf)return 0;
    const bool body=g_riderBuffers.contains(g_boundArray)&&g_riderBuffers.at(g_boundArray);
    const bool gear=g_riderMeshes.contains(meshKey(g_boundArray,g_boundElem));
    return g_curRiderPart||body||gear?2:1;
}
void APIENTRY h_drawRange(GLenum m, GLuint s, GLuint e, GLsizei n, GLenum ty, const void* i) {
    ++g_nDrawRange;
    if (!t_inside && skipDraw(s, e, n, i)) return;
    FloorMat fm;
    const bool floor = floorLighting(fm);
    o_drawRange(m, s, e, n, ty, i);
    if(!t_inside&&graphics::needsSubjectMask()){int group=graphicsDrawGroup();if(group>=0)graphics::objectDraw(group,[=]{o_drawRange(m,s,e,n,ty,i);});}
    if (floor) floorRestore(fm);
}
void APIENTRY h_drawRangeE(GLenum m, GLuint s, GLuint e, GLsizei n, GLenum ty, const void* i) {
    ++g_nDrawRange;
    if (!t_inside && skipDraw(s, e, n, i)) return;
    FloorMat fm;
    const bool floor = floorLighting(fm);
    o_drawRangeE(m, s, e, n, ty, i);
    if(!t_inside&&graphics::needsSubjectMask()){int group=graphicsDrawGroup();if(group>=0)graphics::objectDraw(group,[=]{o_drawRangeE(m,s,e,n,ty,i);});}
    if (floor) floorRestore(fm);
}
static std::atomic<int> g_extHookedN{0};   // (glcap::extHooked)
// Windows on ARM: the driver's code must not be patched (OpenGLOn12: ARM64EC behind x64 entry points - the game crashed). The game
// asks wglGetProcAddress once and keeps the addresses in its own variables: those are swapped for ours instead (our detour calls
// the real function). No code is changed anywhere (the intro and the menu colour were off on ARM).
static int swapExt(const char* name, void* real, void* detour, void** orig) {
    HMODULE exe = GetModuleHandleW(nullptr);
    auto* dos = (IMAGE_DOS_HEADER*)exe; auto* nt = (IMAGE_NT_HEADERS*)((BYTE*)exe + dos->e_lfanew);
    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    int n = 0;
    for (WORD k = 0; k < nt->FileHeader.NumberOfSections; k++, sec++) {
        if (!(sec->Characteristics & IMAGE_SCN_MEM_WRITE) || (sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        void** a = (void**)((BYTE*)exe + sec->VirtualAddress);
        const size_t cnt = (std::max)(sec->Misc.VirtualSize, sec->SizeOfRawData) / sizeof(void*);
        for (size_t i = 0; i < cnt; i++) if (a[i] == real) { if (!n) *orig = real; a[i] = detour; n++; }
    }
    logf("glcap: %s - %d pointer(s) of the game swapped (no code patch)", name, n);
    return n > 0 ? 1 : 0;
}
bool driverHooksBlocked() {
    static int v = -1;
    if (v < 0) {
        typedef BOOL (WINAPI *IsWow2)(HANDLE, USHORT*, USHORT*);
        IsWow2 iw = (IsWow2)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2");
        USHORT proc = 0, native = 0;
        v = (iw && iw(GetCurrentProcess(), &proc, &native) && native == 0xAA64) || GetModuleHandleW(L"OpenGLOn12.dll") ? 1 : 0;
        if (!v) {   // test: %LOCALAPPDATA%\MXBikesHtmlUIrm.sim - behave like Windows on ARM on an x64 PC (the ARM path can be tried there)
            wchar_t la[MAX_PATH]; const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH);
            if (n && n < MAX_PATH - 40 && GetFileAttributesW((std::wstring(la) + L"\\MXBikesHtmlUI\\arm.sim").c_str()) != INVALID_FILE_ATTRIBUTES) { v = 1; logf("glcap: arm.sim - Windows on ARM simulated"); }
        }
    }
    return v == 1;
}
template <class T>
int hookExt(const char* name, T detour, T* orig) {
    void* p = (void*)wglGetProcAddress(name);
    if (!p || (ULONG_PTR)p < 4 || (ULONG_PTR)p == (ULONG_PTR)-1) return 0;
    if (driverHooksBlocked()) return swapExt(name, p, (void*)detour, (void**)orig);   // Windows on ARM: no code patch (see swapExt)
    const MH_STATUS s = MH_CreateHook(p, (void*)detour, (void**)orig);
    if (s != MH_OK) { logf("glcap: %s at %p not hooked (%d)", name, p, (int)s); return 0; }
    return MH_EnableHook(p) == MH_OK;
}
void hookExtensions() {   // GL thread, context current
    g_classify = classifyModelview;
    static bool done = false;
    if (done) return;
    done = true;
    // Windows on ARM (the game runs in x64 emulation): there is no OpenGL driver, Microsoft's mapping layer OpenGLOn12.dll
    // translates to DirectX 12. Its functions are ARM64EC code behind x64 entry points - patching their start breaks them
    // (a laptop: the game crashed in OpenGLOn12.dll with an illegal instruction right after these hooks).
    // The extension functions live in that driver (opengl32.dll's own exports are fine), so they are not hooked there; the
    // features that need them (buffer tracking for the rider / subject mask) stay off on such PCs.
    if (driverHooksBlocked()) logf("glcap: Windows on ARM / OpenGLOn12 - the game's pointers to the driver's extension functions are swapped instead of hooks");
    int n = hookExt("glBufferData", h_bufData, &o_bufData) + hookExt("glBufferDataARB", h_bufDataA, &o_bufDataA) +
            hookExt("glBufferSubData", h_bufSub, &o_bufSub) + hookExt("glBufferSubDataARB", h_bufSubA, &o_bufSubA) +
            hookExt("glBindBuffer", h_bindBuf, &o_bindBuf) + hookExt("glBindBufferARB", h_bindBufA, &o_bindBufA) +
            hookExt("glMapBuffer", h_map, &o_map) + hookExt("glMapBufferARB", h_mapA, &o_mapA) +
            hookExt("glDrawRangeElements", h_drawRange, &o_drawRange) + hookExt("glDrawRangeElementsEXT", h_drawRangeE, &o_drawRangeE) +
            hookExt("glActiveTexture", h_activeTex, &o_activeTex) + hookExt("glActiveTextureARB", h_activeTexA, &o_activeTexA);
    n += hookExt("glDeleteBuffers", h_deleteBuf, &o_deleteBuf) + hookExt("glDeleteBuffersARB", h_deleteBufA, &o_deleteBufA);
    {   // the state notes (a hook that is missing where the driver has the function: no tracking, the overlay asks the driver as before)
        const bool hasProg = wglGetProcAddress("glUseProgram") != nullptr, hasFbo = wglGetProcAddress("glBindFramebuffer") != nullptr;
        const bool hasVao = wglGetProcAddress("glBindVertexArray") != nullptr, hasSmp = wglGetProcAddress("glBindSampler") != nullptr;
        const int a = hookExt("glUseProgram", h_useProg, &o_useProg), b = hookExt("glUseProgramObjectARB", h_useProgA, &o_useProgA);
        const int c = hookExt("glBindFramebuffer", h_bindFbo, &o_bindFbo), d = hookExt("glBindFramebufferEXT", h_bindFboE, &o_bindFboE);
        const int e = hookExt("glBindVertexArray", h_bindVao, &o_bindVao), f = hookExt("glBindSampler", h_bindSmp, &o_bindSmp);
        n += a + b + c + d + e + f;
        g_stateHooksOk = (!hasProg || a) && (!hasFbo || c) && (!hasVao || e) && (!hasSmp || f);
        logf("glcap: state notes %s (program %d/%d, framebuffer %d/%d, vertex array %d, sampler %d)", g_stateHooksOk ? "on" : "off", a, b, c, d, e, f);
    }
    n += hookExt("glCompressedTexImage2D", h_compTex, &o_compTex) + hookExt("glCompressedTexImage2DARB", h_compTexA, &o_compTexA);
    logf("glcap: %d extension functions hooked", n);
    g_extHookedN = n;
}
void reportExtensions() {   // every ~2 s: what was used
    static DWORD last = GetTickCount();
    if (GetTickCount() - last < 2000) return;
    last = GetTickCount();
    std::string top;
    {
        std::lock_guard<std::mutex> lk(g_bufMx);
        g_animBuf.clear();
        for (auto& kv : g_bufUploads)
            if (g_frames > 0 && kv.second.first >= 2 * g_frames - g_frames / 10) g_animBuf[kv.first] = true;
        g_frames = 0;
        for (auto& kv : g_bufUploads) {
            char b[64]; snprintf(b, sizeof b, " buf%u:%ldx/%lldKB", kv.first, kv.second.first, kv.second.second / 1024); top += b;
            if (top.size() > 600) break;
        }
        g_bufUploads.clear();
    }
    static int reports = 0;
    if (++reports > 3 && !g_hideAnimated) return;   // (a few at start, then only while hiding)
    logf("glcap ext 2s: bufData %ld (%lld KB), bufSub %ld (%lld KB), map %ld, bind %ld, drawRange %ld |%s",
         g_nBufData.exchange(0), g_bytesData.exchange(0) / 1024, g_nBufSub.exchange(0), g_bytesSub.exchange(0) / 1024,
         g_nMap.exchange(0), g_nBind.exchange(0), g_nDrawRange.exchange(0), top.c_str());
}

void setHideAnimated(bool on) {
    if (g_hideAnimated.exchange(on) != on) {
        logf("glcap: rider draw suppression %s", on ? "on" : "off");
        if (!on) g_forgetRiderParts = true;   // (what it took for rider parts: forgotten - a wrong guess, e.g. the
    }                                         //  bike's steer, must not stay hidden / blurred as "rider")
}
bool menu3dSeen() { return g_floorTexSeen != 0; }
bool extHooked() { return g_extHookedN > 0; }
void setInEvent(bool on) { g_inEventGl = on; }
void setMenuScene(bool on) { g_menuSceneGl = on; }
bool trackedState(TrackedState& s) {   // false: not known (yet) - the caller asks the driver
    if (!g_stateKnown || !g_stateHooksOk) return false;
    s.prog = (int)g_curProg; s.activeTexture = 0x84C0 + g_activeUnit; s.drawFbo = (int)g_drawFbo; s.sampler0 = (int)g_sampler0;
    s.tex0 = (int)g_unitTex[0]; s.arrayBuf = (int)g_boundArray; s.vao = (int)g_vao;
    return true;
}
unsigned long long calls() { return g_nCalls; }
bool backdropReady() { std::lock_guard<std::mutex> lk(g_bgMx); return !g_bgWant || g_bgApplied; }
bool riderBoxKnown() { return g_riderBoxValid; }
unsigned long long swaps() { return g_swapFrame; }
void setRoll(float deg) { g_rollDeg = deg; }
void setZoom(float s) { g_zoomMain = s; }
void setRiderPose(bool on, int joints, const float* oldPose, const float* nowPose, int segs, const int* pairs, const float* radii) {
    std::lock_guard<std::mutex> lk(g_poseMx);
    if (!on) { g_poseOn = false; g_binds.clear(); g_segX.clear(); return; }
    if (!g_poseOn || (int)g_segs.size() != segs) {   // a new pose run: bind afresh
        g_segs.clear();
        for (int k = 0; k < segs; ++k) g_segs.push_back({pairs[2 * k], pairs[2 * k + 1]});
        g_segR.assign(radii ? radii : nullptr, radii ? radii + segs : nullptr);
        g_jOld.assign(oldPose, oldPose + 3 * joints);
        g_binds.clear();
    }
    g_jNow.assign(nowPose, nowPose + 3 * joints);
    updateSegX();
    g_poseOn = true;
}
void setRiderOffset(bool on, float along, float up) { g_riderOff[0] = along; g_riderOff[1] = up; g_riderShift = on; }
void setNativeRiderAnimation(bool on) { g_nativeRiderAnimation=on; }
void setRiderBox(bool valid, const float mn[3], const float mx[3]) {
    g_riderBoxValid = valid;
    if (valid) for (int k = 0; k < 3; ++k) { g_riderMin[k] = mn[k]; g_riderMax[k] = mx[k]; }
}

std::mutex g_dumpMx;
unsigned g_dumpTex = 0;
std::string g_dumpFile;
void dumpTexture(unsigned tex, const std::string& file) { std::lock_guard<std::mutex> lk(g_dumpMx); g_dumpTex = tex; g_dumpFile = file; }
void doDump() {
    unsigned tex; std::string file;
    { std::lock_guard<std::mutex> lk(g_dumpMx); tex = g_dumpTex; file = g_dumpFile; g_dumpTex = 0; }
    if (!tex) return;
    ++t_inside;
    GLint prev = 0, w = 0, h = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
    o_glBindTexture(GL_TEXTURE_2D, tex);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);
    if (w > 0 && h > 0 && w <= 8192 && h <= 8192) {
        std::vector<unsigned char> px((size_t)w * h * 4);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        if (FILE* f = fopen(file.c_str(), "wb")) {
            const int hdr[2] = {w, h};
            fwrite(hdr, sizeof hdr, 1, f);
            fwrite(px.data(), 1, px.size(), f);
            fclose(f);
            logf("glcap: texture %u (%dx%d) saved to %s", tex, w, h, file.c_str());
        }
    }
    o_glBindTexture(GL_TEXTURE_2D, (GLuint)prev);
    --t_inside;
}

void onSwap() {
    // (after a core swap the frame hook may come before our GL hooks are complete: their
    // originals would still be null - nothing of glcap runs until then)
    if (!g_installed) return;
    doDump();
    doListProgram();
    ++g_frames; ++g_frameNo; ++g_swapFrame;
    {   // diagnosis: the game's largest viewport of this frame against the window - a difference is written once per change (at most 12 times)
        static int lastW = -1, lastH = -1, lines = 0;
        g_vpMaxW = g_vpFrameW; g_vpMaxH = g_vpFrameH; g_vpFrameW = g_vpFrameH = 0;
        if (g_vpMaxW > 0 && g_fullW > 0 && (g_vpMaxW != lastW || g_vpMaxH != lastH) && g_swapFrame > 5) {
            lastW = g_vpMaxW; lastH = g_vpMaxH;
            if ((g_vpMaxW != g_fullW || g_vpMaxH != g_fullH) && lines < 12) {
                ++lines; std::string all; for (int i = 0; i < g_vpSetN; i++) all += (i ? ", " : "") + std::to_string(g_vpSet[i][0]) + "x" + std::to_string(g_vpSet[i][1]);
                logf("glcap: the game's main viewport is %dx%d, the window's client area %dx%d (viewports in the frame: %s)", g_vpMaxW, g_vpMaxH, g_fullW, g_fullH, all.c_str());
                if (const HWND w = WindowFromDC(wglGetCurrentDC())) windowDiag(w);
            }
        }
        // the viewport the game left behind at the end of the frame (the picture is drawn into it): smaller than the window = small picture in the bottom left
        static int endX = -1, endY = -1, endW = -1, endH = -1, endLines = 0;
        if (g_fullW > 0 && g_swapFrame > 5 && (g_vpX != endX || g_vpY != endY || g_vpW != endW || g_vpH != endH)) {
            endX = g_vpX; endY = g_vpY; endW = g_vpW; endH = g_vpH;
            if ((endX != 0 || endY != 0 || endW != g_fullW || endH != g_fullH) && endLines < 40) {
                ++endLines;
                GLint sc[4] = {0, 0, 0, 0}; glGetIntegerv(GL_SCISSOR_BOX, sc);
                logf("glcap: at the end of the frame the game's viewport is %d,%d %dx%d (window %dx%d), scissor %d,%d %dx%d %s, last pass of the frame", endX, endY, endW, endH, g_fullW, g_fullH, sc[0], sc[1], sc[2], sc[3], glIsEnabled(GL_SCISSOR_TEST) ? "on" : "off");
            }
        }
        g_vpSetN = 0;
    }
    if (g_diagNow.exchange(false)) {   // a report was opened: the window, the viewport and (Dirtworks) the mod's newest log lines of this moment
        logf("glcap: report diagnosis: game viewport at the end of the last frame %d,%d %dx%d, window %dx%d", g_vpX, g_vpY, g_vpW, g_vpH, g_fullW, g_fullH);
        if (const HWND w = WindowFromDC(wglGetCurrentDC())) windowDiag(w);
        proxyDiag(true);
    }
    g_quadsWanted = nativetext::wantsQuads();
    if (!g_stateKnown || g_swapFrame % 600 == 0) syncState();
    endFramePasses();
    g_frameBegun = false;
    hookExtensions();
    reportExtensions();
    nativetext::onFrameEnd();
    applyBackdropColour();
    if (g_wrapRestore && g_rcvScale == 1.f) { ++t_inside; restoreWraps(); --t_inside; g_wrapRestore = false; }
    // the game's own picture (no camera of ours): learn the backdrop colours
    if (!g_inEventGl && !g_takeover && g_gameNowValid && --g_bgCountdown <= 0) { g_bgCountdown = 60; sampleBackdrop(); }
    camFrame();
    // Note: called from inside our SwapBuffers hook, before our own drawing.
    if (g_state == 2) {
        fprintf(g_out, "==== end of frame (%ld lines)\n", g_lines);
        fclose(g_out);
        g_out = nullptr;
        g_state = 0;
        logf("glcap: frame written (%ld lines)", g_lines);
    } else if (g_state == 1) {
        g_out = fopen(g_file.c_str(), "w");
        g_lines = 0;
        g_state = g_out ? 2 : 0;
        if (g_out) {
            std::lock_guard<std::mutex> lk(g_texMx);
            fprintf(g_out, "==== known textures: %zu\n", g_texSize.size());
            for (auto& kv : g_texSize) fprintf(g_out, "tex %u %dx%d\n", kv.first, kv.second.first, kv.second.second);
            fprintf(g_out, "==== frame start\n");
        }
    }
}

void setTarget(float x, float y, float zoom, const Cam* cam) {
    std::lock_guard<std::mutex> lk(g_camMx);
    g_tShiftX = x; g_tShiftY = y; g_tZoom = zoom;
    g_camHas = cam != nullptr;
    if (cam) g_camTarget = *cam;
}
bool sunSeen(float dir[3], float col[3]) {
    std::lock_guard<std::mutex> lk(g_sunMx);
    if (!g_sunSeen) return false;
    for (int i = 0; i < 3; ++i) { dir[i] = g_sunDir[i]; col[i] = g_sunCol[i]; }
    return true;
}
bool sceneView(float eye[3], float fwd[3], std::vector<float>* objects) {
    std::lock_guard<std::mutex> lk(g_objMx);
    if (!g_viewValid) return false;
    eye[0] = g_eyeNow.x; eye[1] = g_eyeNow.y; eye[2] = g_eyeNow.z;
    fwd[0] = g_fwdNow.x; fwd[1] = g_fwdNow.y; fwd[2] = g_fwdNow.z;
    if (objects) {
        objects->clear();
        for (size_t i = 0; i < g_objPos.size(); ++i) {
            objects->push_back(g_objPos[i].x); objects->push_back(g_objPos[i].y);
            objects->push_back(g_objPos[i].z); objects->push_back((float)g_objCount[i]);
        }
    }
    return true;
}
// How the picture is scaled: screen position (-1..1) = slope (metres aside per metre ahead) * x / y. Asks for a fresh reading (a frame later) at every call.
bool viewScale(float& x, float& y) {
    g_projOnce = true;
    std::lock_guard<std::mutex> lk(g_objMx);
    if (!g_projValid) return false;
    x = fabsf(g_projLast[0]); y = fabsf(g_projLast[5]);
    return x > 0.1f && x < 20 && y > 0.1f && y < 20;
}
// Debug view: everything as normalized screen positions (0..1, y down).
std::string debugJson(const std::vector<std::pair<std::string, std::array<float, 3>>>& targets, bool raw) {
    g_projAskedFrame = g_swapFrame ? g_swapFrame : 1;   // (from the next frame on the projection is read back again)
    std::lock_guard<std::mutex> lk(g_objMx);
    if (!g_projValid || g_objMat.empty()) return "{\"ok\":false}";
    auto project = [&](float x, float y, float z, float& u, float& v) {   // eye space (game's) -> screen
        const float* P = g_projLast;
        const float cx = P[0] * x + P[4] * y + P[8] * z + P[12], cy = P[1] * x + P[5] * y + P[9] * z + P[13];
        const float cw = P[3] * x + P[7] * y + P[11] * z + P[15];
        if (cw <= 1e-4f) return false;
        u = (cx / cw + 1) / 2; v = (1 - cy / cw) / 2;
        return true;
    };
    std::string o = "{\"ok\":true,\"objects\":[";
    int nOut = 0;
    char b[512];
    for (size_t i = 0; i < g_objMat.size(); ++i) {
        const float* m = g_objMat[i].m;
        float u, v, pts[3][2] = {{-1, -1}, {-1, -1}, {-1, -1}};
        if (!project(m[12], m[13], m[14], u, v)) continue;
        const char* sep = nOut++ ? "," : "";
        for (int k = 0; k < 3; ++k) {   // axis tips, 8 cm along the object's own axes
            const float* c = m + k * 4;
            const float l = sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
            const float s = l > 1e-6f ? 0.08f / l : 0;
            project(m[12] + c[0] * s, m[13] + c[1] * s, m[14] + c[2] * s, pts[k][0], pts[k][1]);
        }
        snprintf(b, sizeof b, "%s{\"i\":%zu,\"n\":%d,\"u\":%.4f,\"v\":%.4f,\"ax\":[%.4f,%.4f,%.4f,%.4f,%.4f,%.4f],\"p\":[%.3f,%.3f,%.3f]",
                 sep, i, g_objCount[i], u, v, pts[0][0], pts[0][1], pts[1][0], pts[1][1], pts[2][0], pts[2][1],
                 g_objPos[i].x, g_objPos[i].y, g_objPos[i].z);
        o += b;
        if (raw) {
            o += ",\"m\":[";
            for (int k = 0; k < 16; ++k) { snprintf(b, sizeof b, "%s%.6f", k ? "," : "", m[k]); o += b; }
            o += "]";
        }
        o += "}";
    }
    o += "],\"targets\":[";
    const float* G = g_GLast;
    nOut = 0;
    for (size_t i = 0; i < targets.size(); ++i) {
        const auto& t = targets[i].second;   // reference frame -> eye (S-space) -> game eye (z flipped)
        const float x = G[0] * t[0] + G[4] * t[1] + G[8] * t[2] + G[12];
        const float y = G[1] * t[0] + G[5] * t[1] + G[9] * t[2] + G[13];
        const float z = -(G[2] * t[0] + G[6] * t[1] + G[10] * t[2] + G[14]);
        float u, v;
        if (!project(x, y, z, u, v)) continue;
        std::string nm = targets[i].first;
        for (char& ch : nm) if (ch == '"' || ch == '\\' || (unsigned char)ch < 32) ch = '_';
        snprintf(b, sizeof b, "%s{\"name\":\"%s\",\"u\":%.4f,\"v\":%.4f,\"p\":[%.3f,%.3f,%.3f]}", nOut++ ? "," : "", nm.c_str(), u, v, t[0], t[1], t[2]);
        o += b;
    }
    return o + "]}";
}
void armTransition(float seconds) { if (kMatrixCamera) g_armUntil = qpcSec() + seconds; }
std::string objectsJson() {
    std::lock_guard<std::mutex> lk(g_objMx);
    std::string o = "[";
    char b[96];
    for (size_t i = 0; i < g_objPos.size(); ++i) {
        snprintf(b, sizeof b, "%s[%.3f,%.3f,%.3f,%d]", i ? "," : "", g_objPos[i].x, g_objPos[i].y, g_objPos[i].z, g_objCount[i]);
        o += b;
    }
    return o + "]";
}
void setReceiverScale(float k) { g_rcvScale = k; if (k == 1.f) g_wrapRestore = true; }
bool currentCam(Cam& out) {
    std::lock_guard<std::mutex> lk(g_camMx);
    if (g_camHas) { out = g_camTarget; return true; }
    if (!g_gameNowValid) return false;
    out = g_gameNow;
    return true;
}
int shiftHits() { return g_shiftHits; }

// The size of a texture: as seen created, else asked from GL (textures made before our
// hooks - at game start or before a core swap - are not in the list). GL thread only.
bool textureSize(unsigned tex, int& w, int& h) {
    if (!tex) return false;
    {
        std::lock_guard<std::mutex> lk(g_texMx);
        auto it = g_texSize.find(tex);
        if (it != g_texSize.end()) { w = it->second.first; h = it->second.second; g_sizeFast[tex & 4095] = tex; return true; }
        auto miss = g_texMiss.find(tex);
        if (miss != g_texMiss.end()) {   // (asked a moment ago and it had no level 0 yet / is unknown: not at every bind - each question stops the driver)
            if (g_swapFrame - miss->second < 120) return false;
            g_texMiss.erase(miss);
        }
    }
    // (only with our GL hooks in place: right after a core swap the draw hooks may run before
    // them - o_glBindTexture would still be null)
    if (!wglGetCurrentContext() || !o_glBindTexture) return false;
    ++t_inside;
    GLint prev = 0, tw = 0, th = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
    o_glBindTexture(GL_TEXTURE_2D, tex);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tw);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &th);
    o_glBindTexture(GL_TEXTURE_2D, (GLuint)prev);
    --t_inside;
    if (tw <= 0 || th <= 0) { std::lock_guard<std::mutex> lk(g_texMx); g_texMiss[tex] = g_swapFrame; return false; }
    w = tw; h = th;
    std::lock_guard<std::mutex> lk(g_texMx);
    g_texSize[tex] = {tw, th};
    g_texMiss.erase(tex);
    g_sizeFast[tex & 4095] = tex;
    return true;
}

// Our overlay's own GL calls must not be logged / pollute the registry.
struct Guard { Guard() { ++t_inside; } ~Guard() { --t_inside; } };
}  // namespace glcap

// Exposed so overlay.cpp can mark its drawing.
void glcapEnterOwn() { ++glcap::t_inside; }
void glcapLeaveOwn() { --glcap::t_inside; }
