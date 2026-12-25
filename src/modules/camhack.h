#pragma once
#include <string>

// Drives the game's OWN menu camera: the orbit values the viewer edits
// (profile.ini [ui] home_camera* / home_camera2*: distance, anglex, angley,
// shiftx, shifty). They live as 5 floats in mxbikes.exe's data section; we
// find them by the values the profile holds and then change them in place, so
// the game renders everything (shadows, backdrop, light) for the new view.
namespace camhack {
struct Orbit { float dist = 3, ax = 0, ay = 5, sx = 0, sy = 0; };   // ax/ay in degrees, sx/sy pan

// Reads the profile's values and finds them in memory (call once the game
// shows its main menu, i.e. after it loaded the profile). Returns found sets.
int init(const std::string& profileIni);
// MXB-UI: the places of the two camera sets and the light table (from the signature scan, sigs.h)
void setAddresses(float* set0, float* set1, float* lights, float* lightsEnd);
bool found(int set);                       // set: 0 = home_camera, 1 = home_camera2
bool get(int set, Orbit& out);             // current values in the game
Orbit initial(int set);                    // values at start (profile)
// MXB-UI: the values the game shall keep (written back before the game saves the profile)
void setInitial(int set, const Orbit& o);
// Glide the set to these values (written every frame until reached; then the
// game owns them again, e.g. for the viewer).
// seconds > 0: a timed, eased move (screen changes); else a quick follow (controls).
void glideTo(int set, const Orbit& o, float seconds = 0);
// Write at once (no glide), e.g. to carry the view over to another set.
void snap(int set, const Orbit& o);
void restoreFinal();                   // the game closes: the profile's values back, no camera move of ours after that
// userMoving: the user drags the 3D view right now (their moves are never undone).
void tick(bool userMoving = false);
// Keep the camera where it is for ms: the UI drives the game's hidden menus
// (list reading = clicks / wheel steps the game may take as camera input).
void hold(unsigned ms);
bool gliding(int set);
// Turn the set around the bike at degPerSec (0 = stop), e.g. the showcase.
void spin(int set, float degPerSec);   // a glide of this set is still running

// The game's sun (one global the game copies to every object each frame):
// direction (unit, y up) followed by its colour. Found from the values the
// game hands to GL. el/az in degrees, strength scales the colour.
struct Sun { float el = 60, az = 0, strength = 1; };
bool sunFind(const float dir[3], const float col[3]);
bool sunFound();
// The sun at the place it had last time in this game build (see camhack.cpp) if the values there look like
// one (unit direction, plausible colour): no search needed, available at once.
bool sunUseKnown();
// Set at once (no glide), e.g. under the start curtain.
// With a replacement OpenGL (Dirtworks RTX) MXB-UI leaves the game's sun alone (no write at all).
void sunHackOff(bool off);
bool sunHackIsOff();
void sunSnap(const Sun& s);
Sun sunInitial();
void sunGlideTo(const Sun& s);                               // every frame (render thread)
}
