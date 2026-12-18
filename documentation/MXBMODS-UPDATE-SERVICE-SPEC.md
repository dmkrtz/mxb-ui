# MXB-Mods update service - specification (draft, 2026-12-18; status updated 2026-12-18)

**Status (what exists today).** Only the first two ways exist in MXB-UI: (1) own key + own https address (`MXBUI_UpdateInfo` or a `<plugin>.update` file, signature as `.sig` file or `"sig"` member), (2) unsigned, trusted by the pinned https host (MXB-UI 1.2.18+), with the browser tool `update-tool.html`. All four official plugins use way 1 with their own repository and key; MXB-UI keeps only a frozen fallback for TrackTalk <= 1.0.25 and Runtime Fixes <= 1.0.8. Author guide: `PLUGIN-UPDATES-FOR-AUTHORS.md`. **This service (way 3: `mods` source, service key list, `key_id`, `yanked`, source pinning) is NOT built** - neither on mxb-mods.com nor in MXB-UI; sections 1-6 below are the plan, not the current behaviour.

Goal: a plugin author who has no GitHub, no signing key and no server of their own can still deliver updates through
MXB-UI's update window. They upload (or link) their ZIP on mxb-mods.com; mxb-mods.com checks it, **signs** the update description
with **its own** key and serves it. MXB-UI trusts that one key. The existing way (own key, own https address) stays for
authors who host themselves; see "Updates through MXB-UI" in `MXBIKES-HTMLUI-PLUGINS.md`.

Two sides: **A. mxb-mods.com** (API, upload, signing - built in its own session) and **B. MXB-UI** (reads it - this repository).

## 1. What the plugin says

`MXBUI_UPDATE_INFO` gets a second form. A plugin gives **either** `stable`/`preview`/`key` (own source, as today) **or** `mods`:

```
MXBUI_UPDATE_INFO("{\"id\":\"mycoolplugin\",\"name\":\"My Cool Plugin\",\"version\":\"1.2.0\","
                  "\"mods\":\"mycoolplugin\",\"files\":[\"mycool.dlo\",\"mycool_data\"]}");
```

- `mods` = the plugin's slug on mxb-mods.com (`[a-z0-9_-]{1,32}`). No address, no key: MXB-UI knows the service address and its key.
- Preview channel: always offered when the service has a preview version for the slug (nothing to declare).
- `id` and `mods` should be equal; the service binds the slug to the plugin `id` (see 3).

## 2. Read API (public, no login, GET, https only)

Base: `https://mxb-mods.com/api/v1/plugin-updates/<slug>/`

| File | Content |
|---|---|
| `stable.json` / `stable.json.sig` | the Stable description and its signature |
| `preview.json` / `preview.json.sig` | the Preview description (404 if none) |

- Description = the same JSON MXB-UI reads today (`version`, `file`, `sha256`, `core_sha256`, `size`, `min_loader`, `date`, `notes`,
  `restart`) with these additions:
  - `file` is the file name; the ZIP itself lies at `.../<slug>/files/<file>` **on mxb-mods.com** (always mirrored there, also
    when the author gave an external link - the hash in the description is of the mirrored bytes, so it can never change afterwards).
  - `key_id` (string): which service key signed it (for rotation, see 5).
  - `yanked` (array of version strings, optional): versions that must not stay installed or be offered (see 6).
- `.sig` = base64 of the 64-byte r|s ECDSA P-256 / SHA-256 signature over the exact bytes of the `.json` (as now).
- `Cache-Control: max-age=300`, `ETag`; MXB-UI checks at most as often as it does today.
- 404 for an unknown slug; MXB-UI then shows the plugin as "no update source".

## 3. Author side (login on mxb-mods.com)

1. **Claim a slug.** The first claim binds `slug` <-> plugin `id` <-> account. The id is `[a-z0-9_-]{1,32}` like in the plugin API. Names of
   existing plugins (mxb-ui, tracktalk, ...) are reserved. Moderation may review the first claim.
