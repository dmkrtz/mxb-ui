// MXB-UI problem reports -> GitHub issues (Cloudflare Worker).
// The plugin's "Report a problem" posts one JSON report, already anonymised in the plugin. This worker checks it (size,
// fields, categories, spam limit) and opens an issue in the MXB-UI repository: label "report" + one label per category.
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
        labels: ["report", ...cats.map((c) => "report: " + c)],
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
  await event(env, "admin view", "");
  try {
    const days = []; for (let i = 0; i < 14; i++) days.push(new Date(Date.now() - i * 86400000).toISOString().slice(0, 10));
    const stats = await Promise.all(days.map(async (d) => ({ day: d, ...JSON.parse((await env.RATE.get("stat:" + d)) || "{}") })));
    const events = JSON.parse((await env.RATE.get("events")) || "[]").slice(-60).reverse();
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
:root{--bg:#f3f4f6;--fg:#15181d;--mut:#5b6470;--line:#d5d9df;--card:#fff;--acc:#b3261e}
@media (prefers-color-scheme:dark){:root{--bg:#14171c;--fg:#e8eaee;--mut:#98a1ad;--line:#2c333c;--card:#1b2027;--acc:#ff6b5e}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:14px/1.45 system-ui,"Segoe UI",Arial,sans-serif;padding:20px max(16px,env(safe-area-inset-right)) 40px max(16px,env(safe-area-inset-left))}
main{max-width:1180px;margin:0 auto;display:flex;flex-direction:column;gap:18px}h1{font-size:20px;margin:0}h2{font-size:15px;margin:0 0 8px}
.card{background:var(--card);border:1px solid var(--line);border-radius:6px;padding:12px;overflow-x:auto}
form{display:flex;gap:8px;flex-wrap:wrap;max-width:420px}input{flex:1;min-width:180px;padding:8px;border:1px solid var(--line);border-radius:4px;background:var(--bg);color:var(--fg);font:inherit}
button{padding:8px 14px;border:0;border-radius:4px;background:var(--acc);color:#fff;font:inherit;cursor:pointer}button.l{background:none;color:var(--mut);border:1px solid var(--line)}
table{border-collapse:collapse;width:100%}th,td{text-align:left;padding:5px 8px;border-bottom:1px solid var(--line);vertical-align:top}th{color:var(--mut);font-weight:600;white-space:nowrap}
.n{font-variant-numeric:tabular-nums}.mut{color:var(--mut)}.err{color:var(--acc)}.top{display:flex;justify-content:space-between;align-items:center;gap:12px}
a{color:inherit}
</style>
<main><div class="top"><h1>MXB-UI reports - admin</h1><button class="l" id="out" hidden>Log out</button></div>
<div class="card" id="login"><form id="f"><input id="pw" type="password" autocomplete="current-password" placeholder="Admin password" autofocus><button>Log in</button></form><p class="err" id="msg"></p></div>
<div id="view" hidden>
<div class="card"><h2>Activity (UTC days)</h2><table id="stats"></table></div>
<div class="card"><h2>Newest reports (contact only for you)</h2><table id="reports"></table></div>
<div class="card"><h2>Latest events</h2><table id="events"></table></div></div></main>
<script>
var KEY="mxbui-admin",tok="",timer=0;try{tok=sessionStorage.getItem(KEY)||""}catch(e){}
function $(i){return document.getElementById(i)}
function cell(tr,t,cls){var d=document.createElement("td");d.textContent=t==null?"":String(t);if(cls)d.className=cls;tr.appendChild(d);return d}
function fill(id,head,rows,fn){var t=$(id);t.textContent="";var h=document.createElement("tr");head.forEach(function(x){var th=document.createElement("th");th.textContent=x;h.appendChild(th)});t.appendChild(h);rows.forEach(function(r){var tr=document.createElement("tr");fn(tr,r);t.appendChild(tr)})}
function show(on){$("login").hidden=on;$("view").hidden=!on;$("out").hidden=!on}
function load(){
  fetch("/admin/api/overview",{headers:{authorization:"Bearer "+tok},cache:"no-store"}).then(function(r){return r.json().then(function(j){return[r.status,j]})}).then(function(a){
    if(a[0]!==200){tok="";try{sessionStorage.removeItem(KEY)}catch(e){}clearInterval(timer);show(false);$("msg").textContent=a[0]===404?"The admin view is not set up (ADMIN_TOKEN missing or shorter than ${ADMIN_MIN} characters).":(a[1]&&a[1].error)||"Error";return}
    var j=a[1];show(true);
    fill("stats",["Day","Reports","With contact","Replies read (mine)","Public list reads"],j.stats,function(tr,s){cell(tr,s.day);cell(tr,s.reports||0,"n");cell(tr,s.contacts||0,"n");cell(tr,s.mine||0,"n");cell(tr,s.public||0,"n")});
    fill("reports",["#","State","Created","Title","Replies","Contact (private)"],j.reports,function(tr,r){var c=cell(tr,"");var l=document.createElement("a");l.href=r.url;l.target="_blank";l.rel="noopener";l.textContent="#"+r.number;c.appendChild(l);cell(tr,r.state);cell(tr,String(r.created).replace("T"," ").slice(0,16),"n");cell(tr,r.title);cell(tr,r.comments,"n");
      cell(tr,r.contact?[r.contact.name,r.contact.guid,r.contact.discord].filter(Boolean).join(" | "):"-",r.contact?"":"mut")});
    fill("events",["Time (UTC)","Event","Info"],j.events,function(tr,e){cell(tr,String(e.t).replace("T"," ").slice(0,19),"n");cell(tr,e.ev);cell(tr,e.info,"mut")});
  }).catch(function(){$("msg").textContent="No connection."});
}
function start(){load();clearInterval(timer);timer=setInterval(load,30000)}
$("f").addEventListener("submit",function(e){e.preventDefault();tok=$("pw").value;$("pw").value="";$("msg").textContent="";try{sessionStorage.setItem(KEY,tok)}catch(x){}start()});
$("out").addEventListener("click",function(){tok="";try{sessionStorage.removeItem(KEY)}catch(e){}clearInterval(timer);show(false)});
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
