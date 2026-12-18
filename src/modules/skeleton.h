#pragma once
#include <string>
#include <vector>

// Reads the rider's skeleton (riderRIG_* bones) and the bike's scene nodes
// (steer, Fork upper, ...) straight from the game's memory. Both are arrays
// of 1016-byte nodes: name at the start, the node's final 4x4 matrix (row
// major, position in the last column) at +256, in the bike's model space.
// Positions are returned in the plugin's reference frame (x along the bike,
// y up, z to the side): (model z, model y, model x).
namespace skeleton {
struct Point { std::string name; float p[3]; };
// Finds the arrays (first call: a scan of the process memory, ~1 s; runs in
// the background, false until done). Re-finds them when they moved.
bool read(std::vector<Point>& bones, std::vector<Point>& bikeNodes);
void rescan();   // e.g. after the rider / bike changed
// The bike's named nodes (debug view only): searched on first request, slowly
// in the background so the game keeps its frame rate.
void wantBikeNodes();
bool ready();    // bones known
// Shrinks every rider bone to size 0 (keeps its position): the game then draws
// no rider (nor its shadow). Call each frame after the game's update, before
// it draws (the game recomputes the bones every frame).
void collapseRider();
// Where to remember the way to the bones (a pointer path from mxbikes.exe).
void setConfig(const std::string& iniPath);
// Native rig injection: before the game's own weighted skinning and attachment
// update. Targets use native model coordinates; no replacement mesh weights.
bool installNativeAnimation();
bool nativeAnimationReady();
bool nativePoseActive();
bool nativeMasterPosed();   // the live rider's rig has been posed by us (the mounted models - helmet, boots, protector - follow it only from then on)
bool readStandingPose(std::vector<Point>& bones); // unmodified master pose, even while the rider is parked offscreen
unsigned long long nativePoseUpdates();
unsigned long long nativeMountUpdates();
bool ownsBoneArray(const void* nodes, int count);
void setBonePose(int count, const char* const* names, const float* oldPose, const float* newPose,
                 int segments, const int* pairs, float yawRadians);
void clearBonePose();
void stopNativeAnimation();
}
