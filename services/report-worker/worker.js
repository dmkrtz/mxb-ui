// MXB-UI problem reports -> GitHub issues (Cloudflare Worker).
// The plugin's "Report a problem" posts one JSON report, already anonymised in the plugin. This worker checks it (size,
// fields, categories, spam limit) and opens an issue in the MXB-UI repository: label "report" + one label per category.
// Crash reports of the plugin also get "game-crash" (the fault is in the game / a system DLL: a candidate for MXB Runtime Fixes) or "plugin-crash".
// The body carries the player's text and the environment; the game state and the log follow as collapsed comments.
// The GitHub token (secret GITHUB_TOKEN) can only write issues of that repository. No IP address is stored: the spam limit
// counts a hash of the address with a salt that changes every day (KV namespace RATE).
//
// Request:  POST <worker URL>  application/json  {category, text, plugin, game, edition, theme, windows, page, dialogs, state, log,
//           screenshot}   (screenshot: optional, a JPEG of the game in base64 - the player ticked "Send a screenshot of the game")
// Answer:   200 {ok:true, id} | 4xx/5xx {ok:false, error}   (the same contract as the former report.php)
// The screenshot is kept in the KV store (key shot:<id>, one year) and shown in the issue from GET <worker URL>shot/<id>.jpg.
//
// Contact + mailbox (since MXB-UI 1.2.15):
//   report field `contact` {name, guid, discord} (optional, the player chose it): NEVER written into the public issue (only the line
//     "Contact left: yes"); kept in the KV store (contact:<issue>, one year); read with GET <worker URL>contact/<issue> and the secret ADMIN_TOKEN
//     (Authorization: Bearer <token>).
//   report field `inbox` (64 hex characters, made once by the plugin): only its SHA-256 is kept (box:<hash> -> the issue numbers).
//   POST <worker URL>mine {key}  -> the player's own reports: number, title, open / closed, fixed in, the replies of the maintainers
//   GET  <worker URL>public      -> the public report issues in the same shape
//   Replies = comments of the owner / a collaborator / a bot, without the worker's own state / log comments.

const MAX_BYTES = 524288;      // 512 KB per report (without a screenshot)
const SHOT_BYTES = 1572864;    // a screenshot: at most 1.5 MB (as JPEG)
const SHOT_TTL = 31536000;     // kept for a year
const PER_HOUR = 6;            // reports per sender and hour
const PER_DAY_ALL = 300;       // reports per day from everybody
const CATEGORIES = { display: "Display / graphics", input: "Controls / gamepad", sound: "Sound", chat: "Chat",
  players: "Player list / map", menu: "Menus / settings", crash: "Crash / freeze", performance: "Slow / stutters", other: "Something else" };
const FIELDS = { category: 120, text: 4000, plugin: 40, game: 40, edition: 20, theme: 60, windows: 60, page: 120, dialogs: 2000, state: 20000, log: 480000 };
const BOX_MAX = 300;           // issue numbers kept per mailbox
const READ_PER_HOUR = 120;     // mailbox / public reads per sender and hour
const VIEW_MAX = 15, PUBLIC_MAX = 25, REPLIES_MAX = 20;   // issues in one answer (GitHub calls per request stay low)
const MINE_TTL = 120, PUBLIC_TTL = 300; // seconds an answer is reused (GitHub's rate limit)
const DETAIL = "<!-- mxbui:detail -->";   // marks the worker's own comments (game state, log): not shown as replies
const CONTACT_FIELDS = { name: 60, guid: 40, discord: 64 };
const COMMENT_MAX = 60000;     // (GitHub: 65536 characters per issue body / comment)

