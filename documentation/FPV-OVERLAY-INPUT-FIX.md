# FPV/F8 overlay mouse ownership — next Preview candidate

Based on Preview 1.2.22 (`preview-v1.2.22`, daff963). The FPV Drone Alpha 7.1 report describes changing Corner Swing-Out in F8 also pressing native frame-forward/back controls. `ModMouseOnUi` previously returned only `g_active && g_htmlHover`: a floating plugin window has `g_active == false`, so it consumed window messages while the game's DirectInput reader could still receive the same click.

The fix shares gesture ownership between the window-message path and the DirectInput filter. It hit-tests the floating window/HUD regions at hardware polling time too. An HTML press remains HTML across the panel edge and UI close/focus/capture changes until release; a game drag started outside stays native. Buffered events consumed by HTML are filtered by their timestamp even after the panel closes. PEEK reads drain discarded prefixes so old UI clicks cannot starve the next native read. Existing gamepad and keyboard routing is untouched.

`src/mouse_ownership.h` is platform-independent and contains the production ownership/event-compaction logic. `test/mouse_ownership_test.cpp` exercises repeated slider clicks, hardware polling before DOWN, both drag directions, multi-button releases, close/focus quarantine, timestamp wrap and current/legacy buffered-event layouts. `test/dimouse_mouse_test.cpp` also calls the actual Windows DirectInput hook against an in-memory device queue: immediate state, PEEK/non-PEEK, queue progress, native payload preservation, count-only queries and the legacy event size. It does not install any hook. Both Windows executables passed under Wine; `build.ps1` compiles/runs both before building the plugin. The DirectInput event timestamp uses the same clock as GetTickCount: https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416611(v=vs.85) .

Manual acceptance in MX Bikes is still required:

- Open F8 during live spectating and ride/replay states. Change Swing-Out through mouse arrows, slider drag and wheel. No native step, camera change, orbit or zoom should occur.
- Repeat with the game interface hidden. Exercise plugin HUD cards as well.
- Start a native drag outside, cross the window and release; then start a slider drag inside and cross outside. Each gesture must keep its original owner.
- Close F8, Alt+Tab or change capture while pressed, release, then click the native view. No delayed UI click or stuck button.
- Test two buttons, rapid clicks, all supported mouse buttons, and the player's actual mouse/software/input stack.
- Check normal menus, bike preview camera, native replay controls outside the window, chat and controller routing.

This change does not alter FPV Follow/Watch/Free physics or presets. It does not establish that the abrupt Follow close-up at ~5.5 seconds has the same cause. Request the original FPV log/settings and installed MXB-UI build, or reproduce with both projections and requested zoom recorded. Do not mark the Follow camera fault fixed from this input fix alone.

The fix is assigned to Preview 1.2.23. The official in-game Preview channel requires the signed update manifest produced with the existing Windows-bound signing key; building a ZIP alone does not publish an in-game update. Stable and sibling-plugin channels are outside this release.
