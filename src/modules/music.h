// Music module: own files and YouTube in the menus (see music.cpp).
#pragma once
#include <string>

namespace music {
void start(const std::string& cfgIni, const std::string& savePath, bool on);
std::string folder();                       // the music folder (UTF-8), served to the page as https://mxbmusic.example/
void setOn(bool on);                        // module switched
void pageReady();
void screen(const char* top);               // first main menu: autostart
void track(bool on);                        // riding: pause (setting)
void gameStart();                           // a real game start (not a reload): Spotify's background player early
void gameExit();                            // fade out, Spotify of before back, Edge players end (blocks ~2 s)
void stop();                                // core stop (also hot reload)
bool takeDirty();                           // the settings page changed (state from Spotify / Edge)
bool audible();                             // the page plays something (the plugin keeps the page awake)
void fromPage(const char* json);            // player state from the page
std::string page();                         // settings page "Music" (JSON)
bool event(const std::string& type, const std::string& id, double v, double dir, bool big, const std::string& text);
}  // namespace music
