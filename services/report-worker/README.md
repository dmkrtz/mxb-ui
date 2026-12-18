# Report service (Cloudflare Worker)

Takes the reports of MXB-UI's "Report a problem" and opens an issue for each in the MXB-UI repository: label `report` plus
one label per category; the player's text and the environment in the issue, the game state and the log as collapsed
comments. The plugin anonymises the report before it is sent; the service stores no IP addresses.

| Check | Value |
|---|---|
| Size | at most 512 KB per report, plus a screenshot of at most 1.5 MB (JPEG, optional) |
| Screenshot | kept in the KV store for a year (`shot:<id>`), shown in the issue from `GET <worker URL>shot/<id>.jpg` |
| Categories | display, input, sound, chat, players, menu, crash, performance, other |
| Spam limit | 6 reports per sender and hour, 300 a day in total (a hash of the address with a salt of the day, KV) |
| Answer | `200 {ok:true, id, issue}`, else `{ok:false, error}` with 400 / 405 / 413 / 429 / 502 / 503 |

## Contact and mailbox (MXB-UI 1.2.15)

Issues are public, so nothing private goes into them.

| Endpoint | What |
|---|---|
| report field `contact` `{name, guid, discord}` | optional, ticked / typed by the player in the report window. **Never** written into the issue (only the line "Contact left: yes"); kept in the KV store (`contact:<issue>`, one year). |
| `GET /contact/<issue>` | the contact of a report. Needs `Authorization: Bearer <ADMIN_TOKEN>` (secret `ADMIN_TOKEN`, at least 16 characters, compared in constant time); without the secret the route does not exist (404). |
| report field `inbox` | 64 hex characters, made once by the plugin. Only its SHA-256 is kept (`box:<hash>` -> issue numbers, at most 300). |
| `POST /mine {key}` | the player's own reports (the last 15): number, title, open / closed, `fixed_in`, replies. Reused for 2 minutes. |
| `GET /public` | the 25 newest report issues in the same shape. Reused for 5 minutes. |

A *reply* is a comment of the owner, a collaborator or a bot - not the worker's own state / log comments (they start with
`<!-- mxbui:detail -->`). `fixed_in` comes from a reply "Fixed in v1.2.15" (written by the release action,
`.github/workflows/fixed-issues.yml`). Reads are limited to 120 per sender and hour. Answers are ASCII-only JSON.

## Admin view

`https://reports.mxb-mods.com/admin` - a password field (the password is the secret `ADMIN_TOKEN`, at least 8 characters; without it the page
says it is not set up). After the login it shows the activity per day (reports, reports with contact, mailbox reads, public list reads), the newest
reports with the **private contact** and the latest events (reports, admin logins, failures); it refreshes every 30 s. The password stays in the
browser tab only (sessionStorage, "Log out" removes it); wrong passwords are limited to 10 an hour per sender; the page is never cached or indexed.
The same password works for `GET /contact/<issue>` with `Authorization: Bearer <password>`.

## Setup

```
npm install -g wrangler            # Cloudflare's CLI
wrangler kv namespace create mxb-ui-reports-rate   # -> put the id into wrangler.toml
# the issues are written by a GitHub App ("mxb-ui-reports[bot]"): app with only "Issues: Read and write", installed on this repository only
wrangler secret put APP_ID
wrangler secret put INSTALLATION_ID
wrangler secret put APP_PRIVATE_KEY   # the .pem of the app (paste the whole file)
# fallback without an app (issues then appear as the token's owner): wrangler secret put GITHUB_TOKEN
wrangler secret put ADMIN_TOKEN       # (optional) to read the contacts left by players: GET /contact/<issue>
wrangler deploy                    # route reports.mxb-mods.com/* (proxied DNS record + cache bypass rule for the name)
```

`ENABLED = "0"` in `wrangler.toml` switches the service off. The plugin's address is `report_url` in `htmlui.ini`
(default `https://reports.mxb-mods.com/`).

## Test

`node test.mjs` – runs the worker with GitHub and KV mocked (valid report, wrong category, size, spam limit, no IP stored,
mentions neutralised, GitHub's size limits, contact never in the issue, admin token, mailbox hash, replies filter, public list).