export default {
  async fetch(request, env) {
    if (env.ENABLED !== "1") return answer(503, { ok: false, error: "reports are switched off" });
    const path = new URL(request.url).pathname;
    if (request.method === "GET") {
      if (/\/public$/.test(path)) return publicList(request, env);
      if (/\/admin$/.test(path)) return adminPage();
      if (/\/admin\/api\/overview$/.test(path)) return adminOverview(request, env);
      const c = /\/contact\/(\d{1,9})$/.exec(path);
      if (c) return contactOf(request, env, +c[1]);
      return shot(request, env);
    }
    if (request.method !== "POST") return answer(405, { ok: false, error: "POST only" });
    if (/\/mine$/.test(path)) return mine(request, env);
    const len = +(request.headers.get("content-length") || 0);
    const maxAll = MAX_BYTES + Math.ceil(SHOT_BYTES * 4 / 3) + 64;
    if (len > maxAll) return answer(413, { ok: false, error: "too large" });
    const raw = await request.text();
    if (!raw || new TextEncoder().encode(raw).length > maxAll) return answer(413, { ok: false, error: "too large or empty" });
    let input;
    try { input = JSON.parse(raw); } catch (e) { return answer(400, { ok: false, error: "not JSON" }); }
    if (!input || typeof input !== "object" || Array.isArray(input)) return answer(400, { ok: false, error: "not JSON" });

    const r = {};
    for (const [k, max] of Object.entries(FIELDS)) r[k] = clean(input[k], max);
    const cats = [...new Set(r.category.split(",").map((c) => c.trim()).filter(Boolean))];
    if (!cats.length || cats.some((c) => !CATEGORIES[c])) return answer(400, { ok: false, error: "unknown category" });
    // the rest of the report keeps its own limit; the screenshot is checked on its own (base64, a JPEG, its size)
    let jpeg = null;
    if (typeof input.screenshot === "string" && input.screenshot) {
      if (input.screenshot.length > Math.ceil(SHOT_BYTES * 4 / 3) + 4 || !/^[A-Za-z0-9+/]+={0,2}$/.test(input.screenshot)) return answer(413, { ok: false, error: "screenshot too large" });
      jpeg = Uint8Array.from(atob(input.screenshot), (c) => c.charCodeAt(0));
      if (jpeg.length < 4 || jpeg[0] !== 0xff || jpeg[1] !== 0xd8 || jpeg[2] !== 0xff) return answer(400, { ok: false, error: "screenshot is not a JPEG" });
    }
    if (new TextEncoder().encode(raw).length - (typeof input.screenshot === "string" ? input.screenshot.length : 0) > MAX_BYTES) return answer(413, { ok: false, error: "too large" });

    // contact (private) and mailbox key: checked on their own, never part of the issue text
    const contact = {};
    if (input.contact && typeof input.contact === "object" && !Array.isArray(input.contact)) {
      for (const [k, max] of Object.entries(CONTACT_FIELDS)) { const v = clean(input.contact[k], max).replace(/[\r\n]+/g, " ").trim(); if (v) contact[k] = v; }
    }
    const hasContact = Object.keys(contact).length > 0;
    const inbox = typeof input.inbox === "string" && /^[0-9a-f]{64}$/.test(input.inbox) ? input.inbox : "";

    const limited = await limit(request, env, "who:", "all:", PER_HOUR, PER_DAY_ALL);
    if (limited) return answer(429, { ok: false, error: "too many reports - try again later" });

    const id = new Date().toISOString().replace(/[-:]/g, "").replace("T", "-").slice(0, 15) + "-" + hex(3);
    try {
      let shotUrl = "";
      if (jpeg) { await env.RATE.put("shot:" + id, jpeg, { expirationTtl: SHOT_TTL }); shotUrl = new URL("shot/" + id + ".jpg", request.url).href; }
      const issue = await github(env, "POST", "/issues", {
        title: title(cats, r),
        body: body(id, cats, r, shotUrl, hasContact),
        labels: ["report", ...cats.map((c) => "report: " + c), ...crashLabels(cats, r.text)],
      });
      // the private parts: kept next to the issue, never in it (a failure here must not lose the report)
      try {
        if (hasContact) await env.RATE.put("contact:" + issue.number, JSON.stringify({ ...contact, at: new Date().toISOString() }), { expirationTtl: SHOT_TTL });
        if (inbox) {
          const key = "box:" + await sha256(inbox);
          const list = JSON.parse((await env.RATE.get(key)) || "[]");
          list.push(issue.number);
          await env.RATE.put(key, JSON.stringify(list.slice(-BOX_MAX)), { expirationTtl: SHOT_TTL });
        }
      } catch (e) { /* kept without it */ }
      const comments = [];
      if (r.state) comments.push(details("Game state (" + r.state.length + " characters)", r.state, "json"));
      chunks(r.log, COMMENT_MAX - 200).forEach((part, i, all) => comments.push(details("Log" + (all.length > 1 ? " (part " + (i + 1) + " of " + all.length + ")" : ""), part, "")));
      for (const c of comments) await github(env, "POST", "/issues/" + issue.number + "/comments", { body: c });
      await bump(env, "reports"); if (hasContact) await bump(env, "contacts");
      await event(env, "report #" + issue.number, cats.join(",") + (hasContact ? " +contact" : "") + (inbox ? " +mailbox" : "") + (jpeg ? " +screenshot" : ""));
      return answer(200, { ok: true, id: id + " #" + issue.number, issue: issue.number });
    } catch (e) {
      await event(env, "report failed", String(e && e.message));
      return answer(502, { ok: false, error: "could not store the report" });
    }
  },
};

function answer(status, obj) {
  const text = JSON.stringify(obj).replace(/[\u007f-\uffff]/g, (c) => "\\u" + c.charCodeAt(0).toString(16).padStart(4, "0"));   // ASCII only: the plugin hands it to the page as it is
  return new Response(text, { status, headers: { "content-type": "application/json; charset=utf-8", "cache-control": "no-store", "x-content-type-options": "nosniff" } });
}
function clean(v, max) {
  if (typeof v !== "string") return "";
  return [...v.replace(/[\u0000-\u0008\u000B\u000C\u000E-\u001F\u007F]/g, "")].slice(0, max).join("");
}
function hex(n) { return [...crypto.getRandomValues(new Uint8Array(n))].map((b) => b.toString(16).padStart(2, "0")).join(""); }

