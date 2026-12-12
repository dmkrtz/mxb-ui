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
void stop();
std::string title(const std::string& url);
// YouTube's / Google's ad and tracking addresses (wildcards *): never loaded - by MXB-UI's WebView (htmlui.cpp, the embedded
// player) and by the private Edge (Network.setBlockedURLs). The player itself, its videos and thumbnails stay.
inline const char* const kBlockedUrls[] = {
    "*://*.doubleclick.net/*", "*://*.googlesyndication.com/*", "*://*.googleadservices.com/*", "*://*.google-analytics.com/*",
    "*://*.googletagmanager.com/*", "*://www.google.com/pagead/*", "*://play.google.com/log*",
    "*://*.youtube.com/api/stats/ads*", "*://*.youtube.com/pagead/*", "*://*.youtube.com/ptracking*", "*://*.youtube.com/get_midroll_info*",
    "*://*.youtube.com/youtubei/v1/log_event*", "*://*.youtube.com/youtubei/v1/player/ad_break*",
    "*://*.youtube-nocookie.com/api/stats/ads*", "*://*.youtube-nocookie.com/pagead/*", "*://*.youtube-nocookie.com/ptracking*",
    "*://*.youtube-nocookie.com/youtubei/v1/log_event*", "*://*.youtube-nocookie.com/youtubei/v1/player/ad_break*",
};
}  // namespace ytedge
