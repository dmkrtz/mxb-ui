# Plugin updates through MXB-UI - a short guide for plugin authors

Applies to MXB-UI 1.2.18 and newer (the unsigned way needs 1.2.18; the signed way works since 1.0.48, the `.update` file since 1.2.18).
Everything here is the **same interface the official plugins use** (MXB TrackTalk, MXB Runtime Fixes, MXB FPV Drone each publish in their
own repository with their own key and are read through `MXBUI_UpdateInfo`); there is no special path for them any more except old
installations (see the end). Full reference: [Plugin API](MXBIKES-HTMLUI-PLUGINS.md#updates-through-mxb-ui-step-by-step), Technical Reference section 15.

## The idea

You publish **your own update description** (a small JSON) and your update ZIP wherever you like. MXB-UI finds your plugin, reads the description,
and offers the update in its one update window. Nothing is hosted by us; MXB-UI never needs a release for your plugin.

## 1. Your own manifest in your own repository (or web space)

Put two files at fixed https addresses - for GitHub, a release called `updates` in your repository:

```
https://github.com/<you>/<repo>/releases/download/updates/myplugin-update.json      (Stable)
https://github.com/<you>/<repo>/releases/download/updates/myplugin-update-preview.json   (optional Preview)
```

`myplugin-update.json`:

```json
{"version":"1.2.1","file":"myplugin-update-1.2.1.zip","sha256":"<64 hex>","size":123456,
 "notes":"Fixed X\nNew Y","restart":false}
```

- `file`: a bare name (the ZIP lies next to the description) or a whole https address.
- `sha256` and `size` are of the ZIP; MXB-UI refuses anything that differs.
- `notes`: one point per line, shown to the player in the game.
- `restart`: `true` if this version needs a game restart. A loaded `.dlo` is always moved aside and used from the next game start; the player is told.
- The description stays at the **same address** for every release; you replace its content.
- The ZIP holds the plugin's files at its top level (`myplugin.dlo`, `myplugin_data\...`). Only the names you list in `files` (below) are ever written.

## 2. Tell MXB-UI where it is: two ways

**a) With code** - export `MXBUI_UpdateInfo` (C/C++, `mxbui_plugin_api.h`):

```c
MXBUI_UPDATE_INFO("{\"id\":\"myplugin\",\"name\":\"My Plugin\",\"version\":\"1.2.0\","
                  "\"stable\":\"https://github.com/me/myrepo/releases/download/updates/myplugin-update.json\","
                  "\"preview\":\"https://github.com/me/myrepo/releases/download/updates/myplugin-update-preview.json\","
                  "\"files\":[\"myplugin.dlo\",\"myplugin_data\"],\"hotFiles\":[\"myplugin_data/core.dll\"]}");
```

Optional export `int MXBUI_UpdateApplied(const char* version)`: 0 = you took the new files over while the game runs, 1 = restart needed.
`hotFiles` lists files you reload yourself (a replaced `.dlo` there asks for no restart).

**b) Without code** - a text file `myplugin.update` (the same JSON as above) **next to `myplugin.dlo`** in the `plugins` folder. Ship it inside your ZIP, listed in `files`, so every update brings the new `version`.
The browser tool **`update-tool.html`** (<https://dmkrtz.github.io/mxb-ui/update-tool.html>) writes the `.update` file and the description for you from your ZIP (SHA-256, size, optional signature); nothing is uploaded.

`id` is `[a-z0-9_-]{1,32}` and must be the id you give `Register`. The ids `mxb-ui`, `tracktalk`, `runtime-fixes`, `fpvdrone` and file names starting with `mxb_htmlui`, `mxb_tracktalk`, `mxb_fixes`, `mxb_fpvdrone` are reserved.

## 3. Signed or unsigned

| | Signed (recommended) | Unsigned |
|---|---|---|
| In your info | `"key":"<128 hex digits>"` (ECDSA P-256 public key) | no `key` |
| Description | signed: `.sig` file next to it, or `"sig"` as its last member (the tool can make it) | plain |
| Trust | the key, pinned on first sight per id (`update_key_<id>` in settings.ini) | the **domain**: the https host seen first for your id is pinned (`update_host_<id>`); another host later = "update source changed - blocked" |
| Player sees | normal | "Not signed: My Plugin (source: example.com)" |
| Limits | - | Stable and Preview must be on **one host**; the SHA-256 still has to match |

Key pair for the signed way: `tools\Sign-PluginUpdate.ps1 -NewKey myplugin.key`, or the browser tool. Keep the private key: losing it means players have to reset the pin by hand. Once an id was signed it is never accepted unsigned again.

## 4. Release routine

1. Build the ZIP (with the new `version` inside your `.update` / compiled info).
2. Compute SHA-256 and size, write/sign the description (`Sign-PluginUpdate.ps1` or `update-tool.html`).
3. Upload ZIP and description (and `.sig`) to the `updates` release. Done - MXB-UI offers it at the next check (every 30 minutes, or "Check now").
4. Preview: the same with the `-preview` description. Players choose Stable or Preview per plugin (Settings > Interface > Updates > Plugin Updates).

## Old installations of the official plugins

TrackTalk up to 1.0.25 and Runtime Fixes up to 1.0.8 export no `MXBUI_UpdateInfo`. For these MXB-UI still has a frozen fallback that reads copies in the MXB-UI release `updates`, so they can reach a version with its own channel. Third-party plugins never use it.
