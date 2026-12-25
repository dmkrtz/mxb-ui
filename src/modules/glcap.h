#pragma once
#include <string>
#include <vector>
#include <array>

// Diagnostic: records the GL calls of ONE game frame to a text file, to learn
// how the game draws its UI (text glyphs, sprites). Armed with F10 in-game;
// the frame between the next two SwapBuffers is written to `file`.
// Also keeps a registry texture id -> size (from glTexImage2D) at all times.
namespace glcap {
bool install(const std::string& file);
void arm();          // capture the next frame
bool detectReplacedGl();   // at plugin start: the same test, true = a replacement OpenGL is loaded
bool replacedGl();   // a replacement opengl32.dll (e.g. Dirtworks RTX) runs the game's OpenGL
void requestDiag();  // log window, viewport and the replacement OpenGL's newest log lines in the next frame (a report was opened)
void onSwap();       // call at the start of every SwapBuffers hook
bool textureSize(unsigned tex, int& w, int& h);
// Our camera around the reference object (normally the bike), in its frame:
// yaw/pitch (radians) and distance from the look-at point (tx,ty,tz).
struct Cam { float yaw = 0, pitch = 0, dist = 3, tx = 0, ty = 0, tz = 0; };
// Where the 3D view should go (glides there): screen move / scale (NDC units:
// 2 = whole width/height; +x right, +y up; zoom 1 = unchanged) and our own
// camera (nullptr = the game's camera). See scene.json.
void setTarget(float x, float y, float zoom, const Cam* cam);
// The camera to start from when the user starts orbiting: ours if set, else
// the game's current one. False while there is no 3D scene.
bool currentCam(Cam& out);
// The sun the game last gave GL (GL_LIGHT0 world direction, diffuse colour).
bool sunSeen(float dir[3], float col[3]);
// Draw the ground piece that receives the bike's shadow k times larger (1 = off).
void setReceiverScale(float k);
// Menu background colour (clear colour + fog colour); off = the game's own.
void setMenuBackground(bool on, float r, float g, float b, bool noDirt = false);
// fn runs once per frame, after the game's update, before it draws anything.
void setFrameStart(void (*fn)());
// Saves a texture's pixels (RGBA, top row first as GL stores it) to `file` on the next frame.
void dumpTexture(unsigned tex, const std::string& file);
// Animated models (vertices uploaded every pass: the rider) are drawn collapsed.
void setHideAnimated(bool on);
// Start curtain: the menu's 3D scene is drawn; our colour is on it (or none wanted); the rider area is known.
bool menu3dSeen();
// The GL driver's extension functions are hooked (buffers, range draws). Not on Windows on ARM (OpenGLOn12): there the
// scene recognition (backdrop, floor, rider box) and everything built on it - intro swing, menu colour, hidden rider - is off.
bool extHooked();
void setMenuScene(bool on);   // a screen with the 3D scene of the main menu / bike selection / profiles: only there the smart camera works
void setInEvent(bool on);   // on the track: the menu background and the rider of the menu are not looked at (scene module)
// the GL state the game set through hooked calls (program, draw framebuffer, active unit, unit 0's 2D texture and sampler, array buffer,
// vertex array) - for the overlay, which puts it back after drawing: asking the driver for it stops the driver (see glcap.cpp g_stateKnown)
struct TrackedState { int prog, activeTexture, drawFbo, sampler0, tex0, arrayBuf, vao; };
bool trackedState(TrackedState& s);
unsigned long long calls();   // hooked GL calls of the game so far (sampling profile)
// Windows on ARM (x64 emulation) or Microsoft's OpenGLOn12 mapping layer: the driver's functions must not be hooked - known
// from the start (before the first frame), e.g. so that the start curtain is not even shown there.
bool driverHooksBlocked();
bool backdropReady();
bool riderBoxKnown();
unsigned long long swaps();   // frames presented so far (the scene's animations advance per frame: they wait while the game is busy)
// Tilt (roll) of the main 3D view in degrees, 0 = level. NOTE: any change of the
// projection makes the game's shadows / sun follow the camera - not used any more.
void setRoll(float deg);
// Zoom of the main 3D view: < 1 = narrower field of view (tele), 1 = normal.
void setZoom(float scale);
void logNextDraws(int frames);
void listProgram(int id);
// The rider moved sideways away from the bike by `along` metres (and `up`): walking out / in.
void setRiderOffset(bool on, float along, float up);
void setNativeRiderAnimation(bool on);  // learn model identities without deforming vertices
// The rider posed by us: joints (x, y, z in the bike's model space) of his pose at the
// start and now, and the body segments between them (joint index pairs).
void setRiderPose(bool on, int joints, const float* oldPose, const float* nowPose, int segs, const int* pairs,
                  const float* radii = nullptr);   // radii: each segment's thickness (m)
// The rider's area (reference frame, from the bones): parts drawn there are his add-ons.
void setRiderBox(bool valid, const float mn[3], const float mx[3]);
// The game is about to switch its camera (screen change): bridge it with a
// short glide if the switch happens within `seconds`.
void armTransition(float seconds);
// Last frame's 3D objects relative to the reference: [[x,y,z,meshes],...] (y up).
std::string objectsJson();
// The game's camera (eye, unit view direction) and last frame's 3D objects
// [x,y,z,meshes]* in the reference frame (the bike's: y up). False while unknown.
bool sceneView(float eye[3], float fwd[3], std::vector<float>* objects);
bool viewScale(float& x, float& y);   // the picture's scale: screen position (-1..1) = slope * x / y
// Debug view: last frame's objects (screen position, axes, reference-frame
// coords, optional raw modelview) and the given named points (reference frame).
std::string debugJson(const std::vector<std::pair<std::string, std::array<float, 3>>>& targets, bool raw);
int shiftHits();     // number of projections adjusted so far (diagnostic)
}
