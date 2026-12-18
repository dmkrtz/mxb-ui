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
      const d = /\/admin\/api\/issue\/(\d{1,9})$/.exec(path);
      if (d) return adminIssue(request, env, +d[1]);
      const c = /\/contact\/(\d{1,9})$/.exec(path);
      if (c) return contactOf(request, env, +c[1]);
      return shot(request, env);
    }
    if (request.method !== "POST") return answer(405, { ok: false, error: "POST only" });
    if (/\/mine$/.test(path)) return mine(request, env);
    const w = /\/admin\/api\/issue\/(\d{1,9})\/(state|label|comment)$/.exec(path);
    if (w) return adminChange(request, env, +w[1], w[2]);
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
  "content-security-policy": "default-src 'none'; img-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; base-uri 'none'; form-action 'none'" };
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
// a short title for the list: a crash report names the module the game stopped in; the rest loses "[Report]" and the category prefix
function smartTitle(i) {
  const t = String(i.title || "").replace(/^\[Report\]\s*/, "").replace(/^[^:]{2,60}:\s+/, "");
  if (/^Crash report/i.test(t)) { const m = /^> at=([^+\s]+)\+0x/m.exec(String(i.body || "")); return m ? "Crash in " + m[1] : "Crash report"; }
  return t.slice(0, 160);
}
async function adminOverview(request, env) {
  const bad = await adminCheck(request, env); if (bad) return bad;
  try {
    const days = []; for (let i = 0; i < 14; i++) days.push(new Date(Date.now() - i * 86400000).toISOString().slice(0, 10));
    const stats = await Promise.all(days.map(async (d) => ({ day: d, ...JSON.parse((await env.RATE.get("stat:" + d)) || "{}") })));
    const events = JSON.parse((await env.RATE.get("events")) || "[]").filter((e) => e.ev !== "admin view").slice(-200).reverse();
    const list = (await github(env, "GET", "/issues?labels=report&state=all&sort=created&direction=desc&per_page=100")).filter((i) => !i.pull_request);
    const reports = await Promise.all(list.map(async (i) => {
      const c = await env.RATE.get("contact:" + i.number);
      const names = (i.labels || []).map((l) => String(l.name || l));
      const cats = names.filter((n) => /^report: /.test(n)).map((n) => n.slice(8)).filter((n) => CATEGORIES[n]);
      return { number: i.number, title: smartTitle(i), state: i.state, created: i.created_at, closed: i.closed_at || "", comments: i.comments,
        url: i.html_url, cats, flags: names.filter((n) => n === "game-related"), contact: c ? JSON.parse(c) : null };
    }));
    return answer(200, { ok: true, stats, events, reports, contactsOn: true });
  } catch (e) { return answer(502, { ok: false, error: "could not read the reports" }); }
}

