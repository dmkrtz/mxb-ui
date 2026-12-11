#pragma once
#include <string>

// Draws the CEF frame on top of the game (wglSwapBuffers hook) and routes input.
namespace overlay {
bool install(const std::string& url, const std::string& dataDir);
// Remember what the native frame looks like right now inside the given UI-space
// region, under `name`. Afterwards the plugin broadcasts
// {"type":"nativeScreen","screen":name} whenever that screen is visible again.
void learnScreen(const std::string& name, float x0, float y0, float x1, float y1);
void uninstall();
// After uninstall: false = our window procedure is still in the chain (keep the module loaded).
bool detached();
void setVisible(bool v);
// Draw our own cursor (only when the game's pointer sprite is blanked).
void setDrawCursor(bool v);
// Hide the cursor, e.g. while riding (the game hides its pointer then too).
void setCursorHidden(bool v);
// Black over the game's 3D menu (once it is drawn) until off; then fades out.
void setCurtain(bool on);
// Darkens the picture's edges towards a colour (0 = off .. 1 = strong), e.g. to hide
// the end of the floor plate while the camera is far out.
void setVignette(float strength, float r, float g, float b);
bool curtainOn();
// While true, keyboard input goes only to the UI (a text field has focus).
void setUiTyping(bool v);
bool visible();
// GetTickCount() of the game's first frame (its splash screen), 0 = none yet.
unsigned firstFrame();
// Simulates a left click on the *native* game UI at virtual UI coords
// (the 16:9 space used by the .mnu files, 0..1 on both axes).
// wait = return only after the click was delivered (~110 ms).
void nativeClick(float nx, float ny, bool wait = false);
// Mouse wheel over a UI point (delta: +120 = one notch up, -120 = down).
void nativeWheel(float nx, float ny, int delta, bool wait = false);
// Types text into the game (focused native control), as WM_CHAR input.
void nativeType(const std::wstring& text, bool wait = false);
// Sends a key press (virtual key) to the native game UI.
void nativeKey(int vk);
// GetTickCount() of the last mouse drag on the 3D view (a button held there).
unsigned lastGameDrag();
// GetTickCount() of the user's last key / click / real mouse move.
unsigned lastUserInput();
}
