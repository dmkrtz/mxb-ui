// MXB-UI version (x.y.z). Build-Package and the update description read it from here.
#pragma once
#define MXBUI_VERSION "1.2.31"
// Loader version: raised only when mxb_htmlui.dlo itself changes (it cannot update itself in Program Files);
// an update that needs a newer loader says so in update.json ("min_loader") and is then offered as a full download.
#define MXBUI_LOADER_VERSION 10   // (10: detach the logger before core shutdown; 9: the window rectangle in GetWindowState; 8: the plugin API 5 - SetMenuButton; 7: the plugin API 4 - window, input capture, settings key; 6: the interface switch of the plugin API, version 3; 5: the data folder mxb_htmlui_data, mxb-ui_data as fallback)
// the oldest loader this core still runs with (update.json "min_loader"): loader 4 works - the update brings loader 5 along
// (plugins\mxb_htmlui.dlo, copied by the core - src\update.h InstallOwnPlugins)
#define MXBUI_MIN_LOADER 4
