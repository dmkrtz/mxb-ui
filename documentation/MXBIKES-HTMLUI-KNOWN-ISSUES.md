# Known issues and untested setups

*What we know does not work yet, and the setups nobody has tested - with what you can do. MXB-UI 1.1.0 was tested on three PCs (1.1.1 to 1.1.3 again on the server PC): a desktop with an NVIDIA RTX 5070 (3440 x 1440, 21:9), a Surface laptop (Windows on ARM, Qualcomm graphics, 3:2) and a server PC (1920 x 1080). Everything below is outside that.*

If something here happens to you, a report helps a lot: **Alt+Shift+F** in the game (the report window - it anonymises the log before sending), or an issue on <https://github.com/dmkrtz/mxb-ui/issues> with the file `%LOCALAPPDATA%\MXBikesHtmlUI\htmlui.log`.

## Untested setups

| Setup | What could happen | What to do |
|---|---|---|
| **Intel graphics, and AMD graphics other than an integrated Radeon 760M** on Windows on x64 | MXB-UI draws its menus into the game's picture on the graphics card (a driver feature called WGL_NV_DX_interop2). For 1.1.1 to 1.1.3 it was tested on an AMD Radeon 760M (integrated, windowed and exclusive full screen); Intel and other AMD cards were never tried: the menus could stay invisible or black. If the driver reports the failure, MXB-UI switches to the way through memory by itself. | If you see no menus: open `Documents\PiBoSo\MX Bikes\mxb-ui\htmlui.ini` and add `in_frame_gpu=0` in the section `[htmlui]` (always through memory; start the game again). If that does not help: `in_frame=0` (the older way: a window over the game - works in windowed and borderless mode, not in exclusive full screen). **F9** brings back the game's own menus at any time. |
| **Two graphics cards** (laptops with integrated + dedicated graphics) | The picture has to be made on the card that runs the game; a wrong pick is the same as above. | As above (`in_frame_gpu=0`). |
| **Windows 10** | Not tested at all. WebView2 and the screen capture MXB-UI uses exist there; we expect it to work. | Report if it does not. |
| **Older or newer game builds** than beta21g (Steam and standalone) | MXB-UI and MXB Runtime Fixes look for their places in the game by exact byte patterns. On a different build they **stay passive** - the game runs normally, without MXB-UI's menus or without the fixes. | Wait for an update of MXB-UI / Runtime Fixes for that build. |
| **Missing or very old Microsoft Edge WebView2 Runtime** | MXB-UI needs it to draw anything. Windows 11 has it built in; on some cleaned-up Windows installations it was removed. | Install it from Microsoft (search "WebView2 Runtime download"). The game's own menus stay usable meanwhile. |
| **Other plugins** that change the same functions (e.g. drawing hooks) | Only MXBMRP3 was tested next to MXB-UI. Two plugins hooking the same function usually work, but a conflict is possible. | Remove the other plugin to check; report the combination. |

## Known limitations

- **MXB TrackTalk goes through a relay** (since 1.0.28, Cloudflare Realtime TURN, mxb-mods.com's own relay offered as a second route), so riders behind strict networks - some mobile routers, company or university networks, "symmetric NAT" - can hear each other. The relay's allowance is limited: if the voice service offers no relay, a rider who has "Direct connections" off cannot connect (the log says so); with "Direct connections" on a direct link is tried as well. TrackTalk 1.0.27 and older connected the riders only directly (peer to peer) and could fail behind such networks - update TrackTalk in MXB-UI's update window.
- **Antivirus heuristics**: on VirusTotal one of 73 engines flags each setup, two flagged the 1.1.0 core DLL (the 1.1.3 core: one, Microsoft's machine-learning verdict; the 1.2.0 core: two, Skyhigh and Microsoft; the 1.2.4 core: one, Skyhigh) and one MXB Runtime Fixes (none in the 1.2.4 lookup; heuristic and machine-learning verdicts, Microsoft's cloud model among them) - no known-malware signature; MXB-UI writes the game graphics from your own files and hooks the game. A security program on your PC could react the same way: if Windows Security holds `mxbui_core.dll` back, the menus stay the game's own - in Windows Security > Protection history you can see it and allow it. The reason and the results are in [Privacy & Safety](safety.html).
- **Windows SmartScreen** may say "unknown publisher" for the installer: the files are not code-signed (More info > Run anyway, or use the ZIP).
- **Online Services on a server in your own network** (LAN) may show "waiting for a multiplayer server": the service knows servers by their public address. On servers on the internet this does not happen.
- **Display ratios other than 16:9 and 21:9** (3:2, 16:10, 4:3): the fluid themes adapt, but a few pages were only checked in 16:9 and may leave gaps or place a button oddly.
- **Replay at 21:9 and wider**: the replay page was checked in the game at 16:9 and 5:4; at 21:9 only in the browser test (the test PC cannot make a wider window).
- **Exclusive full screen on a second monitor** and **HDR** were not tested.
- **The game is a small window in a corner of the screen** (the menus too, or from the track on): the game's window mode "borderless" (Settings > Graphics, the entry after "Fullscreen") with a resolution **smaller than the monitor** makes the game window exactly that size at the top left of the desktop - it does not stretch (tested on the game without MXB-UI: the same 1280 x 720 window on a 1920 x 1080 monitor). Exclusive fullscreen changes the display mode instead. Set the resolution to the monitor's own, or use exclusive fullscreen; with MXB-UI the log (`glcap: window rect ...`) shows the window, the screen mode and the game's viewport.
- **Two rare game pages keep the game's own look**: the password prompt and the error page the game shows over a running session (`background/password`, `background/errorpage`) - they are not taken over yet because they were not tested. Add them to `pages` in `htmlui.ini` to try them; F9 switches back.
- **"Keep resolution?" after Done in Settings** comes from the game itself (also in its classic interface) whenever the window size is not one of the resolutions in its Graphics list - e.g. a window you resized by hand. With a listed resolution and nothing changed it did not come in our test.

## Where things stand

The full list of changes is in the [Changelog](changelog.html); what MXB-UI does on your PC - connections, files, changes to the game - is in [Privacy & Safety](safety.html); unusual behaviours and why they are so in [Why things are the way they are](facts.html).
