// Small HTTP server on 127.0.0.1 for Spotify's sign-in and the hidden player page (see musicsrv.cpp).
#pragma once
#include <functional>
#include <string>

namespace musicsrv {
struct Request { std::string path; std::function<std::string(const char*)> param; };
// true: answered (content type and body set)
using Handler = std::function<bool(const Request&, std::string& type, std::string& body)>;
bool start(int port, Handler h);
void stop();
std::string key();   // the player page's key
}  // namespace musicsrv
