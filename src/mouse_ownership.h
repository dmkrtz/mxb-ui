#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstddef>

// One owner for an entire mouse gesture. Shared by window messages and the
// DirectInput filter; no HWND/WebView or game dependencies, and no public ABI.
namespace mouseui {
class Ownership {
    enum { idle, html, game };
    std::atomic<int> owner{idle}, released{idle};
    // Bit 32 marks a valid cutoff (GetTickCount can legitimately be zero).
    std::atomic<std::uint64_t> cutoff{0};
public:
    void consumed(std::uint32_t now) { cutoff.store((std::uint64_t(1)<<32)|now); }
    bool oldEvent(std::uint32_t stamp) const {
        const auto c=cutoff.load();
        return (c>>32)!=0 && std::int32_t(stamp-std::uint32_t(c))<=0;
    }
    // Route the release to the owner of the press, then end the gesture.
    bool message(bool overHtml, bool down, bool up, unsigned buttons, std::uint32_t now) {
        int o=owner.load();
        if(down) {
            released.store(idle);
            if(o==idle) { o=overHtml?html:game; owner.store(o); }
        }
        // A hardware poll can observe release before queued WM_*UP arrives.
        // Preserve the press owner for that final window message as well.
        if(up && released.load()!=idle) o=released.load();
        const bool toGame=o==game || (o==idle && !overHtml);
        if(!toGame) consumed(now);
        if(up && !buttons) { owner.store(idle); released.store(idle); }
        return toGame;
    }
    // Called at the hardware read too: fresh hit testing avoids waiting for a
    // queued WM_MOUSEMOVE. A native drag crossing the panel remains native.
    bool blocked(bool overHtml, unsigned physicalButtons, std::uint32_t now) {
        int o=owner.load();
        if(o!=idle && !physicalButtons) {
            if(o==html) consumed(now);
            released.store(o); owner.store(idle); o=idle;
        }
        if(o==idle && physicalButtons) {
            o=overHtml?html:game; owner.store(o);
        }
        const bool result=o==html || (o==idle && overHtml);
        if(result) consumed(now);
        return result;
    }
    void cancel(std::uint32_t now) {
        // A held HTML click must not become a game click when F8 closes or
        // capture/focus changes. Hardware neutrality ends this quarantine.
        if(owner.load()==html) consumed(now); else owner.store(idle);
    }
    bool gameDrag() const { return owner.load()==game; }
};
struct Filtered { unsigned count=0, prefix=0; };
inline Filtered filterEvents(void* data, unsigned count, std::size_t stride, std::size_t timeOffset, const Ownership& gate) {
    Filtered result;
    for(unsigned i=0;i<count;i++) {
        char* event=static_cast<char*>(data)+i*stride;
        std::uint32_t stamp;std::memcpy(&stamp,event+timeOffset,sizeof stamp);
        if(gate.oldEvent(stamp)) { if(result.prefix==i) ++result.prefix; continue; }
        if(result.count!=i) std::memmove(static_cast<char*>(data)+result.count*stride,event,stride);
        ++result.count;
    }
    return result;
}
inline Ownership ownership;
}
