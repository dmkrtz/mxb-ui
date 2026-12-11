// YouTube on youtube.com in a hidden Edge (taken over from the old UI, see ytedge.cpp).
#pragma once
#include <string>

namespace ytedge {
void init(const std::string& dataDir);
bool running();
bool active();
bool play(const std::string& url, int volume, bool loop, bool shuffle);
void cmd(const std::string& c, int v);
std::string stateJson();
bool login();
bool loginDone();
void logout();
void stop();
std::string title(const std::string& url);
}  // namespace ytedge
