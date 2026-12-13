// Spotify (taken over 1:1 from the old UI, see spotify.cpp).
#pragma once
#include <string>

namespace spotify {
void init(const std::string& configIni, int port, const std::string& key);
std::string redirectUri();
bool ownClientId();   // the player uses a Spotify app of his own (else MXB-UI's)
void setClientId(const std::string& id);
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
std::string statusJson();
bool play(const std::string& uriOrLink, bool shuffle, const std::string& deviceName, bool background, std::string& err,
          const std::string& startTrack);
}  // namespace spotify
