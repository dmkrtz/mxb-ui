MXB-UI - The MX Bikes UI total overhaul mod
===========================================

Replaces the complete MX Bikes user interface with HTML/CSS/JS - in the original look, with selectable themes.
Works with the Standalone and the Steam version. Press F9 in the game to switch between MXB-UI and the classic UI.

Note: All graphics, fonts and texts of the standard (original) theme come from MX Bikes (ui.pkz) and are the property of PiBoSo. MXB-UI is an unofficial fan project.

Install
-------
1. Close MX Bikes.
2. Unpack this ZIP anywhere and double-click Install.cmd
   (or in PowerShell:  .\Install-HtmlUi.ps1 -GameDir "D:\Games\MX Bikes"  for a custom folder).
   The installer copies the plugin into <game>\plugins\ - the original game graphics and fonts are included
   (plugins\mxb-ui_data\web\img, property of PiBoSo). Option: .\Install-HtmlUi.ps1 -FromGame converts them again from
   your own ui.pkz (only needed if a game update ever changes the UI graphics).
   Manual install: copy the plugins folder of this ZIP into the game folder.
3. Start MX Bikes.

Themes
------
Choose one in the game: Settings > Menus. Or edit <game>\plugins\mxb-ui_data\htmlui.ini:
  theme=mxbui-original      MXB-UI's own theme (default of a new installation): the original look, rebuilt as a
                            layout that adapts to the window (16:9 like the game, 21:9 uses the room) with texts that
                            fit their fields, plus every improvement and widget (stepped sliders, typeable slider
                            values, nicer scrollbars, settings with a vertical tab list, Scene button, Now playing ...)
  theme=original            original look, pixel-perfect with the game's own graphics
  theme=original-html       original look 1:1, built from HTML/CSS (no state textures)
  theme=mxbui-dark          mxbui-original in dark
Build your own: see plugins\mxb-ui_data\web\themes\README.md

Themes in the game
------------------
Settings > Menus: choose a theme from the table (preview and details below it), Apply - it is saved in
Documents\PiBoSo\MX Bikes\mxb-ui\settings.ini and the interface reloads.
Settings > Plugins: the settings of other plugins that support MXB-UI.

Keyboard and gamepad
--------------------
The whole menu works without a mouse: arrows or d-pad/left stick move the focus, Enter/Space or A presses,
Esc or B goes back, left/right change values, PageUp/PageDown or LB/RB switch tabs, Start = Done/Start.
Key bindings (Settings > Input) work as before - while the game waits for a key, all input goes to the game.

Uninstall
---------
Double-click Uninstall.cmd (removes plugins\mxb_htmlui.dlo and plugins\mxb-ui_data (or the older plugins\htmlui) from all detected installations).

Requirements
------------
Windows 10/11 x64 with the Microsoft Edge WebView2 Runtime (included in Windows 11).
If a game update changes the UI code, the plugin stays passive and the game runs normally with its classic UI.
Log: %LOCALAPPDATA%\MXBikesHtmlUI\htmlui.log

Documentation: https://dmkrtz.github.io/mxb-ui/

For plugin developers
---------------------
sdk\mxbui_plugin_api.h   the interface to put your plugin's settings into Settings > Plugins (header only, C)
sdk\mxbui_example.c      a complete example plugin (all control types, pages, profiles, own INI)
sdk\mxbui_example.dlo    the example, built - copy it to <MX Bikes>\plugins\ to try the Plugins page
Guide: https://dmkrtz.github.io/mxb-ui/plugins.html