// text from a player shown in Markdown: no mentions / references that notify people, no closing of our code fences
function safe(t) { return t.replace(/@/g, "@​").replace(/#(\d)/g, "#​$1"); }
function fence(t, lang) { const f = "```"; return f + lang + "\n" + t.replace(/```/g, "`​``") + "\n" + f; }
function details(summary, t, lang) { return DETAIL + "\n<details><summary>" + summary + "</summary>\n\n" + fence(t, lang) + "\n\n</details>"; }
function chunks(t, size) { const out = []; for (let i = 0; i < t.length; i += size) out.push(t.slice(i, i + size)); return out; }

// A crash report from the plugin (text "Crash report ...", line "at=<module>+0x..") is sorted by where the game stopped:
// in the game itself or a system DLL -> "game-crash" (a candidate for a fix in MXB Runtime Fixes), in our own DLL -> "plugin-crash".
function crashLabels(cats, text) {
  if (!cats.includes("crash") || !/^Crash report/m.test(text)) return [];
  const m = /^at=([^+\s]+)\+0x/m.exec(text);
  if (!m) return [];
  return [/^(mxbui_core|tracktalk_core|mxb_htmlui|mxb_tracktalk)/i.test(m[1]) ? "plugin-crash" : "game-crash"];
}
function title(cats, r) {
  const first = (r.text.split("\n").find((l) => l.trim()) || r.page || "no description").trim();
  const head = cats.map((c) => CATEGORIES[c]).join(", ");
  return ("[Report] " + head + ": " + first).replace(/[\r\n]+/g, " ").slice(0, 120);
}
// GET shot/<id>.jpg: a report's screenshot
async function shot(request, env) {
  const m = /\/shot\/(\d{8}-\d{6}-[0-9a-f]{6})\.jpg$/.exec(new URL(request.url).pathname);
  const data = m ? await env.RATE.get("shot:" + m[1], { type: "arrayBuffer" }) : null;
  if (!data) return new Response("not found", { status: 404, headers: { "content-type": "text/plain" } });
  return new Response(data, { status: 200, headers: { "content-type": "image/jpeg", "cache-control": "public, max-age=86400", "x-content-type-options": "nosniff" } });
}
function body(id, cats, r, shotUrl, hasContact) {
  const row = (k, v) => "| " + k + " | " + (v ? safe(v).replace(/\|/g, "\\|") : "-") + " |";
  return [
    "Sent from the game (" + id + ") - anonymised in the plugin before it was sent.",
    "",
    "**What kind of problem:** " + cats.map((c) => CATEGORIES[c]).join(", "),
    "",
    "**What happened:**",
    "",
    r.text ? safe(r.text).split("\n").map((l) => "> " + l).join("\n") : "> (no description)",
    "",
    "| | |", "|---|---|",
    row("MXB-UI", r.plugin), row("Game", r.game + (r.edition ? " (" + r.edition + ")" : "")), row("Theme", r.theme),
    row("Windows", r.windows), row("Page", r.page),
    "",
    r.dialogs ? details("Dialogs on the screen", r.dialogs, "") : "",
    hasContact ? "\n**Contact left:** yes (kept privately by the maintainer - not shown here)" : "",
    shotUrl ? "\n**Screenshot of the game** (as it was before the report window opened):\n\n![screenshot](" + shotUrl + ")" : "",
  ].join("\n");
}

// GitHub App login: the issues are written as "<app name>[bot]". Secrets APP_ID, APP_PRIVATE_KEY (PEM), INSTALLATION_ID.
// Without them the old GITHUB_TOKEN is used. The installation token (1 hour) is kept in the KV store, a little shorter.
const b64u = (buf) => btoa(String.fromCharCode(...new Uint8Array(buf))).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
async function appJwt(env) {
  // GitHub gives a PKCS#1 key ("BEGIN RSA PRIVATE KEY"); WebCrypto wants PKCS#8 - wrap it (accepts PKCS#8 as it is, too)
  const pem = String(env.APP_PRIVATE_KEY).replace(/\\n/g, "\n");
  let der = Uint8Array.from(atob(pem.replace(/-----[^-]+-----|\s/g, "")), (c) => c.charCodeAt(0));
  if (/BEGIN RSA PRIVATE KEY/.test(pem)) {
    const len = (n) => (n < 128 ? [n] : n < 256 ? [0x81, n] : [0x82, n >> 8, n & 255]);
    const algo = [0x30, 0x0d, 0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01, 0x05, 0x00];
    const oct = [0x04, ...len(der.length)];
    const inner = [0x02, 0x01, 0x00, ...algo, ...oct];
    const total = inner.length + der.length;
    der = Uint8Array.from([0x30, ...len(total), ...inner, ...der]);
  }
  const key = await crypto.subtle.importKey("pkcs8", der, { name: "RSASSA-PKCS1-v1_5", hash: "SHA-256" }, false, ["sign"]);
  const now = Math.floor(Date.now() / 1000), enc = new TextEncoder();
  const head = b64u(enc.encode(JSON.stringify({ alg: "RS256", typ: "JWT" }))) + "." +
    b64u(enc.encode(JSON.stringify({ iat: now - 60, exp: now + 540, iss: String(env.APP_ID) })));
  return head + "." + b64u(await crypto.subtle.sign("RSASSA-PKCS1-v1_5", key, enc.encode(head)));
}
async function githubToken(env, fresh) {
  if (!env.APP_ID || !env.APP_PRIVATE_KEY || !env.INSTALLATION_ID) return env.GITHUB_TOKEN;
  if (!fresh) { const t = await env.RATE.get("app-token"); if (t) return t; }
  const res = await fetch("https://api.github.com/app/installations/" + env.INSTALLATION_ID + "/access_tokens", {
    method: "POST",
    headers: { authorization: "Bearer " + await appJwt(env), accept: "application/vnd.github+json", "x-github-api-version": "2022-11-28", "user-agent": "mxb-ui-report-worker" },
  });
  if (!res.ok) throw new Error("github app " + res.status);
  const token = (await res.json()).token;
  await env.RATE.put("app-token", token, { expirationTtl: 3000 });
  return token;
}
async function github(env, method, path, data, retry = true) {
  // reads are never taken from a cache (a reply written a minute ago must show): no-cache request, no Cloudflare caching, a changing query
  const url = "https://api.github.com/repos/" + env.REPO + path + (data === undefined ? (path.includes("?") ? "&" : "?") + "_=" + Date.now() : "");
  const res = await fetch(url, {
    method, ...(data === undefined ? { cf: { cacheTtl: -1, cacheEverything: false } } : {}),
    headers: { authorization: "Bearer " + await githubToken(env, !retry), accept: "application/vnd.github+json", "x-github-api-version": "2022-11-28",
      "user-agent": "mxb-ui-report-worker", ...(data === undefined ? { "cache-control": "no-cache" } : { "content-type": "application/json" }) },
    body: data === undefined ? undefined : JSON.stringify(data),
  });
  if (res.status === 401 && retry && env.APP_ID) return github(env, method, path, data, false);   // the cached token ran out early
  if (!res.ok) throw new Error("github " + res.status);
  return res.json();
}

// spam limit: per sender (a hash of the address + a salt of the day) and per day for everybody; KV keys expire after 2 days
// (prefixes: reports "who:" / "all:", reads of the mailbox and the public list "rd:" without a daily total)
async function limit(request, env, whoPrefix, allPrefix, perHour, perDay) {
  const day = new Date().toISOString().slice(0, 10), now = Math.floor(Date.now() / 1000);
  let salt = await env.RATE.get("salt:" + day);
  if (!salt) { salt = hex(32); await env.RATE.put("salt:" + day, salt, { expirationTtl: 172800 }); }
  const ip = request.headers.get("cf-connecting-ip") || "";
  const who = whoPrefix + await sha256(day + "|" + salt + "|" + ip);
  const all = allPrefix ? +(await env.RATE.get(allPrefix + day) || 0) : 0;
  const mine = JSON.parse((await env.RATE.get(who)) || "[]").filter((t) => t > now - 3600);
  if (mine.length >= perHour || (allPrefix && all >= perDay)) return true;
  mine.push(now);
  await env.RATE.put(who, JSON.stringify(mine), { expirationTtl: 7200 });
  if (allPrefix) await env.RATE.put(allPrefix + day, String(all + 1), { expirationTtl: 172800 });
  return false;
}
async function sha256(t) {
  const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(t));
  return [...new Uint8Array(digest)].map((b) => b.toString(16).padStart(2, "0")).join("");
}

// ---- contact (private, for the maintainer): GET contact/<issue> with Authorization: Bearer <ADMIN_TOKEN>

// ---- admin view: GET admin (the page, a password field) and GET admin/api/overview (Bearer <ADMIN_TOKEN> = the password)
// Shows the activity (reports per day, reads, logins), the last events and the newest reports with the private contact.
// Wrong passwords are limited per sender (10 an hour). Nothing here is cached (no-store); the page is never indexed.
const ADMIN_MIN = 8;      // shortest accepted ADMIN_TOKEN (below it the admin view does not exist)
const EVENTS_MAX = 200;   // events kept (KV key "events")
const STAT_TTL = 7776000; // daily counters kept 90 days
const ADMIN_HEADERS = { "content-type": "text/html; charset=utf-8", "cache-control": "no-store, private", "cdn-cache-control": "no-store", "x-robots-tag": "noindex",
  "x-content-type-options": "nosniff", "referrer-policy": "no-referrer",
  "content-security-policy": "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; base-uri 'none'; form-action 'none'" };
// best effort: a failing counter must never fail a request
async function bump(env, field) {
  try {
    const key = "stat:" + new Date().toISOString().slice(0, 10);
    const s = JSON.parse((await env.RATE.get(key)) || "{}"); s[field] = (s[field] || 0) + 1;
    await env.RATE.put(key, JSON.stringify(s), { expirationTtl: STAT_TTL });
  } catch (e) { /* no statistic */ }
}
async function event(env, ev, info) {
  try {
    const list = JSON.parse((await env.RATE.get("events")) || "[]");
    list.push({ t: new Date().toISOString(), ev, info: String(info || "").slice(0, 160) });
    await env.RATE.put("events", JSON.stringify(list.slice(-EVENTS_MAX)));
  } catch (e) { /* no event */ }
}
// null = the password is right, else the answer to send
async function adminCheck(request, env) {
  const token = String(env.ADMIN_TOKEN || "");
  if (token.length < ADMIN_MIN) return answer(404, { ok: false, error: "not found" });   // (not set up: the route does not exist)
  const given = (request.headers.get("authorization") || "").replace(/^Bearer /i, "");
  const [a, b] = [await sha256("admin|" + given), await sha256("admin|" + token)];
  let diff = 0; for (let i = 0; i < a.length; i++) diff |= a.charCodeAt(i) ^ b.charCodeAt(i);   // (constant time)
  if (!diff) return null;
  if (!given) return answer(401, { ok: false, error: "password needed" });   // (no password sent at all - a check or a bot - is no failed login)
  if (await limit(request, env, "adm:", "", 10, 0)) return answer(429, { ok: false, error: "too many wrong passwords - try again later" });
  await event(env, "admin login failed", "");
  return answer(401, { ok: false, error: "wrong password" });
}
async function contactOf(request, env, number) {
  const bad = await adminCheck(request, env); if (bad) return bad;
  const c = await env.RATE.get("contact:" + number);
  if (!c) return answer(404, { ok: false, error: "no contact for this issue" });
  return answer(200, { ok: true, issue: number, contact: JSON.parse(c) });
}
async function adminOverview(request, env) {
  const bad = await adminCheck(request, env); if (bad) return bad;
  try {
    const days = []; for (let i = 0; i < 14; i++) days.push(new Date(Date.now() - i * 86400000).toISOString().slice(0, 10));
    const stats = await Promise.all(days.map(async (d) => ({ day: d, ...JSON.parse((await env.RATE.get("stat:" + d)) || "{}") })));
    const events = JSON.parse((await env.RATE.get("events")) || "[]").filter((e) => e.ev !== "admin view").slice(-60).reverse();
    const list = (await github(env, "GET", "/issues?labels=report&state=all&sort=created&direction=desc&per_page=30")).filter((i) => !i.pull_request);
    const reports = await Promise.all(list.map(async (i) => {
      const c = await env.RATE.get("contact:" + i.number);
      return { number: i.number, title: String(i.title || "").replace(/^\[Report\]\s*/, "").slice(0, 160), state: i.state, created: i.created_at, comments: i.comments,
        url: i.html_url, contact: c ? JSON.parse(c) : null };
    }));
    return answer(200, { ok: true, stats, events, reports, contactsOn: true });
  } catch (e) { return answer(502, { ok: false, error: "could not read the reports" }); }
}
const ADMIN_PAGE = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>MXB-UI reports - admin</title>
<style>
:root{--bg:#eef0f3;--fg:#161a20;--mut:#5f6874;--line:#d9dde3;--card:#fff;--acc:#c0392b;--ok:#2e8b57;--warn:#b7791f;--bar:#c0392b;--chip:#eef0f3}
@media (prefers-color-scheme:dark){:root{--bg:#12151a;--fg:#e9ecf0;--mut:#98a2ae;--line:#2a313a;--card:#1a1f26;--acc:#ff6f61;--ok:#4fc58a;--warn:#e0b04a;--bar:#ff6f61;--chip:#252c35}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:14px/1.5 "Inter",system-ui,"Segoe UI",Arial,sans-serif;padding:0 max(16px,env(safe-area-inset-right)) 48px max(16px,env(safe-area-inset-left))}
header{position:sticky;top:0;z-index:5;background:var(--bg);border-bottom:1px solid var(--line);margin:0 calc(-1*max(16px,env(safe-area-inset-left)));padding:12px max(16px,env(safe-area-inset-left))}
.top{max-width:1200px;margin:0 auto;display:flex;align-items:center;gap:12px;flex-wrap:wrap}
h1{font-size:18px;margin:0;font-weight:650;letter-spacing:-.01em;flex:1;min-width:200px}h1 small{font-weight:400;color:var(--mut);font-size:13px;margin-left:8px}
h2{font-size:12px;margin:0 0 10px;font-weight:650;text-transform:uppercase;letter-spacing:.07em;color:var(--mut)}
main{max-width:1200px;margin:20px auto 0;display:flex;flex-direction:column;gap:16px}
.card{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:16px;min-width:0}
.view{display:flex;flex-direction:column;gap:16px}.view[hidden],[hidden]{display:none!important}
.kpis{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px}
.kpi{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:12px 14px}.kpi b{display:block;font-size:26px;line-height:1.1;font-variant-numeric:tabular-nums}.kpi span{color:var(--mut);font-size:12.5px}
.cols{display:grid;grid-template-columns:minmax(0,1.5fr) minmax(0,1fr);gap:16px}@media(max-width:860px){.cols{grid-template-columns:minmax(0,1fr)}}
.chartcard{display:flex;flex-direction:column}
.plot{position:relative;flex:1;min-height:220px;display:grid;grid-template-columns:28px minmax(0,1fr);grid-template-rows:1fr auto;gap:0 8px;margin-top:4px}
.yax{display:flex;flex-direction:column;justify-content:space-between;align-items:flex-end;font-size:11px;color:var(--mut);font-variant-numeric:tabular-nums;padding-bottom:0}
.area{position:relative;display:flex;align-items:flex-end;gap:5px;border-bottom:1px solid var(--line);background:repeating-linear-gradient(to top,transparent 0,transparent calc(25% - 1px),var(--line) calc(25% - 1px),var(--line) 25%)}
.col{flex:1;height:100%;display:flex;flex-direction:column;justify-content:flex-end;align-items:center;min-width:0;position:relative}
.pair{display:flex;align-items:flex-end;gap:2px;width:100%;justify-content:center;height:100%}
.bar{width:38%;max-width:18px;border-radius:3px 3px 0 0;background:var(--bar);min-height:0}.bar.rd{background:var(--mut);opacity:.55}
.col b{position:absolute;top:auto;font-size:11px;font-weight:600;font-variant-numeric:tabular-nums}
.xax{grid-column:2;min-width:0;overflow:hidden;display:flex;gap:5px;font-size:11px;color:var(--mut);font-variant-numeric:tabular-nums;padding-top:6px}.xax i{flex:1;text-align:center;font-style:normal;min-width:0;white-space:nowrap}
.none{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;color:var(--mut);text-align:center;padding:12px;pointer-events:none}
@media(max-width:620px){.xax i:not(:nth-child(3n+1)){visibility:hidden}.area,.xax{gap:3px}}
.legend{display:flex;gap:16px;flex-wrap:wrap;margin-top:12px;color:var(--mut);font-size:12.5px}.legend i{display:inline-block;width:10px;height:10px;border-radius:2px;margin-right:6px;background:var(--bar);vertical-align:-1px}.legend i.rd{background:var(--mut);opacity:.55}
.scroll{overflow-x:auto}table{border-collapse:collapse;width:100%}th{text-align:left;font-size:12px;color:var(--mut);font-weight:600;padding:6px 10px;border-bottom:1px solid var(--line);white-space:nowrap}
td{padding:9px 10px;border-bottom:1px solid var(--line);vertical-align:top}tr:last-child td{border-bottom:0}tr:hover td{background:color-mix(in srgb,var(--fg) 4%,transparent)}
.n{font-variant-numeric:tabular-nums;white-space:nowrap}.mut{color:var(--mut)}
.pill{display:inline-block;padding:1px 9px;border-radius:99px;font-size:12px;font-weight:600;border:1px solid currentColor}.pill.open{color:var(--warn)}.pill.closed{color:var(--ok)}
.ct{display:flex;flex-direction:column;gap:4px;min-width:230px}.chip{display:flex;align-items:baseline;gap:8px;padding:2px 8px;border-radius:5px;background:var(--chip);border:1px solid var(--line);font-size:12.5px;cursor:copy;white-space:nowrap}.chip:hover{border-color:var(--acc)}.chip small{color:var(--mut);font-size:11px;min-width:44px;text-transform:uppercase;letter-spacing:.04em}.chip code{font:12px ui-monospace,Consolas,monospace;overflow:hidden;text-overflow:ellipsis}
.ev{display:flex;gap:10px;padding:6px 0;border-bottom:1px solid var(--line);align-items:baseline}.ev:last-child{border-bottom:0}
.dot{width:8px;height:8px;border-radius:50%;background:var(--mut);flex:none;transform:translateY(-1px)}.dot.g{background:var(--ok)}.dot.r{background:var(--acc)}.dot.y{background:var(--warn)}
.ev time{color:var(--mut);font-variant-numeric:tabular-nums;font-size:12.5px;white-space:nowrap}.ev span{min-width:0;overflow-wrap:anywhere}
form{display:flex;gap:8px;flex-wrap:wrap;max-width:440px}input{flex:1;min-width:200px;padding:10px 12px;border:1px solid var(--line);border-radius:6px;background:var(--bg);color:var(--fg);font:inherit}input:focus{outline:2px solid var(--acc);outline-offset:1px}
button{padding:9px 16px;border:0;border-radius:6px;background:var(--acc);color:#fff;font:inherit;font-weight:600;cursor:pointer}button.l{background:none;color:var(--mut);border:1px solid var(--line);font-weight:500}button:hover{filter:brightness(1.08)}
.err{color:var(--acc);margin:10px 0 0}.login{max-width:520px;margin:12vh auto 0}.login h2{font-size:15px;text-transform:none;letter-spacing:0;color:var(--fg)}
a{color:inherit;text-underline-offset:2px}.upd{color:var(--mut);font-size:12.5px;font-variant-numeric:tabular-nums}
</style>
<header><div class="top"><h1>MXB-UI reports <small>admin</small></h1><span class="upd" id="upd"></span><button class="l" id="rf" hidden>Refresh</button><button class="l" id="out" hidden>Log out</button></div></header>
<main>
<div class="card login" id="login"><h2>Admin login</h2><form id="f"><input id="pw" type="password" autocomplete="current-password" placeholder="Admin password" autofocus><button>Log in</button></form><p class="err" id="msg"></p></div>
<div id="view" class="view" hidden>
<div class="kpis" id="kpis"></div>
<div class="cols"><div class="card chartcard"><h2>Last 14 days (UTC)</h2><div class="plot"><div class="yax" id="yax"></div><div class="area" id="chart"><div class="none" id="none" hidden>No reports in the last 14 days</div></div><div class="xax" id="xax"></div></div><div class="legend"><span><i></i>Reports received</span><span><i class="rd"></i>Plugin checks (mailbox + list)</span></div></div>
<div class="card"><h2>Latest events</h2><div id="events"></div></div></div>
<div class="card"><h2>Newest reports &middot; contact is only visible here</h2><div class="scroll"><table id="reports"></table></div></div>
</div></main>
<script>
var KEY="mxbui-admin",tok="",timer=0;try{tok=sessionStorage.getItem(KEY)||""}catch(e){}
function $(i){return document.getElementById(i)}
function el(t,c,x){var e=document.createElement(t);if(c)e.className=c;if(x!=null)e.textContent=String(x);return e}
function show(on){$("login").hidden=on;$("view").hidden=!on;$("out").hidden=!on;$("rf").hidden=!on}
function ago(iso){var s=Math.max(0,(Date.now()-new Date(iso))/1000);if(s<90)return"just now";if(s<5400)return Math.round(s/60)+" min ago";if(s<129600)return Math.round(s/3600)+" h ago";return Math.round(s/86400)+" d ago"}
function kpi(b,t){var k=el("div","kpi");k.appendChild(el("b",0,b));k.appendChild(el("span",0,t));$("kpis").appendChild(k)}
function chip(l,t){var c=el("span","chip");c.appendChild(el("small",0,l));c.appendChild(el("code",0,t));c.title="Click to copy";c.addEventListener("click",function(){try{navigator.clipboard.writeText(t)}catch(e){}c.style.borderColor="var(--ok)"});return c}
function evDot(e){return/failed|error/i.test(e)?"r":/^report/i.test(e)?"g":/admin/i.test(e)?"y":""}
function render(j){
  // reports and contacts per day from the GitHub issues themselves (the worker's own counters only exist since it counts;
  // the higher of both wins, so older reports and reports from before an update show too)
  var st=j.stats.map(function(s){var o={};for(var k in s)o[k]=s[k];var rs=j.reports.filter(function(r){return String(r.created).slice(0,10)===s.day});
    o.reports=Math.max(o.reports||0,rs.length);o.contacts=Math.max(o.contacts||0,rs.filter(function(r){return r.contact}).length);return o});
  var sum=function(f,n){return st.slice(0,n).reduce(function(a,s){return a+(s[f]||0)},0)};
  $("kpis").textContent="";kpi(sum("reports",1),"Reports today");kpi(sum("reports",7),"Reports, 7 days");kpi(sum("contacts",7),"With contact, 7 days");kpi(sum("mine",1)+sum("public",1),"Plugin checks today (mailbox + list)");
  var open=j.reports.filter(function(r){return r.state==="open"}).length;kpi(open,"Open of the newest "+j.reports.length);
  var days=st.slice().reverse(),mx=Math.max(4,Math.max.apply(null,days.map(function(s){return Math.max(s.reports||0,(s.mine||0)+(s.public||0))})));
  mx=Math.ceil(mx/4)*4;var ch=$("chart");ch.querySelectorAll(".col").forEach(function(n){n.remove()});$("xax").textContent="";$("yax").textContent="";
  [4,3,2,1,0].forEach(function(i){$("yax").appendChild(el("span",0,mx/4*i))});
  var any=false;days.forEach(function(s){var rd=(s.mine||0)+(s.public||0);if(s.reports||rd)any=true;
    var c=el("div","col");c.title=s.day+": "+(s.reports||0)+" reports, "+(s.contacts||0)+" with contact, "+(s.mine||0)+" mailbox reads, "+(s.public||0)+" list reads";
    var p=el("div","pair"),b1=el("div","bar"),b2=el("div","bar rd");b1.style.height=(s.reports||0)/mx*100+"%";b2.style.height=rd/mx*100+"%";p.appendChild(b1);p.appendChild(b2);c.appendChild(p);ch.appendChild(c);
    $("xax").appendChild(el("i",0,s.day.slice(8)+"."+s.day.slice(5,7)))});
  $("none").hidden=any;
  var ev=$("events");ev.textContent="";if(!j.events.length)ev.appendChild(el("p","mut","No events yet."));
  j.events.slice(0,14).forEach(function(e){var r=el("div","ev");r.appendChild(el("i","dot "+evDot(e.ev)));r.appendChild(el("time",0,String(e.t).slice(5,16).replace("T"," ")));var s=el("span",0,e.ev+(e.info?" - "+e.info:""));r.appendChild(s);ev.appendChild(r)});
  var t=$("reports");t.textContent="";var h=el("tr");["#","State","When","Report","Replies","Contact (private)"].forEach(function(x){h.appendChild(el("th",0,x))});t.appendChild(h);
  j.reports.forEach(function(r){var tr=el("tr"),c=el("td","n"),l=el("a",0,"#"+r.number);l.href=r.url;l.target="_blank";l.rel="noopener";c.appendChild(l);tr.appendChild(c);
    var s=el("td");s.appendChild(el("span","pill "+(r.state==="open"?"open":"closed"),r.state));tr.appendChild(s);var w=el("td","n mut",ago(r.created));w.title=r.created;tr.appendChild(w);
    tr.appendChild(el("td",0,r.title));tr.appendChild(el("td","n",r.comments));var k=el("td");
    if(r.contact){var ct=el("div","ct");[["Name",r.contact.name],["GUID",r.contact.guid],["Discord",r.contact.discord]].filter(function(x){return x[1]}).forEach(function(x){ct.appendChild(chip(x[0],x[1]))});k.appendChild(ct)}else k.appendChild(el("span","mut","-"));tr.appendChild(k);t.appendChild(tr)});
  $("upd").textContent="Updated "+new Date().toLocaleTimeString();
}
function load(){
  fetch("/admin/api/overview",{headers:{authorization:"Bearer "+tok},cache:"no-store"}).then(function(r){return r.json().then(function(j){return[r.status,j]})}).then(function(a){
    if(a[0]!==200){tok="";try{sessionStorage.removeItem(KEY)}catch(e){}clearInterval(timer);show(false);$("msg").textContent=a[0]===404?"The admin view is not set up (ADMIN_TOKEN missing or shorter than ${ADMIN_MIN} characters).":a[0]===401?"Wrong password.":(a[1]&&a[1].error)||"Error";return}
    show(true);render(a[1]);
  }).catch(function(){$("msg").textContent="No connection."});
}
function start(){load();clearInterval(timer);timer=setInterval(load,30000)}
$("f").addEventListener("submit",function(e){e.preventDefault();tok=$("pw").value;$("pw").value="";$("msg").textContent="";try{sessionStorage.setItem(KEY,tok)}catch(x){}start()});
$("out").addEventListener("click",function(){tok="";try{sessionStorage.removeItem(KEY)}catch(e){}clearInterval(timer);show(false)});
$("rf").addEventListener("click",load);
if(tok)start();
</script>`;
function adminPage() { return new Response(ADMIN_PAGE, { status: 200, headers: ADMIN_HEADERS }); }

// ---- the mailbox: the player's own reports with the replies; the public list in the same shape
// a reply = a comment of the owner / a collaborator / a bot - not the worker's own state / log comments
function isReply(c) {
  const who = (c.author_association || "") + "|" + ((c.user && c.user.type) || "");
  if (!/^(OWNER|MEMBER|COLLABORATOR)\||\|Bot$/.test(who)) return false;
  const t = String(c.body || "");
  return !t.startsWith(DETAIL) && !/^<details><summary>(Game state|Log|Dialogs)/.test(t);
}
function plain(t) { return String(t || "").replace(/<!--[\s\S]*?-->/g, "").replace(/\r/g, "").trim().slice(0, 1500); }
function view(issue, comments) {
  const replies = comments.filter(isReply).map((c) => ({ id: c.id, by: (c.user && c.user.login) || "", at: c.created_at, text: plain(c.body) })).filter((c) => c.text).slice(-REPLIES_MAX);   // (the newest ones: a long thread must not make the answer too big for the plugin)
  // "Fixed in v1.2.15" (Stable) wins over "Fixed in v1.2.15 (Preview)"; of the same kind the first one
  let fixed = "", preview = "";
  for (const r of replies) {
    const m = /^Fixed in v?(\d[\w.-]*)( \(Preview\))?\s*$/i.exec(r.text);
    if (!m) continue;
    if (m[2]) preview = preview || m[1] + " (Preview)"; else { fixed = m[1]; break; }
  }
  fixed = fixed || preview;
  return { number: issue.number, title: String(issue.title || "").replace(/^\[Report\]\s*/, "").slice(0, 160), state: issue.state === "closed" ? "closed" : "open",
    created: issue.created_at, fixed_in: fixed, replies };
}
async function viewOf(env, issue) {
  const comments = issue.comments ? await github(env, "GET", "/issues/" + issue.number + "/comments?per_page=100") : [];
  return view(issue, comments);
}
async function readLimited(request, env) { return limit(request, env, "rd:", "", READ_PER_HOUR, 0); }
async function mine(request, env) {
  const raw = await request.text();
  let input; try { input = JSON.parse(raw.length < 2048 ? raw : "null"); } catch (e) { input = null; }
  const key = input && typeof input.key === "string" && /^[0-9a-f]{64}$/.test(input.key) ? input.key : "";
  if (!key) return answer(400, { ok: false, error: "no mailbox key" });
  if (await readLimited(request, env)) return answer(429, { ok: false, error: "too many requests - try again later" });
  const hash = await sha256(key), cache = "mine:" + hash;
  await bump(env, "mine");
  const hit = await env.RATE.get(cache);
  if (hit) return answer(200, JSON.parse(hit));
  try {
    const numbers = JSON.parse((await env.RATE.get("box:" + hash)) || "[]").slice(-VIEW_MAX).reverse();
    const out = (await Promise.all(numbers.map(async (n) => { try { return await viewOf(env, await github(env, "GET", "/issues/" + n)); } catch (e) { return null; } }))).filter(Boolean);
    const res = { ok: true, reports: out };
    await env.RATE.put(cache, JSON.stringify(res), { expirationTtl: MINE_TTL });
    return answer(200, res);
  } catch (e) { return answer(502, { ok: false, error: "could not read the reports" }); }
}
async function publicList(request, env) {
  if (await readLimited(request, env)) return answer(429, { ok: false, error: "too many requests - try again later" });
  await bump(env, "public");
  const hit = await env.RATE.get("public");
  if (hit) return answer(200, JSON.parse(hit));
  try {
    const list = (await github(env, "GET", "/issues?labels=report&state=all&sort=created&direction=desc&per_page=" + PUBLIC_MAX)).filter((i) => !i.pull_request);
    const res = { ok: true, reports: await Promise.all(list.map((i) => viewOf(env, i))) };
    await env.RATE.put("public", JSON.stringify(res), { expirationTtl: PUBLIC_TTL });
    return answer(200, res);
  } catch (e) { return answer(502, { ok: false, error: "could not read the reports" }); }
}
