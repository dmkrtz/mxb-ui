# Translating MXB-UI

MXB-UI is a plugin for the motocross game **MX Bikes**: it rebuilds the game's menus and adds its own pages (settings,
server browser, player view, chat, music, updates, a welcome dialog) and the settings pages of the plugins MXB TrackTalk
(proximity voice chat) and MXB Runtime Fixes (faster loading, crash fixes). Its own texts are written in English in the
code; `web/i18n.js` shows them in the player's language using `web/lang/<code>.json`.

## The files

- `tools/i18n/catalog.json` - every English text (key) with where it is used (value: file:line - look there when the
  meaning is unclear).
- `tools/i18n/todo-<code>.json` - the texts a language still needs: `{ "English": "" }`.
- Your result: `tools/i18n/tr-<code>.json` - the same keys, each with its translation: `{ "English": "translation" }`.
  Valid JSON, UTF-8, every key of the todo file exactly as it is (same spaces, same punctuation).
- `node tools/i18n.js merge <code> tools/i18n/tr-<code>.json` puts it into `web/lang/<code>.json`.

## Rules

1. **Placeholders stay**: `{0}`, `{1}` ... are filled in at runtime (a version, a name, a number, another text). Every
   placeholder of the key must be in the translation exactly once; the order may change.
2. **Spaces and punctuation at the start and end stay** (`" in range"`, `"Layout: "`, `" - "`): these texts are pieces put
   together with others.
3. **Short.** These are button labels, menu items and one-line hints in a game; space is tight. Aim for the length of the
   English text; never much longer. Use the short, common words of game menus in that language.
4. **Names stay as they are**: MXB-UI, MX Bikes, MXB TrackTalk, TrackTalk, MXB Runtime Fixes, MXBMRP3, mxbfix, PiBoSo,
   Steam, YouTube, Spotify, Discord, GitHub, WebView2, MinHook, Windows, Xbox, PlayStation, PS4, PS5, mxb-mods.com,
   servers.mxb-mods.com, Kenney, SVG Repo, file and folder names, key names (F8, F9, Esc, Enter, Tab, Ctrl, Alt, Shift,
   PageUp, PgUp, Space, ...), controller buttons (A, B, X, Y, LB, RB, LT, RT, View, Menu), version numbers.
5. **Game words**: "Settings" is the game's settings menu; "Interface" is MXB-UI's tab in it (translate it as the word for
   a user interface, like German "Oberfläche"); "Plugins" stays "Plugins" unless the language has a common word. A path
   like "Settings > Interface" uses the same words as those tabs. Motocross words (moto, holeshot, whip, scrub, gate, pits,
   lap, rider, bike, track, server) - use what riders of that language say in menus; keep English where they do.
6. **Not text?** If a key is clearly not something a player reads (code, a CSS class, an identifier, a file path), copy it
   unchanged.
7. Address the player the way games in that language usually do (German: "du"-form is fine but stay neutral where you
   can; French: "vous"; Spanish: informal "tú" is common in games).
8. Use the language's proper letters (ä, ö, ü, ß, é, è, ç, ñ, ł, ś, ż, č, ř, ő, ű, ă, ș, ț, æ, ø, å, õ, ā, ē, ī, ū,
   ė, į, ų, Cyrillic, Greek ...) - the font falls back where the game font has no glyph.

Also translate these interface ids (they are in `web/lang/en.json`) and add them to the result with the same id keys:
`htmlui.tab_interface` ("Interface"), `htmlui.tab_plugins` ("Plugins"), `htmlui.mainmenu` ("Main menu"),
`htmlui.view` ("View"), `htmlui.classic` ("Classic UI"), `htmlui.search` ("Search ..."), `htmlui.corruptpaints`
("Corrupted paints"), `htmlui.sub.id_testing` ("Free riding on a track"), `htmlui.sub.id_multiplayer` ("Online races and
own server"), `htmlui.sub.id_viewreplays` ("Watch recordings"), `htmlui.sub.id_bestlaps` ("Your fastest laps"),
`htmlui.sub.id_profiles` ("Rider profile"), `htmlui.sub.id_bike` ("Bike and gear"), `htmlui.sub.id_settings`
("Graphics, controls, sound"), `htmlui.pad_cancel_binding` ("Controller: Xbox button = cancel").

Plugin authors: the same file format (`lang/<code>.json`, English text = key, `{0}` placeholders) is how every other plugin brings
its translations to MXB-UI - see `documentation/MXBIKES-HTMLUI-PLUGINS.md`, section "Translations". Texts of theme options
(`label`, `group`, choice labels in a theme's `theme.json`) are translated through the same packs.
