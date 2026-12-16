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
| Answer | `200 {ok:true, id}`, else `{ok:false, error}` with 400 / 405 / 413 / 429 / 502 / 503 |

## Setup

```
npm install -g wrangler            # Cloudflare's CLI
wrangler kv namespace create mxb-ui-reports-rate   # -> put the id into wrangler.toml
# the issues are written by a GitHub App ("mxb-ui-reports[bot]"): app with only "Issues: Read and write", installed on this repository only
wrangler secret put APP_ID
wrangler secret put INSTALLATION_ID
wrangler secret put APP_PRIVATE_KEY   # the .pem of the app (paste the whole file)
# fallback without an app (issues then appear as the token's owner): wrangler secret put GITHUB_TOKEN
wrangler deploy                    # route reports.mxb-mods.com/* (proxied DNS record + cache bypass rule for the name)
```

`ENABLED = "0"` in `wrangler.toml` switches the service off. The plugin's address is `report_url` in `htmlui.ini`
(default `https://reports.mxb-mods.com/`).

## Test

`node test.mjs` – runs the worker with GitHub and KV mocked (valid report, wrong category, size, spam limit, no IP stored,
mentions neutralised, GitHub's size limits).
