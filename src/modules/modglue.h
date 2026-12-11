// Glue between the modules taken over from the old UI and MXB-UI's core (implemented in modhost.cpp).
// The old code called its own HTTP server (broadcast to the UI) and overlay (input, curtain, vignette, cursor);
// these are the same names, now backed by MXB-UI: messages go to the page, input comes from the page / pad.
#pragma once
#include <string>

void logf(const char* fmt, ...);

namespace server {
// a message to the page ({"type":"<type>",...} JSON); keep = also for a page that loads later
void broadcast(const std::string& type, const std::string& json, bool keep = false);
inline std::string queryParam(const std::string& q, const std::string& key) {
    size_t p = 0;
    while (p <= q.size()) {
        size_t e = q.find('&', p); if (e == std::string::npos) e = q.size();
        size_t eq = q.find('=', p);
        if (eq != std::string::npos && eq < e && q.compare(p, eq - p, key) == 0) return q.substr(eq + 1, e - eq - 1);
        p = e + 1;
    }
    return "";
}
}  // namespace server

namespace overlay {
void setVignette(float strength, float r, float g, float b);   // page draws it (radial darkening)
void setCurtain(bool on);                                      // page draws it (black until the 3D menu is ready)
bool curtainOn();
void setCursorHidden(bool v);
bool visible();                                                // the HTML layer is shown
unsigned lastUserInput();                                      // GetTickCount() of the last key / click / move / pad
unsigned lastGameDrag();                                       // GetTickCount() of the last drag on the 3D view
void padMoved();                                               // MXB-UI: the right stick moved the camera (counts as a drag)
}  // namespace overlay