2. **Declare the files** (`files` of the plugin: names at the top of the ZIP). Fixed per slug, changeable with a review.
3. **Publish a version:** version `x.y.z` (must be higher than the last one on that channel), channel stable|preview, notes (short,
   shown in the game, plain text), and either the ZIP upload **or** an https link (the service downloads it once and mirrors it).
4. **Validation (server, before signing):**
   - ZIP size limit (e.g. 64 MB), no encryption, no entry outside `files` (no `..`, no absolute paths, no other top-level names),
     entries only regular files, file-name characters `[A-Za-z0-9._-]`.
   - at least one `.dlo` at the top; the `.dlo` is a PE64 DLL exporting `MXBUI_UpdateInfo` whose `id` matches the slug's id and whose
     `version` equals the published version (so a wrong upload cannot be signed).
   - `core_sha256`: when the author names a core entry (`core` file inside the ZIP), the service computes its hash; otherwise omitted.
   - the service computes `sha256`, `size`, `date`; the author never types a hash.
   - optional scan (hash lookup) before signing.
5. **Sign and publish** the description with the service key; the new version is live when the files are readable.

Account safety: 2FA for publishing, an email on every published version, and a one-click "yank" (6).

## 4. MXB-UI side

- `update_pubkey.h` gets a **list** of service public keys (`key_id` -> key). A description is accepted only when `key_id` is in the list
  and the signature matches.
- Source resolution for a plugin with `mods`: URLs above, with the same download limits, SHA-256 / `core_sha256` checks and
  atomic install as for own-source plugins (`update.h` already does this; only the source and key differ).
- **Source pinning** per plugin id (as the key pinning today): once an id was seen with `mods`, a later own-source description for the
  same id is refused, and the other way round ("update source changed - update blocked"); the player can reset it (settings.ini line).
- Update window: shows the source ("mxb-mods.com") next to the plugin; a plugin without any source shows "no update source".
- `yanked`: a yanked **installed** version shows a warning in the update window and is replaced as soon as a newer one exists; never
  deleted by MXB-UI on its own.
- Plugin API unchanged otherwise (`MXBUI_UpdateApplied`, hot files as today).

## 5. Keys

- The service private key never leaves the mxb-mods.com server (no author ever sees a key). Two keys may be active (current + next);
  `key_id` tells MXB-UI which one signed. A new key ships first in an MXB-UI release (as "next"), then the service switches.
- Compromise: the service stops signing, MXB-UI releases a key list without the old key; MXB-UI itself still updates through its own
  key (unchanged, independent of the service).

## 6. Yank / takedown

- Author or moderation can **yank** a version: it disappears from `stable.json`/`preview.json` (the description falls back to the last good
  version) and is listed in `yanked`. Nothing is deleted from the mirror immediately (needed for analysis); downloads of a yanked file
  return 410.
- Moderation can yank every version of a slug and lock the slug (malware, rights holder request).

## 7. Not covered here (decisions to take later)

- Unsigned updates (SHA-256 only, host pinned) exist since MXB-UI 1.2.18 as a separate way (see the Plugin API document); this service is the third way and signs for authors who have no key.
- Paid/private plugins, per-player channels, delta updates.
- Whether the service lists the plugins in the existing MXB-Mods browser (probably yes: the slug page = the plugin's download page).

## 8. Work split

| Where | Work |
|---|---|
| mxb-mods.com (own session) | slug claim, upload/link mirror, validation, signing, read API, yank, author page, 2FA/email |
| MXB-UI (`src/update.h`, `update_pubkey.h`, plugin API header, docs) | `mods` source, key list + `key_id`, source pinning, `yanked`, update window source label |
| Docs | MXBIKES-HTMLUI-PLUGINS.md: the "easy way" first, own server second; Technical Reference section 15 |
