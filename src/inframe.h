// The HTML layer drawn into the game's own frame (like the Steam overlay) - src/inframe.cpp.
// The WebView renders into a composition visual that is on no window; its picture is drawn over every game frame in
// SwapBuffers. Works in every display mode, also where the graphics driver puts a borderless full screen game directly on the
// monitor (nothing over the game window shows there - reported: RTX 4070, 3440x1440 borderless).
#pragma once
#include <windows.h>

namespace inframe {
// Game thread, before the WebView's root visual is set: the visual to give it (put_RootVisualTarget). nullptr = not available
// (then the layer goes onto the game window with DirectComposition, as before).
IUnknown* CreateVisual(void (*log)(const char*, ...));
void ForceMemory(bool on);     // htmlui.ini in_frame_gpu=0: never the graphics card path (interop) - always through memory
void SetSize(int w, int h);      // game thread: the game window's client size (= the WebView's bounds)
void SetShown(bool on);          // the layer is on the screen (else it renders off screen, nothing is drawn)
// The mouse pointer drawn into the game's frame over the layer (borderless / fullscreen, where Windows' own pointer is not used): read at the
// frame's end, so it moves with every game frame - in the page's picture it moved only as often as a new picture came from the capture.
void SetPointerImage(int w, int h, int hotX, int hotY, const unsigned char* bgra);   // straight alpha, top row first
void SetPointer(HWND wnd, bool shown);   // game thread, every frame: the window whose client area it belongs to
unsigned PointerMoves();         // perf: frames in which it stood somewhere else than in the frame before, since the last call
void Draw(HDC dc);               // in the game's SwapBuffers (its GL context current), before the frame is shown
bool Active();                   // the visual exists and nothing failed
unsigned long long Captured();   // pictures taken from the capture so far (perf: how often the page's picture changed)
void Times(double& take, double& lock, double& unlock, double& quad, unsigned& n, unsigned& copies);   // perf: summed us since the last call
                                 // (take = new pictures, lock / unlock = interop, quad = drawing), n = frames drawn, copies = pictures copied into GL's own texture
bool OnGpu();                    // the graphics card path (interop) is in use (else through memory)
bool Failed();                   // the capture / drawing could not start: the caller falls back to DirectComposition
void Shutdown();                 // game thread
// A second visual over the page's (game thread): another WebView renders into it - the MXB-Mods browser, which as a child window
// was covered by the game in borderless full screen. Position / size in client pixels; nullptr = in-frame not active.
IUnknown* CreateExtraVisual();
void SetExtraRect(int x, int y, int w, int h);
void SetExtraShown(bool on);
}
