#include "../src/mouse_ownership.h"
#include <iostream>
#include <stdexcept>
#define CHECK(x) do{if(!(x))throw std::runtime_error("failed line "+std::to_string(__LINE__)+": " #x);}while(0)
int main(){
    // F8 overlay: the game polls hardware before the window receives DOWN.
    {mouseui::Ownership m;CHECK(!m.oldEvent(0));CHECK(m.blocked(true,1,100));CHECK(!m.message(true,true,false,1,101));
     CHECK(m.blocked(false,1,102));CHECK(!m.message(false,false,false,1,103)); // slider dragged out of the panel
     CHECK(!m.message(false,false,true,0,104));CHECK(!m.blocked(false,0,105));
     CHECK(m.oldEvent(100)&&m.oldEvent(104));CHECK(!m.oldEvent(106)); // buffered UI click cannot leak after release
     CHECK(m.message(false,true,false,1,106));CHECK(!m.blocked(true,1,107)); // next native drag crosses F8
     CHECK(m.message(true,false,true,0,108));CHECK(m.blocked(true,0,109));}
    // Repeated increment/decrement clicks: each belongs to HTML, not native replay buttons.
    {mouseui::Ownership m;for(unsigned i=0;i<100;i++){unsigned t=1000+i*10;CHECK(!m.message(true,true,false,1,t));CHECK(m.blocked(true,1,t+1));CHECK(!m.message(true,false,true,0,t+2));CHECK(m.blocked(true,0,t+3));CHECK(m.oldEvent(t+1));}}
    // Close F8 / lose capture / Alt+Tab while a slider is pressed: quarantine until neutral.
    {mouseui::Ownership m;CHECK(!m.message(true,true,false,1,200));m.cancel(201);CHECK(m.blocked(false,1,202));m.cancel(203);
     CHECK(m.blocked(false,1,204));CHECK(!m.blocked(false,0,205));CHECK(m.oldEvent(204));CHECK(!m.oldEvent(206));
     CHECK(m.message(false,true,false,1,206));CHECK(!m.blocked(false,1,207));}
    // A native press begins outside F8, then passes over a slider. No partial gesture steals it.
    {mouseui::Ownership m;CHECK(!m.blocked(false,1,300));CHECK(m.message(false,true,false,1,301));CHECK(m.gameDrag());
     CHECK(m.message(true,false,false,1,302));CHECK(!m.blocked(true,1,303));CHECK(m.message(true,false,true,0,304));CHECK(!m.gameDrag());CHECK(m.blocked(true,0,305));}
    // Chord: releasing one mouse button must not release the second button's UI ownership.
    {mouseui::Ownership m;CHECK(!m.message(true,true,false,1,400));CHECK(!m.message(false,true,false,3,401));
     CHECK(!m.message(false,false,true,2,402));CHECK(m.blocked(false,2,403));CHECK(!m.message(false,false,true,0,404));CHECK(!m.blocked(false,0,405));}
    // Hardware sees release first, before Windows dispatches the queued UP.
    {mouseui::Ownership m;CHECK(!m.message(true,true,false,1,450));CHECK(!m.blocked(false,0,451));
     CHECK(!m.message(false,false,true,0,452));CHECK(m.message(false,true,false,1,453));CHECK(m.message(false,false,true,0,454));}
    {mouseui::Ownership m;CHECK(m.message(false,true,false,1,460));CHECK(m.blocked(true,0,461));
     CHECK(m.message(true,false,true,0,462));CHECK(!m.message(true,true,false,1,463));}
    // Wheel/hover without a press, clean-interface panel, and no UI: same gate.
    {mouseui::Ownership m;CHECK(!m.message(true,false,false,0,500));CHECK(m.blocked(true,0,501));CHECK(!m.blocked(false,0,502));CHECK(m.message(false,false,false,0,503));}
    // Buffered timestamps wrap with GetTickCount. Events after the UI release remain usable.
    {mouseui::Ownership m;m.consumed(0xfffffff0u);CHECK(m.oldEvent(0xffffffe0u));CHECK(!m.oldEvent(5));m.consumed(6);CHECK(m.oldEvent(0xfffffff0u));CHECK(!m.oldEvent(7));}
    // Actual production event compaction: drop an old UI prefix, keep native
    // event payloads/order, and identify exactly what a PEEK must drain.
    {struct Event{std::uint32_t ofs,data,time,sequence;std::uint64_t app;};
     mouseui::Ownership m;m.consumed(100);
     Event events[]={{1,11,90,1,1001},{2,22,100,2,1002},{3,33,101,3,1003},{4,44,102,4,1004}};
     auto f=mouseui::filterEvents(events,4,sizeof(Event),offsetof(Event,time),m);
     CHECK(f.count==2&&f.prefix==2);CHECK(events[0].data==33&&events[0].app==1003&&events[1].sequence==4);
     Event allOld[]={{1,11,90,1,1001},{2,22,100,2,1002}};
     auto all=mouseui::filterEvents(allOld,2,sizeof(Event),offsetof(Event,time),m);CHECK(all.count==0&&all.prefix==2);
     auto again=mouseui::filterEvents(events,2,sizeof(Event),offsetof(Event,time),m);CHECK(again.count==2&&again.prefix==0);}
    // Older DirectInput event layout (16 bytes), not sizeof(DIDEVICEOBJECTDATA).
    {std::uint32_t oldLayout[]={0,11,90,1,0,22,101,2};mouseui::Ownership m;m.consumed(100);
     auto f=mouseui::filterEvents(oldLayout,2,16,8,m);CHECK(f.count==1&&f.prefix==1&&oldLayout[1]==22&&oldLayout[3]==2);}
    std::cout<<"PASS mouse ownership: overlay clicks, 100 slider steps, both drag directions, multi-button release, close/focus quarantine, buffered-event cutoff, timestamp wrap\n";
}
