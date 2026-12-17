#pragma once
#include <cstdint>
#include <string>

// Reads the text the game draws, every frame.
//
// MX Bikes draws each UI character as an immediate-mode quad (glBegin(GL_QUADS),
// glTexCoord2fv + glVertex3fv) textured with a bitmap font atlas. The .fnt
// files are plain: at 0x10c a table of 256 records x 40 bytes
//   [valid, bearing, width, advance, x0, x1, y0, y1, 0, 0]
// gives each character's pixel rect in the atlas. So the top-left texel of a
// quad identifies its character. Hidden dialogs (alpha 0) are drawn too, so
// their text is readable as well.
//
// The GL hooks live in glcap.cpp and feed onGlyphQuad(); onFrameEnd() closes a
// frame. snapshotJson() returns the last complete frame as text lines.
namespace nativetext {
// Load a .fnt glyph table (main.fnt, data.fnt, ...). Returns false if invalid.
bool loadFont(const std::string& path);
// Is a font loaded, i.e. does the GL side have to put the game's glyph quads together at all? (no font: nothing reads them)
bool wantsQuads();
// The GL texture the game uses for a loaded font (e.g. "main.fnt"), 0 = not seen yet.
unsigned fontTexture(const std::string& name);
// GL thread: deletion/redefinition invalidates the learned identity of this name.
void forgetTexture(unsigned tex);

// GL thread: one textured quad. uv = tex coords of 4 corners, xy = vertex x/y.
void onGlyphQuad(unsigned tex, int texW, int texH, const float uv[4][2], const float xy[4][2]);
void onFrameEnd();
// Number of frames the game has drawn (any thread).
uint64_t frameNumber();
// {"frame":N,"fps":F,"age":ms}: frames drawn, frames per second over the
// last 500 ms, and milliseconds since the last frame (large = game hangs).
std::string frameJson();

// Any thread. Lines of the last frame:
// [{"text":"Bike:","x":..,"y":..,"w":..,"h":..}, ...]  in window-normalized
// coords (0..1, top-left origin), sorted top-to-bottom, left-to-right.
std::string snapshotJson();

// Any thread. Non-text textured quads of the last frame (sprites such as
// buttons and scrollbar thumbs, also drawn invisibly) inside a window region:
// [[x, y, w, h], ...] window-normalized.
std::string quadsJson(float x0, float y0, float x1, float y1);
}
