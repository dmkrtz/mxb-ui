MXB-UI - The MX Bikes UI total overhaul mod
===========================================

Replaces the complete MX Bikes menu interface with HTML/CSS/JS - in the original look, with selectable themes, for the
Standalone and the Steam version. Press F9 in the game to switch between MXB-UI and the classic UI.
Comes with two more plugins: MXB TrackTalk (proximity voice chat, off until you switch it on) and MXB Runtime Fixes (faster
loading, crash fixes). Each can be removed on its own: delete its .dlo (and data folder) from the game's plugins folder.

Note: The game's own graphics, fonts and texts are the property of PiBoSo; they are NOT in this download - MXB-UI makes the ones it
needs from YOUR copy of the game (ui.pkz) at the first start. MXB-UI is an unofficial fan project.

Install
-------
1. Close MX Bikes.
2. Unpack this ZIP anywhere and double-click Install.cmd. It copies the "plugins" folder into the game folder (Standalone and Steam,
   found automatically; for another folder:  .\Install-HtmlUi.ps1 -GameDir "D:\Games\MX Bikes").
   A game in C:\Program Files needs administrator rights for the copy - Windows asks. Only this installer asks; the plugins never do.
   Or by hand: copy the "plugins" folder of this ZIP into the game folder (next to mxbikes.exe), allow replacing files.
3. Start MX Bikes. A first-start window asks a few things (theme, language, update channel and whether to use Online Services - nothing
   is sent online before you have chosen).

Uninstall
---------
Double-click Uninstall.cmd: it removes the three plugins and their data folders from the game folder and MXB-UI's caches in
%LOCALAPPDATA% (logs, browser profiles, installed updates). Your settings stay in Documents\PiBoSo\MX Bikes\mxb-ui and \tracktalk;
"Uninstall.cmd -RemoveSettings" deletes them as well. Your own music and downloads folders are never touched.
Without the script: delete plugins\mxb_htmlui.dlo, mxb_htmlui_data, mxb_tracktalk.dlo, mxb_tracktalk_data, mxb_fixes.dlo and mxb_fixes
from the game's plugins folder.

What it does and why - every connection, file, change to the game and the switch for each:
https://dmkrtz.github.io/mxb-ui/safety.html  (in the repository: documentation/MXBIKES-HTMLUI-SAFETY.md).
The source is public: https://github.com/dmkrtz/mxb-ui

Themes
------
Settings > Interface: choose a theme from the table, Apply. Themes: mxbui-original (default; the original look as an adaptive layout),
mxbui-dark, original (pixel-perfect with the game's graphics), original-html (1:1 from HTML/CSS).
Build your own: plugins\mxb_htmlui_data\web\themes\README.md, or the browser editor on the website.

Keyboard and gamepad
--------------------
The whole menu works without a mouse: arrows or d-pad/left stick move the focus, Enter/Space or A presses,
Esc or B goes back, left/right change values, PageUp/PageDown or LB/RB switch tabs, Start = Done/Start.
Key bindings (Settings > Input) work as before - while the game waits for a key, all input goes to the game.

Requirements
------------
Windows 10 (1903 or newer) / 11 x64 with the Microsoft Edge WebView2 Runtime (included in Windows 11).
If a game update changes the UI code, the plugin stays passive and the game runs normally with its classic UI.
Log: %LOCALAPPDATA%\MXBikesHtmlUI\htmlui.log

Documentation: https://dmkrtz.github.io/mxb-ui/