// ---- admin: one report in detail (description, environment, log, comments) and the status management (open / close, the game-related label)
function unfence(t) { const m = /```[^\n]*\n([\s\S]*?)\n```/.exec(t); return m ? m[1].replace(/`\u200b``/g, "```") : ""; }
async function adminIssue(request, env, number) {
  const bad = await adminCheck(request, env); if (bad) return bad;
  try {
    const issue = await github(env, "GET", "/issues/" + number);
    if (issue.pull_request || !(issue.labels || []).some((l) => (l.name || l) === "report")) return answer(404, { ok: false, error: "not a report" });
    const comments = issue.comments ? await github(env, "GET", "/issues/" + number + "/comments?per_page=100") : [];
    const text = String(issue.body || "");
    const description = text.split("\n").filter((l) => l.startsWith("> ")).map((l) => l.slice(2)).join("\n").replace(/^\(no description\)$/, "");
    const env2 = {}; for (const m of text.matchAll(/^\| ([^|\n]+?) \| (.*?) \|$/gm)) if (m[1] !== "---" && m[1].trim()) env2[m[1].trim()] = m[2].replace(/\\\|/g, "|").replace(/\u200b/g, "");
    const logs = [], thread = [];
    for (const c of comments) {
      const body = String(c.body || "");
      if (body.startsWith(DETAIL)) { const sum = /<summary>([\s\S]*?)<\/summary>/.exec(body); logs.push({ title: sum ? sum[1] : "Details", text: unfence(body).slice(0, 70000) }); continue; }
      thread.push({ id: c.id, author: (c.user && c.user.login) || "?", bot: !!(c.user && c.user.type === "Bot"), staff: isReply(c), created: c.created_at, url: c.html_url, text: String(body).replace(/<!--[\s\S]*?-->/g, "").trim().slice(0, 4000) });
    }
    const dlg = /<summary>Dialogs on the screen<\/summary>[\s\S]*?```[^\n]*\n([\s\S]*?)\n```/.exec(text);
    if (dlg) logs.unshift({ title: "Dialogs on the screen", text: dlg[1] });
    const shotM = /!\[screenshot\]\(https:\/\/[^/)]+(\/shot\/[0-9a-f-]+\.jpg)\)/.exec(text);
    const c = await env.RATE.get("contact:" + number);
    const names = (issue.labels || []).map((l) => String(l.name || l));
    return answer(200, { ok: true, number, title: String(issue.title || "").replace(/^\[Report\]\s*/, ""), state: issue.state, reason: issue.state_reason || "", url: issue.html_url, created: issue.created_at,
      labels: names, cats: names.filter((n) => /^report: /.test(n)).map((n) => n.slice(8)).filter((n) => CATEGORIES[n]), description, screenshot: shotM ? shotM[1] : "", environment: env2, logs, comments: thread, contact: c ? JSON.parse(c) : null });
  } catch (e) { return answer(502, { ok: false, error: "could not read the report" }); }
}
const FLAG_LABELS = ["game-related"];   // set by hand when the assessment says the fault is in the game (a candidate for MXB Runtime Fixes)
async function adminChange(request, env, number, what) {
  const bad = await adminCheck(request, env); if (bad) return bad;
  let input; try { input = await request.json(); } catch (e) { return answer(400, { ok: false, error: "not JSON" }); }
  try {
    const issue = await github(env, "GET", "/issues/" + number);
    if (issue.pull_request || !(issue.labels || []).some((l) => (l.name || l) === "report")) return answer(404, { ok: false, error: "not a report" });
    if (what === "state") {
      if (input.state !== "open" && input.state !== "closed") return answer(400, { ok: false, error: "state: open or closed" });
      await github(env, "PATCH", "/issues/" + number, input.state === "closed" ? { state: "closed", state_reason: input.reason === "not_planned" ? "not_planned" : "completed" } : { state: "open" });
      await event(env, "report " + (input.state === "closed" ? "closed" : "reopened"), "#" + number);
    } else if (what === "comment") {
      const text = typeof input.text === "string" ? input.text.replace(/\r/g, "").trim().slice(0, 6000) : "";
      if (!text) return answer(400, { ok: false, error: "empty reply" });
      await github(env, "POST", "/issues/" + number + "/comments", { body: text });
      await event(env, "reply sent", "#" + number);
    } else {
      if (!FLAG_LABELS.includes(input.label) || typeof input.on !== "boolean") return answer(400, { ok: false, error: "label: game-related" });
      if (input.on) await github(env, "POST", "/issues/" + number + "/labels", { labels: [input.label] });
      else { try { await github(env, "DELETE", "/issues/" + number + "/labels/" + input.label, {}); } catch (e) { /* not set */ } }
      await event(env, "label " + (input.on ? "set" : "removed"), "#" + number + " " + input.label);
    }
    return answer(200, { ok: true });
  } catch (e) { return answer(502, { ok: false, error: "GitHub did not accept the change" }); }
}
const ADMIN_PAGE = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>MXB-UI reports - admin</title>
<style>
:root{color-scheme:dark;--bg:#080a0e;--fg:#f3f5f8;--mut:#9aa4b2;--line:#222831;--card:#0d1015;--acc:#ff5a4d;--accbg:#2a1614;--ok:#3ddc84;--blue:#4aa3ff;--warn:#f0b13c;--chip:#151a21;--hov:#11151b;--tile:#141920}
@media (prefers-color-scheme:light){:root{color-scheme:light;--bg:#f1f3f6;--fg:#141820;--mut:#5f6874;--line:#d9dde3;--card:#fff;--acc:#d63a2c;--accbg:#fdeceb;--ok:#1f9d58;--blue:#1f6fd1;--warn:#b7791f;--chip:#eef0f3;--hov:#f6f7f9;--tile:#eef0f3}}
*{box-sizing:border-box}[hidden]{display:none!important}
html,body{height:100%}*{scrollbar-width:thin;scrollbar-color:var(--line) transparent}::-webkit-scrollbar{width:10px;height:10px}::-webkit-scrollbar-track{background:transparent}::-webkit-scrollbar-thumb{background:var(--line);border-radius:6px;border:2px solid transparent;background-clip:content-box}::-webkit-scrollbar-thumb:hover{background:var(--mut);background-clip:content-box;border:2px solid transparent}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 "Inter",system-ui,"Segoe UI",Arial,sans-serif;display:flex;flex-direction:column}
svg{width:1em;height:1em;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round;flex:none;vertical-align:-.14em}
button{font:inherit;color:inherit}
header{display:flex;align-items:center;gap:6px;height:58px;padding:0 20px;border-bottom:1px solid var(--line);flex:none}
.logo{display:flex;align-items:center;gap:8px;font-weight:800;font-style:italic;font-size:22px;margin-right:22px}.logo svg{width:30px;height:20px;stroke:none;fill:var(--acc)}
.nav{display:flex;height:100%}.nav button{display:flex;align-items:center;gap:10px;padding:0 18px;background:none;border:0;border-bottom:3px solid transparent;color:var(--mut);cursor:pointer;font-size:16px}.nav button.on{color:var(--fg);font-weight:600;border-bottom-color:var(--acc)}.nav svg{font-size:20px}
.sp{flex:1}.sync{display:flex;align-items:center;gap:8px;color:var(--fg);font-size:14px}.sync i{width:8px;height:8px;border-radius:50%;background:var(--ok)}
.ib{width:38px;height:38px;display:inline-flex;align-items:center;justify-content:center;border:0;background:none;border-radius:8px;cursor:pointer;font-size:20px}.ib:hover{background:var(--hov)}
.av{width:36px;height:36px;border-radius:50%;background:var(--chip);border:1px solid var(--line);font-weight:700;cursor:pointer}
.menu{position:absolute;z-index:30;background:var(--card);border:1px solid var(--line);border-radius:10px;padding:6px;min-width:190px;box-shadow:0 12px 32px #0008}.menu button,.menu label{display:flex;align-items:center;gap:10px;width:100%;padding:8px 10px;border:0;background:none;border-radius:6px;text-align:left;cursor:pointer}.menu button:hover,.menu label:hover{background:var(--hov)}.menu h4{margin:8px 10px 4px;font-size:11px;text-transform:uppercase;letter-spacing:.06em;color:var(--mut)}
main{flex:1;min-height:0;display:flex}
.inbox{flex:1;display:grid;grid-template-columns:minmax(340px,540px) minmax(0,1fr);min-height:0}
.left{display:flex;flex-direction:column;min-height:0;border-right:1px solid var(--line);padding:22px 18px 0 18px}
.lh{display:flex;align-items:center;gap:10px}.lh h1{margin:0;font-size:32px;font-weight:700}.lh .cnt{color:var(--mut);font-size:20px;font-weight:600;margin-top:6px}.lh .sp{flex:1}
.search{display:flex;align-items:center;gap:10px;border:1px solid var(--line);background:var(--card);border-radius:10px;padding:0 12px;margin:16px 0 4px}.search input{flex:1;min-width:0;background:none;border:0;color:var(--fg);font:inherit;padding:11px 0;outline:0;font-size:16px}.search:focus-within{border-color:var(--acc)}.search kbd{border:1px solid var(--line);border-radius:5px;padding:0 7px;color:var(--mut);font:13px ui-monospace,monospace}
.tabs{display:flex;gap:6px;border-bottom:1px solid var(--line);margin:8px 0 8px}.tabs button{background:none;border:0;border-bottom:3px solid transparent;padding:12px 14px 10px;cursor:pointer;color:var(--mut);font-size:16px;margin-bottom:-1px}.tabs button b{font-weight:600;margin-left:6px}.tabs button.on{color:var(--fg);font-weight:700;border-bottom-color:var(--acc)}
.list{flex:1;min-height:0;overflow-y:auto;margin:0 -8px;padding:0 8px}
.it{display:flex;align-items:center;gap:14px;padding:10px 12px;border-radius:10px;cursor:pointer;border-left:3px solid transparent;margin-bottom:2px}.it:hover{background:var(--hov)}.it.sel{background:var(--accbg);border-left-color:var(--acc)}
.tile{width:46px;height:46px;border-radius:10px;background:var(--tile);display:flex;align-items:center;justify-content:center;font-size:24px;color:var(--mut);flex:none}.tile.c-crash{color:var(--acc);background:var(--accbg)}.tile.c-other{color:var(--warn)}.tile.c-display,.tile.c-players{color:var(--blue)}
.it .tx{flex:1;min-width:0}.it .t{font-weight:650;font-size:17px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.it .s{color:var(--mut);font-size:14px;display:flex;gap:6px;align-items:center;white-space:nowrap}.it .tm{color:var(--mut);font-size:14px;align-self:flex-start;margin-top:4px}
.it.closed .t{color:var(--mut);font-weight:500}
.pg{display:flex;align-items:center;justify-content:space-between;padding:14px 4px;color:var(--mut);border-top:1px solid var(--line);margin:0 -4px}
.right{min-width:0;min-height:0;display:flex;flex-direction:column}
.rs{flex:1;overflow-y:auto;padding:22px 28px 16px}
.empty{flex:1;display:flex;align-items:center;justify-content:center;color:var(--mut);flex-direction:column;gap:8px;font-size:17px}.empty svg{font-size:40px;opacity:.5}
.bc{display:flex;align-items:center;gap:10px;color:var(--mut);font-size:16px}.bc b{color:var(--fg);font-weight:700}.bc .sp{flex:1}.bc a{color:var(--fg);text-decoration:none;display:flex;gap:8px;align-items:center}
h2.ttl{margin:10px 0 8px;font-size:38px;line-height:1.15;font-weight:700;letter-spacing:-.01em;overflow-wrap:anywhere}
.meta{display:flex;align-items:center;gap:0 20px;flex-wrap:wrap;color:var(--mut);font-size:16px}.meta>*{display:inline-flex;align-items:center;gap:8px;padding:4px 0}.meta>*+*{border-left:1px solid var(--line);padding-left:20px}
.meta select{field-sizing:content;background:none;border:0;color:var(--fg);font:inherit;font-weight:700;cursor:pointer;padding:0 2px;outline:0}.meta select option{background:var(--card)}
.dot{width:12px;height:12px;border-radius:50%;background:var(--ok)}.dot.c{background:var(--blue)}.dot.n{background:var(--mut)}
.lbl{padding:1px 12px;border-radius:99px;border:1px solid var(--mut);color:var(--fg);cursor:pointer;background:none;font-size:14px}.lbl.off{color:var(--mut);border-style:dashed}
.dtabs{display:flex;gap:10px;border-bottom:1px solid var(--line);margin:18px 0 6px}.dtabs button{background:none;border:0;border-bottom:3px solid transparent;padding:12px 14px 10px;cursor:pointer;color:var(--mut);font-size:17px;margin-bottom:-1px}.dtabs button.on{color:var(--fg);font-weight:700;border-bottom-color:var(--acc)}.dtabs .bd{display:inline-block;margin-left:8px;padding:0 8px;border-radius:99px;background:var(--chip);font-size:14px;color:var(--fg)}
.sec h3{margin:20px 0 8px;font-size:22px;font-weight:700;display:flex;align-items:center;gap:10px}.sec h3 .sp{flex:1}.sec h3 button{background:none;border:0;color:var(--mut);font-size:15px;font-weight:400;cursor:pointer;display:flex;gap:8px;align-items:center}
.pre{white-space:pre-wrap;overflow-wrap:anywhere}
.grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:14px 20px}@media(max-width:1100px){.grid{grid-template-columns:repeat(2,minmax(0,1fr))}}.grid div small{display:block;color:var(--mut);font-size:14px}.grid div span{display:block;font:20px ui-monospace,Consolas,monospace;overflow-wrap:anywhere}
.stack{border:1px solid var(--line);border-radius:10px;padding:8px;background:var(--card);font:16px ui-monospace,Consolas,monospace}.fr{display:flex;gap:18px;padding:4px 10px;border-radius:6px}.fr b{min-width:15ch}.fr span{color:var(--fg)}.fr.f0{background:var(--accbg)}.fr i{font-style:normal;color:var(--mut)}.fr b{font-weight:400;color:var(--blue)}.fr.ours b{color:var(--ok)}
.more{background:none;border:0;color:var(--mut);cursor:pointer;margin-top:10px;display:flex;gap:8px;align-items:center;padding:4px 0}
.kv{display:grid;grid-template-columns:120px 1fr;gap:4px 12px}.kv span:nth-child(odd){color:var(--mut)}.kv span:nth-child(even){overflow-wrap:anywhere}
.shot{max-width:100%;border-radius:10px;border:1px solid var(--line);cursor:zoom-in}
.lg2{border:1px solid var(--line);border-radius:10px;margin-bottom:10px;overflow:hidden;background:var(--card)}.lg2 summary{cursor:pointer;padding:10px 14px;display:flex;gap:8px;align-items:center}.lg2 summary small{color:var(--mut);margin-left:auto}.lg2 pre{margin:0;padding:12px 14px;max-height:55vh;overflow:auto;background:var(--bg);border-top:1px solid var(--line);font:13px/1.45 ui-monospace,Consolas,monospace;white-space:pre-wrap;overflow-wrap:anywhere}
.cmt{border:1px solid var(--line);border-radius:10px;padding:12px 14px;margin-bottom:10px;background:var(--card)}.cmt.staff{border-color:var(--acc)}.cmt .h{display:flex;gap:8px;align-items:baseline;margin-bottom:4px;font-size:14px;color:var(--mut)}.cmt .h b{color:var(--fg)}.cmt div.x{white-space:pre-wrap;overflow-wrap:anywhere}
textarea{width:100%;resize:vertical;padding:10px 12px;border:1px solid var(--line);border-radius:10px;background:var(--card);color:var(--fg);font:inherit}textarea:focus{outline:2px solid var(--acc);outline-offset:1px}
.rv{display:flex;flex-direction:column;gap:4px;max-width:460px}.chip{display:flex;gap:10px;align-items:baseline;padding:4px 10px;border-radius:8px;background:var(--chip);border:1px solid var(--line);cursor:copy;white-space:nowrap}.chip small{color:var(--mut);font-size:12px;min-width:52px;text-transform:uppercase;letter-spacing:.04em}.chip code{font:14px ui-monospace,Consolas,monospace;overflow:hidden;text-overflow:ellipsis}
.bar{display:flex;align-items:center;gap:12px;padding:14px 28px;border-top:1px solid var(--line);flex:none}.bar .sp{flex:1}
.btn{display:inline-flex;align-items:center;gap:10px;padding:11px 20px;border:1px solid var(--mut);border-radius:10px;background:none;cursor:pointer;font-size:16px}.btn:hover{background:var(--hov)}.btn.p{background:var(--acc);border-color:var(--acc);color:#fff;font-weight:600}.btn.p:hover{filter:brightness(1.08)}.btn:disabled{opacity:.5;cursor:default}
.page{flex:1;min-width:0;overflow-y:auto;padding:24px 28px;scrollbar-gutter:stable}.page>*{max-width:1240px;margin-left:auto;margin-right:auto}.page h1{margin:0 auto 16px;font-size:32px}
.kpis{display:grid;grid-template-columns:repeat(5,1fr);border:1px solid var(--line);border-radius:12px;background:var(--card);padding:14px 0;margin-bottom:16px}.kpi{padding:2px 24px;border-left:1px solid var(--line)}.kpi:first-child{border-left:0}.kpi b{display:block;font-size:30px;line-height:1.1}.kpi span{font-size:15px}
@media(max-width:1000px){.kpis{grid-template-columns:repeat(3,1fr);row-gap:14px}.kpi:nth-child(4){border-left:0}}@media(max-width:560px){.kpis{grid-template-columns:repeat(2,1fr)}.kpi{border-left:0!important}}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:18px 20px;min-width:0;margin-bottom:16px}.card h2{margin:0 0 12px;font-size:22px}
.plot{display:grid;grid-template-columns:30px minmax(0,1fr);grid-template-rows:1fr auto;gap:0 8px;min-height:260px}.yax{display:flex;flex-direction:column;justify-content:space-between;align-items:flex-end;font-size:13px;margin:-8px 0}
.area{position:relative;display:flex;align-items:flex-end;gap:5px;background:repeating-linear-gradient(to top,transparent 0,transparent calc(25% - 1px),var(--line) calc(25% - 1px),var(--line) 25%);border-bottom:1px solid var(--line);border-top:1px solid var(--line)}
.col{flex:1;height:100%;display:flex;justify-content:center;align-items:flex-end;gap:2px;min-width:0}.col .b{width:42%;max-width:22px;background:var(--acc);border-radius:2px 2px 0 0}.col .b.rd{background:var(--mut);opacity:.8}
.xax{grid-column:2;display:flex;gap:5px;font-size:13px;padding-top:8px;min-width:0;overflow:hidden}.xax i{flex:1;text-align:center;font-style:normal;white-space:nowrap;min-width:0}@media(max-width:700px){.xax i:not(:nth-child(2n+1)){visibility:hidden}}
.lg{display:flex;gap:24px;margin-top:12px}.lg span{display:flex;align-items:center;gap:8px}.lg i{width:16px;height:16px;border-radius:3px;background:var(--acc)}.lg i.rd{background:var(--mut)}
.cb{display:flex;align-items:center;gap:12px;margin:8px 0}.cb span:first-child{width:150px;display:flex;gap:8px;align-items:center}.cb .tr{flex:1;height:10px;border-radius:5px;background:var(--chip);overflow:hidden}.cb .tr i{display:block;height:100%;background:var(--acc)}.cb b{width:30px;text-align:right}
table.ev{width:100%;border-collapse:collapse}table.ev td{padding:10px 8px;border-bottom:1px solid var(--line)}table.ev td:first-child{width:110px;color:var(--mut);font-variant-numeric:tabular-nums;white-space:nowrap}
.login{max-width:520px;margin:12vh auto 0;padding:22px;background:var(--card);border:1px solid var(--line);border-radius:12px;width:calc(100% - 32px)}.login h2{margin:0 0 12px;font-size:20px}form{display:flex;gap:8px;flex-wrap:wrap}.login input{flex:1;min-width:200px;padding:10px 12px;border:1px solid var(--line);border-radius:8px;background:var(--bg);color:var(--fg);font:inherit}.login input:focus{outline:2px solid var(--acc);outline-offset:1px}.err{color:var(--acc);margin:10px 0 0}
.back{display:none}.bc a{white-space:nowrap}.btn{white-space:nowrap}
@media(max-width:900px){.inbox{grid-template-columns:minmax(0,1fr)}.right{display:none}.inbox.det .left{display:none}.inbox.det .right{display:flex}.back{display:inline-flex}.rs{padding:16px}.gt{display:none}.dtabs{gap:0}.dtabs button{padding:12px 10px 10px;font-size:15px;white-space:nowrap}.btn{padding:10px 14px}.bar{padding:12px 16px}h2.ttl{font-size:28px}header{padding:0 10px;overflow-x:auto}.logo{margin-right:6px}.logo span,.sync b{display:none}.nav button{padding:0 10px}.nav button span{display:none}}
</style>
<header><div class="logo"><svg viewBox="0 0 30 20"><path d="M7 0h5L5 20H0zM18 0h5l-7 20h-5zM29 0h5l-7 20h-5z" transform="translate(-4 0) scale(.9 1)"/></svg><span>MXB-UI</span></div>
<nav class="nav" id="nav" hidden></nav><div class="sp"></div><div class="sync" id="sync" hidden><i></i><b id="upd"></b></div><button class="ib" id="rf" title="Refresh" hidden></button>
<div style="position:relative"><button class="av" id="av" hidden>D</button><div class="menu" id="um" hidden style="right:0;top:44px"><button id="out">Log out</button></div></div></header>
<main>
<div class="login" id="login"><h2>Admin login</h2><form id="f"><input id="pw" type="password" autocomplete="current-password" placeholder="Admin password" autofocus><button class="btn p">Log in</button></form><p class="err" id="msg"></p></div>
<div class="inbox" id="inbox" hidden>
<section class="left"><div class="lh"><h1>Reports</h1><span class="cnt" id="cnt"></span><span class="sp"></span><div style="position:relative"><button class="ib" id="fb" title="Filters"></button><div class="menu" id="fl" hidden style="right:0;top:44px"></div></div></div>
<label class="search"><span id="sic"></span><input id="q" placeholder="Search reports"><kbd>/</kbd></label>
<div class="tabs" id="tabs"></div><div class="list" id="list"></div><div class="pg"><span id="info"></span><span><button class="ib" id="pv"></button><button class="ib" id="nx"></button></span></div></section>
<section class="right" id="right"></section></div>
<div class="page" id="ana" hidden></div><div class="page" id="log" hidden></div>
</main>
<script>
var OURS=/^(mxbui_core|tracktalk_core|mxb_htmlui|mxb_tracktalk)/i,LAST="",KEY="mxbui-admin",tok="",timer=0,D=null,tab="all",page=1,PER=8,cats={},contactOnly=false,cur=0,dtab="ov",view="inbox",DET=null,stackAll=false;try{tok=sessionStorage.getItem(KEY)||""}catch(e){}
var IC={open:'<circle cx="12" cy="12" r="9"/><path d="M12 7.500v5.500M12 16.500v.1"/>',closed:'<circle cx="12" cy="12" r="9"/><path d="M8 12.500l3 3 5-6"/>',
crash:'<path d="M13 2L4 14h7l-1 8 9-12h-7z"/>',display:'<rect x="3" y="4" width="18" height="12" rx="2"/><path d="M8 20h8M12 16v4"/>',input:'<rect x="2" y="7" width="20" height="11" rx="5"/><path d="M7 10v5M4.500 12.500h5M16 11.500h.1M18.500 13.500h.1"/>',
sound:'<path d="M4 9v6h4l5 4V5L8 9zM16.500 8.500a5 5 0 0 1 0 7M19 6a8.500 8.500 0 0 1 0 12"/>',chat:'<path d="M4 5h16v11H9l-5 4z"/>',players:'<path d="M12 21s7-6.200 7-11.500A7 7 0 0 0 5 9.500C5 14.800 12 21 12 21z"/><circle cx="12" cy="9.500" r="2.500"/>',
menu:'<path d="M4 7h10M18 7h2M4 17h2M10 17h10M14 4v6M6 14v6"/>',performance:'<path d="M4 18a8 8 0 1 1 16 0M12 18l4-6"/>',other:'<path d="M12 3l9 5-9 5-9-5zM3 13l9 5 9-5M3 17.500l9 5 9-5"/>',
eye:'<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>',ext:'<path d="M14 4h6v6M20 4l-9 9M18 14v6H4V6h6"/>',lock:'<rect x="5" y="11" width="14" height="9" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/>',chev:'<path d="M15 6l-6 6 6 6"/>',chevr:'<path d="M9 6l6 6-6 6"/>',
inbox:'<path d="M3 13l3-8h12l3 8v6H3zM3 13h5l1 3h6l1-3h5"/>',ana:'<path d="M5 20V11M12 20V5M19 20v-7"/>',evl:'<path d="M4 6h16M4 12h16M4 18h16"/>',ref:'<path d="M20 12a8 8 0 1 1-2.600-5.900M20 4v5h-5"/>',
filt:'<path d="M4 7h10M18 7h2M4 17h2M10 17h10M14 4v6M6 14v6"/>',search:'<circle cx="11" cy="11" r="7"/><path d="M20 20l-4-4"/>',cm:'<path d="M4 5h16v11H9l-5 4z"/>',clock:'<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>',copy:'<rect x="9" y="9" width="11" height="11" rx="2"/><path d="M5 15V6a2 2 0 0 1 2-2h9"/>',
gh:'<path d="M9 19c-4 1.500-4-2-6-2.500M15 21v-3.500c0-1 .1-1.400-.5-2 2.800-.3 5.500-1.400 5.500-6a4.600 4.600 0 0 0-1.300-3.200 4.200 4.200 0 0 0-.1-3.200s-1.100-.3-3.500 1.300a12 12 0 0 0-6.200 0C6.500 2.800 5.400 3.100 5.400 3.100a4.200 4.200 0 0 0-.1 3.200A4.600 4.600 0 0 0 4 9.500c0 4.600 2.700 5.700 5.500 6-.6.600-.6 1.200-.5 2V21"/>',dots:'<circle cx="5" cy="12" r="1"/><circle cx="12" cy="12" r="1"/><circle cx="19" cy="12" r="1"/>',back:'<path d="M15 6l-6 6 6 6"/>',plus:'<path d="M12 5v14M5 12h14"/>'};
var CN={display:"Graphics",input:"Controls / pad",sound:"Sound",chat:"Chat",players:"Players / map",menu:"Menus",crash:"Crash / freeze",performance:"Slow / stutters",other:"Other"};
function ic(n){return'<svg viewBox="0 0 24 24">'+IC[n]+'</svg>'}
function $(i){return document.getElementById(i)}
function el(t,c,x){var e=document.createElement(t);if(c)e.className=c;if(x!=null)e.textContent=String(x);return e}
function pad(n){return(n<10?"0":"")+n}
function ago(iso,long){var s=Math.max(0,(Date.now()-new Date(iso))/1000);if(long){if(s<90)return"just now";if(s<5400)return Math.round(s/60)+" min ago";if(s<129600)return Math.round(s/3600)+"h ago";return Math.round(s/86400)+"d ago"}if(s<90)return"now";if(s<5400)return Math.round(s/60)+"m";if(s<129600)return Math.round(s/3600)+"h";return Math.round(s/86400)+"d"}
function mon(d){return["Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"][+d.slice(5,7)-1]+" "+d.slice(8,10)}
function chip(l,t){var c=el("span","chip");c.appendChild(el("small",0,l));c.appendChild(el("code",0,t));c.title="Click to copy";c.addEventListener("click",function(){try{navigator.clipboard.writeText(t)}catch(e){}c.style.borderColor="var(--ok)"});return c}
function copy(t,btn){try{navigator.clipboard.writeText(t)}catch(e){}if(btn){var o=btn.innerHTML;btn.textContent="Copied";setTimeout(function(){btn.innerHTML=o},1200)}}
function api(path,opt){opt=opt||{};opt.headers={authorization:"Bearer "+tok,"content-type":"application/json"};opt.cache="no-store";return fetch(path,opt).then(function(r){return r.json().then(function(j){return[r.status,j]})})}
function show(on){$("login").hidden=on;$("nav").hidden=!on;$("sync").hidden=!on;$("rf").hidden=!on;$("av").hidden=!on;if(!on){$("inbox").hidden=true;$("ana").hidden=true;$("log").hidden=true}else setView(view)}
function setView(v){view=v;if(D)setTimeout(lazy,0);$("inbox").hidden=v!=="inbox";$("ana").hidden=v!=="ana";$("log").hidden=v!=="log";[].forEach.call($("nav").children,function(b){b.classList.toggle("on",b.dataset.v===v)})}
function drawNav(){var n=$("nav");n.textContent="";[["inbox","Inbox","inbox"],["ana","Analytics","ana"],["log","Event log","evl"]].forEach(function(x){var b=el("button");b.dataset.v=x[0];b.innerHTML=ic(x[2])+"<span>"+x[1]+"</span>";b.addEventListener("click",function(){setView(x[0]);location.hash=x[0]==="inbox"?(cur?"#"+cur:""):"#"+x[0]});n.appendChild(b)});setView(view)}
function list(){
  var q=$("q").value.trim().toLowerCase(),r=D.reports.filter(function(x){
    if(tab!=="all"&&x.state!==tab)return false;if(contactOnly&&!x.contact)return false;
    var on=Object.keys(cats).filter(function(k){return cats[k]});if(on.length&&!on.some(function(k){return x.cats.indexOf(k)>=0}))return false;
    return!q||(x.title+" #"+x.number+" "+x.cats.join(" ")).toLowerCase().indexOf(q)>=0});return r}
function drawTabs(){var t=$("tabs");t.textContent="";var n=D.reports,o=n.filter(function(x){return x.state==="open"}).length;
  [["all","All",n.length],["open","Open",o],["closed","Closed",n.length-o]].forEach(function(x){var b=el("button",tab===x[0]?"on":"");b.innerHTML=x[1]+"<b>"+x[2]+"</b>";b.addEventListener("click",function(){tab=x[0];page=1;drawTabs();drawList()});t.appendChild(b)});$("cnt").textContent=n.length}
function drawList(){
  var r=list(),pages=Math.max(1,Math.ceil(r.length/PER));if(page>pages)page=pages;var from=(page-1)*PER,rows=r.slice(from,from+PER),l=$("list");l.textContent="";
  if(!rows.length)l.appendChild(el("p","mut","No reports match.")).style.cssText="color:var(--mut);padding:18px 8px";
  rows.forEach(function(x){var k=x.cats[0]||"other",it=el("div","it"+(x.number===cur?" sel":"")+(x.state==="closed"?" closed":""));
    it.innerHTML='<div class="tile c-'+k+'">'+ic(k)+'</div><div class="tx"><div class="t"></div><div class="s"></div></div><div class="tm"></div>';
    it.querySelector(".t").textContent=x.title;it.querySelector(".s").innerHTML="#"+x.number+" \\u00b7 "+(CN[k]||"Other")+" \\u00b7 "+ic("cm")+" "+x.comments+(x.contact?" \\u00b7 "+ic("lock"):"");it.querySelector(".tm").textContent=ago(x.created);
    it.addEventListener("click",function(){openReport(x.number)});l.appendChild(it)});
  $("info").textContent=r.length?(from+1)+"\\u2013"+(from+rows.length)+" of "+r.length:"0 of 0";$("pv").disabled=page<=1;$("nx").disabled=page>=pages}
function drawFilters(){var f=$("fl");f.textContent="";f.appendChild(el("h4",0,"Category"));
  Object.keys(CN).forEach(function(k){var l=el("label"),c=el("input");c.type="checkbox";c.checked=!!cats[k];c.addEventListener("change",function(){cats[k]=c.checked;page=1;drawList()});l.appendChild(c);l.appendChild(el("span",0,CN[k]));f.appendChild(l)});
  f.appendChild(el("h4",0,"Contact"));var l=el("label"),c=el("input");c.type="checkbox";c.checked=contactOnly;c.addEventListener("change",function(){contactOnly=c.checked;page=1;drawList()});l.appendChild(c);l.appendChild(el("span",0,"Only with private contact"));f.appendChild(l)}
function openReport(n){cur=n;dtab="ov";stackAll=false;DET=null;location.hash="#"+n;$("inbox").classList.add("det");drawList();drawRight()}
function drawRight(){var R=$("right");R.textContent="";
  if(!cur){var e=el("div","empty");e.innerHTML=ic("inbox")+"<span>Select a report</span>";R.appendChild(e);return}
  var rs=el("div","rs");rs.textContent="Loading ...";R.appendChild(rs);var n=cur;
  api("/admin/api/issue/"+n).then(function(a){if(cur!==n)return;if(a[0]!==200){rs.textContent=(a[1]&&a[1].error)||"Error";return}DET=a[1];drawDetail()}).catch(function(){rs.textContent="No connection."})}
function parseCrash(t){var o={frames:[]},m;String(t||"").split("\\n").forEach(function(l){if(m=/^frame(\\d+)=(.*)$/.exec(l))o.frames[+m[1]]=m[2];else if(m=/^(code|at|access|ours|mxbui|uptime_s|game_build|plugins)=(.*)$/.exec(l))o[m[1]]=m[2]});return o.code||o.frames.length?o:null}
function upt(s){s=+s;if(!(s>=0))return"-";return s>=3600?Math.floor(s/3600)+"h "+Math.floor(s%3600/60)+"m":s>=60?Math.floor(s/60)+"m "+(s%60)+"s":s+"s"}
function setState(state,reason){api("/admin/api/issue/"+cur+"/state",{method:"POST",body:JSON.stringify({state:state,reason:reason})}).then(function(y){if(y[0]===200){load(function(){drawRight()})}else alert((y[1]&&y[1].error)||"Failed")})}
function toggleLabel(){var on=DET.labels.indexOf("game-related")>=0;api("/admin/api/issue/"+cur+"/label",{method:"POST",body:JSON.stringify({label:"game-related",on:!on})}).then(function(y){if(y[0]===200){load(function(){drawRight()})}else alert((y[1]&&y[1].error)||"Failed")})}
function drawDetail(){
  var r=DET,R=$("right");R.textContent="";var cr=parseCrash(r.description),k=r.cats[0]||"other",rs=el("div","rs");
  var bc=el("div","bc");bc.innerHTML='<button class="ib back" id="bk">'+ic("back")+'</button><span>Reports</span><span>/</span><b>#'+r.number+'</b><button class="ib" id="cp" title="Copy link">'+ic("copy")+'</button><span class="sp"></span><a href="'+r.url+'" target="_blank" rel="noopener">'+ic("gh")+'<span class="gt">Open in GitHub</span> '+ic("ext")+'</a><div style="position:relative"><button class="ib" id="dm">'+ic("dots")+'</button><div class="menu" id="dmm" hidden style="right:0;top:42px"></div></div>';rs.appendChild(bc);
  var ttl=cr&&cr.at?"Crash in "+String(cr.at).split("+")[0]:r.title;rs.appendChild(el("h2","ttl",ttl));
  var m=el("div","meta"),closed=r.state==="closed",sel=el("select");[["open","Open"],["done","Closed (done)"],["np","Closed (not planned)"]].forEach(function(o){var op=el("option",0,o[1]);op.value=o[0];sel.appendChild(op)});sel.value=closed?(r.reason==="not_planned"?"np":"done"):"open";
  sel.addEventListener("change",function(){sel.value==="open"?setState("open"):setState("closed",sel.value==="np"?"not_planned":"completed")});
  var s1=el("span");s1.innerHTML='<i class="dot '+(closed?"c":"")+'"></i>';s1.appendChild(sel);m.appendChild(s1);
  var s2=el("span");s2.innerHTML=ic(k);s2.querySelector("svg").style.color=k==="crash"?"var(--acc)":"";s2.appendChild(el("span",0,r.cats.map(function(c){return CN[c]}).join(", ")||"Other"));s2.style.color="var(--fg)";m.appendChild(s2);
  var go=r.labels.indexOf("game-related")>=0,lb=el("button","lbl"+(go?"":" off"),go?"game-related":"+ game-related");lb.title="Fault is in the game (candidate for Runtime Fixes) - sets / removes the GitHub label";lb.addEventListener("click",toggleLabel);var s3=el("span");s3.appendChild(lb);m.appendChild(s3);
  var s4=el("span");s4.innerHTML=ic("clock")+"<span>"+ago(r.created,1)+"</span>";m.appendChild(s4);rs.appendChild(m);
  var tb=el("div","dtabs");[["ov","Overview"],["lg","Crash log"],["ds","Discussion"]].forEach(function(x){var b=el("button",dtab===x[0]?"on":"",x[1]);if(x[0]==="ds"&&r.comments.length){b.appendChild(el("span","bd",r.comments.length))}b.addEventListener("click",function(){dtab=x[0];drawDetail()});tb.appendChild(b)});rs.appendChild(tb);
  var body=el("div","sec");
  if(dtab==="ov"){
    body.appendChild(el("h3",0,"Description"));var first=String(r.description||"").split("\\n").filter(function(l){return l.trim()&&!/^[a-z_0-9]+=/.test(l)})[0];if(cr&&/^Crash report/.test(first||"")){body.appendChild(el("div","pre","MX Bikes crashed while MXB-UI or MXB TrackTalk was running."));var og=el("div","pre",first);og.style.cssText="color:var(--mut);font-size:14px;margin-top:4px";body.appendChild(og)}else body.appendChild(el("div","pre",first||"(no description)"));
    if(cr){body.appendChild(el("h3",0,"Crash details"));var g=el("div","grid");[["Exception",cr.code],["Access",cr.access],["Crashed in",cr.at&&String(cr.at).split("+")[0]],["MXB-UI",cr.mxbui||r.environment["MXB-UI"]],["Uptime",cr.uptime_s!=null?upt(cr.uptime_s):""],["Game build",cr.game_build],["Offset",cr.at&&String(cr.at).split("+")[1]?"+"+String(cr.at).split("+")[1]:""],["Fault location",cr.at?(OURS.test(String(cr.at))?"MXB-UI / TrackTalk":"Game / system"):""],["Our code in stack",cr.ours==="1"?"yes":cr.ours==="0"?"no":""]].filter(function(x){return x[1]}).forEach(function(x){var d=el("div");d.appendChild(el("small",0,x[0]));d.appendChild(el("span",0,x[1]));g.appendChild(d)});body.appendChild(g);
      if(cr.frames.length){var h=el("h3");h.appendChild(el("span",0,"Stack trace"));h.appendChild(el("span","sp"));var cb=el("button");cb.innerHTML=ic("copy")+"Copy";cb.addEventListener("click",function(){copy(cr.frames.join("\\n"),cb)});h.appendChild(cb);body.appendChild(h);
        var st=el("div","stack"),shown=stackAll?cr.frames.length:Math.min(5,cr.frames.length);cr.frames.slice(0,shown).forEach(function(f,i){var p=String(f).split("+"),row=el("div","fr f"+i),o=OURS.test(p[0]);if(o)row.classList.add("ours");row.appendChild(el("i",0,pad(i)));row.appendChild(el("b",0,p[0]));row.appendChild(el("span",0,p[1]?"+"+p[1]:""));st.appendChild(row)});body.appendChild(st);
        if(cr.frames.length>shown){var mb=el("button","more");mb.innerHTML="View all "+cr.frames.length+" frames "+ic("chevr");mb.addEventListener("click",function(){stackAll=true;drawDetail()});body.appendChild(mb)}}}
    if(r.contact){body.appendChild(el("h3",0,"Private contact"));var v=el("div","rv");[["Name",r.contact.name],["GUID",r.contact.guid],["Discord",r.contact.discord]].filter(function(y){return y[1]}).forEach(function(y){v.appendChild(chip(y[0],y[1]))});body.appendChild(v)}
    var ks=Object.keys(r.environment);if(ks.length){body.appendChild(el("h3",0,"Environment"));var kv=el("div","kv");ks.forEach(function(x){kv.appendChild(el("span",0,x));kv.appendChild(el("span",0,r.environment[x]))});body.appendChild(kv)}
    if(r.screenshot){body.appendChild(el("h3",0,"Screenshot"));var im=el("img","shot");im.src=r.screenshot;im.alt="Screenshot of the game";im.addEventListener("click",function(){window.open(r.screenshot,"_blank")});body.appendChild(im)}
  }else if(dtab==="lg"){
    if(!r.logs.length)body.appendChild(el("p","mut","No log was sent with this report.")).style.cssText="color:var(--mut)";
    r.logs.forEach(function(x,i){var d=el("details","lg2"),s=el("summary",0,x.title);s.appendChild(el("small",0,x.text.length+" characters"));d.appendChild(s);if(i===r.logs.length-1&&/^Log/.test(x.title)||r.logs.length===1)d.open=true;d.appendChild(el("pre",0,x.text));body.appendChild(d)});
  }else{
    if(!r.comments.length)body.appendChild(el("p","mut","No comments yet.")).style.cssText="color:var(--mut);margin-top:16px";
    r.comments.forEach(function(c){var d=el("div","cmt"+(c.staff?" staff":"")),h=el("div","h");h.appendChild(el("b",0,c.author+(c.bot?" [bot]":"")));h.appendChild(el("span",0,(c.staff?"developer \\u00b7 ":"")+ago(c.created,1)));d.appendChild(h);d.appendChild(el("div","x",c.text));body.appendChild(d)});
    var ta=el("textarea");ta.id="rt";ta.rows=4;ta.placeholder="Public comment under the issue - the player sees it in My Reports. Do not write anything private.";ta.style.marginTop="14px";body.appendChild(ta);
    var sr=el("button","btn p","Send reply"),sm=el("span");sr.style.marginTop="10px";sm.style.cssText="margin-left:10px;color:var(--mut)";sr.addEventListener("click",function(){if(!ta.value.trim())return;sr.disabled=true;sm.textContent="Sending ...";api("/admin/api/issue/"+r.number+"/comment",{method:"POST",body:JSON.stringify({text:ta.value})}).then(function(y){if(y[0]===200){load(function(){openReport(r.number);dtab="ds";drawRight()})}else{sr.disabled=false;sm.textContent=(y[1]&&y[1].error)||"Failed"}})});body.appendChild(sr);body.appendChild(sm)}
  rs.appendChild(body);R.appendChild(rs);
  var bar=el("div","bar"),ac=el("button","btn");ac.innerHTML=ic("cm")+"Add comment";ac.addEventListener("click",function(){dtab="ds";drawDetail();var t=$("rt");if(t)t.focus()});bar.appendChild(ac);bar.appendChild(el("span","sp"));
  var cl=el("button","btn p");if(closed){cl.innerHTML=ic("open")+"Reopen";cl.addEventListener("click",function(){setState("open")})}else{cl.innerHTML=ic("closed")+"Close as completed";cl.addEventListener("click",function(){setState("closed","completed")})}bar.appendChild(cl);R.appendChild(bar);
  $("bk").addEventListener("click",function(){cur=0;location.hash="";$("inbox").classList.remove("det");drawList()});$("cp").addEventListener("click",function(){copy(location.origin+"/admin#"+r.number,$("cp"))});
  var dm=$("dmm");dm.textContent="";[["Copy GitHub link",function(){copy(r.url)}],["Reload",function(){drawRight()}]].forEach(function(x){var b=el("button",0,x[0]);b.addEventListener("click",function(){dm.hidden=true;x[1]()});dm.appendChild(b)});$("dm").addEventListener("click",function(e){e.stopPropagation();dm.hidden=!dm.hidden})}
function drawAna(){var a=$("ana");a.textContent="";a.appendChild(el("h1",0,"Analytics"));var j=D,st=j.stats.map(function(s){var o={};for(var k in s)o[k]=s[k];var rs=j.reports.filter(function(r){return String(r.created).slice(0,10)===s.day});o.reports=Math.max(o.reports||0,rs.length);o.contacts=Math.max(o.contacts||0,rs.filter(function(r){return r.contact}).length);return o});
  var sum=function(f,n){return st.slice(0,n).reduce(function(x,s){return x+(s[f]||0)},0)},kp=el("div","kpis");
  function kpi(b,t){var k=el("div","kpi");k.appendChild(el("b",0,b));k.appendChild(el("span",0,t));kp.appendChild(k)}
  kpi(sum("reports",1),"Reports today");kpi(sum("reports",7),"Last 7 days");kpi(sum("contacts",7),"With contact \\u00b7 7 days");kpi(sum("mine",1)+sum("public",1),"Plugin checks today");kpi(j.reports.filter(function(r){return r.state==="open"}).length,"Open in latest "+j.reports.length);a.appendChild(kp);
  var c=el("div","card");c.innerHTML='<h2>Activity \\u00b7 Last 14 days (UTC)</h2><div class="plot"><div class="yax" id="yax"></div><div class="area" id="chart"></div><div class="xax" id="xax"></div></div><div class="lg"><span><i></i>Reports</span><span><i class="rd"></i>Plugin checks</span></div>';a.appendChild(c);
  var days=st.slice().reverse(),mx=Math.max(4,Math.max.apply(null,days.map(function(s){return Math.max(s.reports||0,(s.mine||0)+(s.public||0))})));mx=Math.ceil(mx/4)*4;
  [4,3,2,1,0].forEach(function(i){$("yax").appendChild(el("span",0,mx/4*i))});
  days.forEach(function(s){var rd=(s.mine||0)+(s.public||0),cl=el("div","col");cl.title=s.day+": "+(s.reports||0)+" reports, "+(s.mine||0)+" mailbox checks, "+(s.public||0)+" list checks";var b1=el("div","b"),b2=el("div","b rd");b1.style.height=(s.reports||0)/mx*100+"%";b2.style.height=rd/mx*100+"%";cl.appendChild(b1);cl.appendChild(b2);$("chart").appendChild(cl);$("xax").appendChild(el("i",0,mon(s.day)))});
  var cc=el("div","card");cc.appendChild(el("h2",0,"Reports by category (latest "+j.reports.length+")"));var cnt={};j.reports.forEach(function(r){var k=r.cats[0]||"other";cnt[k]=(cnt[k]||0)+1});var top=Math.max(1,Math.max.apply(null,Object.keys(cnt).map(function(k){return cnt[k]})));
  Object.keys(cnt).sort(function(x,y){return cnt[y]-cnt[x]}).forEach(function(k){var row=el("div","cb");row.innerHTML="<span>"+ic(k)+" "+CN[k]+'</span><span class="tr"><i style="width:'+Math.round(cnt[k]/top*100)+'%"></i></span><b>'+cnt[k]+"</b>";cc.appendChild(row)});a.appendChild(cc)}
var LF="all";
function drawLog(){var a=$("log");a.textContent="";a.appendChild(el("h1",0,"Event log"));var ev=[];
  D.events.forEach(function(e){ev.push({t:e.t,ev:e.ev,info:e.info,k:/failed|error/i.test(e.ev)?"err":/^report/i.test(e.ev)?"rep":"adm"})});
  var seen={};D.events.forEach(function(e){var m=/^#(\d+)/.exec(e.info||"");if(m&&/^report received/i.test(e.ev))seen[m[1]]=1});
  D.reports.forEach(function(r){if(!seen[r.number])ev.push({t:r.created,ev:"report received",info:"#"+r.number+" \u00b7 "+CN[r.cats[0]||"other"],k:"rep"});if(r.closed)ev.push({t:r.closed,ev:"report closed",info:"#"+r.number,k:"rep"})});
  ev.sort(function(x,y){return new Date(y.t)-new Date(x.t)});
  var fb=el("div","tabs");[["all","All"],["rep","Reports"],["adm","Admin"],["err","Errors"]].forEach(function(x){var b=el("button",LF===x[0]?"on":"",x[1]);b.addEventListener("click",function(){LF=x[0];drawLog()});fb.appendChild(b)});a.appendChild(fb);
  var c=el("div","card"),t=el("table","ev"),day="",n=0;ev.filter(function(e){return LF==="all"||e.k===LF}).slice(0,200).forEach(function(e){var d=new Date(e.t),dk=String(e.t).slice(0,10);n++;
    if(dk!==day){day=dk;var h=el("tr"),th=el("td",0,mon(dk)+(dk===new Date().toISOString().slice(0,10)?" \u00b7 today":""));th.colSpan=2;th.style.cssText="font-weight:700;color:var(--fg);padding-top:16px";h.appendChild(th);t.appendChild(h)}
    var tr=el("tr");tr.appendChild(el("td",0,pad(d.getHours())+":"+pad(d.getMinutes())+":"+pad(d.getSeconds())));var td=el("td",0,e.ev.charAt(0).toUpperCase()+e.ev.slice(1)+(e.info?" \u00b7 "+e.info:""));if(e.k==="err")td.style.color="var(--acc)";tr.appendChild(td);t.appendChild(tr)});
  if(!n)c.appendChild(el("p",0,"No events."));c.appendChild(t);a.appendChild(c)}
var ANA=0,LOG=0;function render(j){var n=new Date();$("upd").textContent="Synced "+pad(n.getHours())+":"+pad(n.getMinutes());var sig=JSON.stringify(j);if(sig===LAST&&D)return;LAST=sig;D=j;ANA=LOG=1;drawTabs();drawFilters();drawList();lazy();if(!$("right").firstChild)drawRight()}
function lazy(){if(view==="ana"&&ANA){ANA=0;drawAna()}if(view==="log"&&LOG){LOG=0;drawLog()}}
function load(cb){
  api("/admin/api/overview").then(function(a){
    if(a[0]!==200){tok="";try{sessionStorage.removeItem(KEY)}catch(e){}clearInterval(timer);show(false);$("msg").textContent=a[0]===404?"The admin view is not set up (ADMIN_TOKEN missing or shorter than ${ADMIN_MIN} characters).":a[0]===401?"Wrong password.":(a[1]&&a[1].error)||"Error";return}
    var first=!D;show(true);render(a[1]);if(first)route();if(cb)cb();
  }).catch(function(){$("msg").textContent="No connection."});
}
function route(){var h=location.hash.replace("#","");if(h==="ana"||h==="log"){setView(h)}else if(/^\\d+$/.test(h)){setView("inbox");cur=+h;$("inbox").classList.add("det");dtab="ov";drawList();drawRight()}}
function start(){D=null;load();clearInterval(timer);timer=setInterval(function(){if(!document.hidden)load()},30000)}
$("f").addEventListener("submit",function(e){e.preventDefault();tok=$("pw").value;$("pw").value="";$("msg").textContent="";try{sessionStorage.setItem(KEY,tok)}catch(x){}start()});
$("out").addEventListener("click",function(){tok="";D=null;cur=0;try{sessionStorage.removeItem(KEY)}catch(e){}clearInterval(timer);$("um").hidden=true;show(false)});
$("rf").innerHTML=ic("ref");$("rf").addEventListener("click",function(){load()});$("fb").innerHTML=ic("filt");$("sic").innerHTML=ic("search");$("pv").innerHTML=ic("chev");$("nx").innerHTML=ic("chevr");
$("pv").addEventListener("click",function(){page--;drawList()});$("nx").addEventListener("click",function(){page++;drawList()});
$("q").addEventListener("input",function(){page=1;drawList()});
$("av").addEventListener("click",function(e){e.stopPropagation();$("um").hidden=!$("um").hidden});
$("fb").addEventListener("click",function(e){e.stopPropagation();$("fl").hidden=!$("fl").hidden});
document.addEventListener("click",function(e){if(!$("fl").contains(e.target))$("fl").hidden=true;$("um").hidden=true;var d=$("dmm");if(d)d.hidden=true});
document.addEventListener("keydown",function(e){if(e.key==="/"&&document.activeElement.tagName!=="INPUT"&&document.activeElement.tagName!=="TEXTAREA"&&view==="inbox"){e.preventDefault();$("q").focus()}if(e.key==="Escape"&&cur&&document.activeElement.tagName!=="TEXTAREA"){cur=0;location.hash="";$("inbox").classList.remove("det");drawList();drawRight()}});
window.addEventListener("hashchange",function(){if(D)route()});
drawNav();if(tok)start();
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
