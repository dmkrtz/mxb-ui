// Spotify (taken over 1:1 from the old UI, see spotify.cpp).
#pragma once
#include <string>

namespace spotify {
void init(const std::string& configIni, int port, const std::string& key);
std::string redirectUri();
void setClientId(const std::string& id);
bool configured();   // a client id is set (the player chose to use Spotify): only then the local helper server runs
bool login();
// signedIn: true only when this answer completed a sign-in MXB-UI started (the caller acts on nothing else)
std::string callback(const std::string& code, const std::string& state, const std::string& error, bool* signedIn = nullptr);
void logout();
int api(const std::string& method, const std::string& path, const std::string& body, std::string& out);
bool rememberPlayback();
void restorePlayback();
void forgetPlayback();
bool activeIsOurs();
void setWebDevice(const std::string& id, const std::string& error);
std::string accessToken();
bool startWebPlayer();
void stopWebPlayer();
bool webPlayerRunning();
bool setVolume(int percent);   // volume of the "MX Bikes" web player (device named explicitly)
bool resume();   // continues playback on the "MX Bikes" web player (device named explicitly, transfer as fallback)
std::string statusJson();
bool play(const std::string& uriOrLink, bool shuffle, const std::string& deviceName, bool background, std::string& err,
          const std::string& startTrack);
}  // namespace spotify
