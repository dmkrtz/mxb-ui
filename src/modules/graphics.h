#pragma once
#include <string>
#include <functional>
namespace graphics {
void init(const std::string& ini);
std::string settings(const std::string& query);
void observe(); // a full-size perspective draw on the GL thread
void finish();  // before native 2D UI replaces the perspective projection
void beforeImmediate();
void menu(bool value);
void cinematic(bool value);
void focusPoint(float x,float y,float z);
void pluginFocus(bool on,float x,float y,float z); // a plugin (API 5) wants the depth of field on this point, whatever the switches say
bool pluginFocused();
void subject(int group); // 1 bike, 2 whole rider, 3 rider detail
bool needsSubjectMask();
void objectDraw(int group,const std::function<void()>& draw);
void endFrame();
void nativeUi(bool value);   // the game draws its own (classic) menu: no effects in the menus
void release();
}
