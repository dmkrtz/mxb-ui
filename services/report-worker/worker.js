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
async function adminOverview(request, env) {
  const bad = await adminCheck(request, env); if (bad) return bad;
  try {
    const days = []; for (let i = 0; i < 14; i++) days.push(new Date(Date.now() - i * 86400000).toISOString().slice(0, 10));
    const stats = await Promise.all(days.map(async (d) => ({ day: d, ...JSON.parse((await env.RATE.get("stat:" + d)) || "{}") })));
    const events = JSON.parse((await env.RATE.get("events")) || "[]").filter((e) => e.ev !== "admin view").slice(-60).reverse();
    const list = (await github(env, "GET", "/issues?labels=report&state=all&sort=created&direction=desc&per_page=100")).filter((i) => !i.pull_request);
    const reports = await Promise.all(list.map(async (i) => {
      const c = await env.RATE.get("contact:" + i.number);
      const names = (i.labels || []).map((l) => String(l.name || l));
      const cats = names.filter((n) => /^report: /.test(n)).map((n) => n.slice(8)).filter((n) => CATEGORIES[n]);
      return { number: i.number, title: String(i.title || "").replace(/^\[Report\]\s*/, "").replace(/^[^:]{2,60}:\s+/, "").slice(0, 160), state: i.state, created: i.created_at, comments: i.comments,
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
    return answer(200, { ok: true, number, title: String(issue.title || "").replace(/^\[Report\]\s*/, ""), state: issue.state, url: issue.html_url, created: issue.created_at,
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
:root{color-scheme:dark;--bg:#07090d;--fg:#f3f5f8;--mut:#9aa4b2;--line:#252b34;--card:#0c0f14;--acc:#ff5a4d;--ok:#3ddc84;--blue:#4aa3ff;--warn:#f0b13c;--chip:#151a21;--hov:#11151b}
@media (prefers-color-scheme:light){:root{color-scheme:light;--bg:#eef0f3;--fg:#141820;--mut:#5f6874;--line:#d9dde3;--card:#fff;--acc:#d63a2c;--ok:#1f9d58;--blue:#1f6fd1;--warn:#b7791f;--chip:#eef0f3;--hov:#f6f7f9}}
*{box-sizing:border-box}[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 "Inter",system-ui,"Segoe UI",Arial,sans-serif}
svg{width:1em;height:1em;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round;flex:none;vertical-align:-.14em}
.wrap{max-width:1320px;margin:0 auto;padding:0 16px 40px}
header{border-bottom:1px solid var(--line);margin-bottom:14px}
.top{max-width:1320px;margin:0 auto;padding:12px 16px;display:flex;align-items:center;gap:14px;flex-wrap:wrap}
.logo{display:flex;align-items:center;gap:8px;font-weight:800;font-style:italic;font-size:22px;letter-spacing:-.01em}.logo svg{width:30px;height:20px;stroke:none;fill:var(--acc)}
.sep{width:1px;height:26px;background:var(--line)}.ttl{font-size:20px;font-weight:400}
.pill{display:inline-flex;align-items:center;gap:6px;padding:2px 12px;border:1px solid var(--mut);border-radius:99px;font-size:14px}
.sp{flex:1}.upd{color:var(--mut);font-size:14px;font-variant-numeric:tabular-nums}
.btn{display:inline-flex;align-items:center;gap:8px;padding:8px 16px;border:1px solid var(--mut);border-radius:8px;background:none;color:var(--fg);font:inherit;cursor:pointer}.btn:hover{background:var(--hov)}
.btn.p{background:var(--acc);border-color:var(--acc);color:#fff;font-weight:600}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;min-width:0}
.kpis{display:grid;grid-template-columns:repeat(5,1fr);padding:14px 0;margin-bottom:14px}
.kpi{padding:2px 24px;border-left:1px solid var(--line)}.kpi:first-child{border-left:0}.kpi b{display:block;font-size:30px;line-height:1.1;font-weight:700;font-variant-numeric:tabular-nums}.kpi span{color:var(--fg);font-size:15px}
@media(max-width:1000px){.kpis{grid-template-columns:repeat(3,1fr);row-gap:14px}.kpi:nth-child(4){border-left:0}}
@media(max-width:560px){.kpis{grid-template-columns:repeat(2,1fr)}.kpi{border-left:0!important}}
.rep{padding:18px 0 14px;margin-bottom:14px}
.rh{display:flex;gap:16px 24px;flex-wrap:wrap;align-items:flex-end;padding:0 20px}
.rh h2{margin:0 0 8px;font-size:26px;font-weight:700}.tabs{display:flex;gap:0;align-items:center}
.tab{display:flex;align-items:center;gap:8px;padding:8px 18px 10px;background:none;border:0;border-bottom:3px solid transparent;color:var(--fg);font:inherit;cursor:pointer;border-left:1px solid var(--line)}.tab:first-child{border-left:0;padding-left:12px}
.tab b{font-weight:700}.tab.on{border-bottom-color:var(--acc);font-weight:700}.tab svg{font-size:20px}.tab.o svg{color:var(--ok)}.tab.c svg{color:var(--blue)}
.tools{display:flex;gap:10px;flex-wrap:wrap;margin-left:auto;margin-bottom:8px;position:relative}
.search{display:flex;align-items:center;gap:8px;border:1px solid var(--mut);border-radius:8px;padding:0 12px;min-width:240px}.search input{flex:1;min-width:0;background:none;border:0;color:var(--fg);font:inherit;padding:8px 0;outline:0}.search:focus-within{border-color:var(--acc)}
select.btn{padding-right:10px;appearance:auto}select.btn option{background:var(--card)}
.fl{position:absolute;right:0;top:46px;z-index:6;background:var(--card);border:1px solid var(--line);border-radius:10px;padding:12px 14px;min-width:240px;box-shadow:0 12px 32px #0008}
.fl label{display:flex;align-items:center;gap:8px;padding:3px 0;cursor:pointer}.fl h4{margin:6px 0 4px;font-size:12px;text-transform:uppercase;letter-spacing:.06em;color:var(--mut)}
.scroll{overflow-x:auto;margin-top:2px}table{border-collapse:collapse;width:100%;min-width:860px}
th{text-align:left;font-weight:400;color:var(--fg);padding:10px 12px;border-top:1px solid var(--line);border-bottom:1px solid var(--line);white-space:nowrap}th:first-child,td:first-child{padding-left:20px}th:last-child,td:last-child{padding-right:20px}
td{padding:7px 12px;border-bottom:1px solid var(--line);vertical-align:middle}tr:hover td{background:var(--hov)}
td a{color:var(--fg);font-weight:600;text-underline-offset:3px}.st{display:inline-flex;align-items:center;gap:8px;font-weight:700}.st svg{font-size:20px}.st.open{color:var(--ok)}.st.closed{color:var(--blue)}
.cat{display:flex;align-items:center;gap:10px;white-space:nowrap}.cat svg{font-size:24px}.cat.crash svg{color:var(--acc)}.cat.other svg{color:var(--warn)}.cat.display svg,.cat.players svg{color:var(--blue)}.cat svg{color:var(--mut)}
.ttl2{max-width:420px;overflow:hidden;text-overflow:ellipsis;display:-webkit-box;-webkit-line-clamp:2;-webkit-box-orient:vertical}
.lbl{display:inline-block;margin-left:8px;padding:0 8px;border-radius:99px;border:1px solid var(--mut);font-size:12px;color:var(--mut);white-space:nowrap}
.cm{display:inline-flex;align-items:center;gap:8px}.cm svg{font-size:20px}
.ct{display:flex;align-items:center;gap:10px;color:var(--mut)}.ct .dc{color:#7289da;font-size:24px}.ct .btn{padding:3px 12px;font-size:13px;gap:6px}
.rv{display:flex;flex-direction:column;gap:3px;min-width:220px}.rv .chip{display:flex;gap:8px;align-items:baseline;padding:2px 8px;border-radius:6px;background:var(--chip);border:1px solid var(--line);font-size:12.5px;cursor:copy;white-space:nowrap}.rv small{color:var(--mut);font-size:11px;min-width:46px;text-transform:uppercase;letter-spacing:.04em}.rv code{font:12px ui-monospace,Consolas,monospace}
.pg{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:14px 20px 0;color:var(--fg)}.pn{display:flex;gap:8px}.pn button{min-width:38px;height:36px;border:1px solid var(--line);border-radius:8px;background:none;color:var(--fg);font:inherit;cursor:pointer}.pn button.on{background:var(--acc);border-color:var(--acc);color:#fff;font-weight:700}.pn button:disabled{opacity:.4;cursor:default}
.cols{display:grid;grid-template-columns:minmax(0,1.5fr) minmax(0,1fr);gap:14px}@media(max-width:900px){.cols{grid-template-columns:minmax(0,1fr)}}
.pad{padding:18px 20px}.pad h2{margin:0 0 12px;font-size:24px;font-weight:700}.pad h2 span{font-weight:400}
.plot{display:grid;grid-template-columns:30px minmax(0,1fr);grid-template-rows:1fr auto;gap:0 8px;min-height:230px}
.yax{display:flex;flex-direction:column;justify-content:space-between;align-items:flex-end;font-size:13px;color:var(--fg);font-variant-numeric:tabular-nums;margin:-8px 0}
.area{position:relative;display:flex;align-items:flex-end;gap:5px;background:repeating-linear-gradient(to top,transparent 0,transparent calc(25% - 1px),var(--line) calc(25% - 1px),var(--line) 25%);border-bottom:1px solid var(--line);border-top:1px solid var(--line)}
.col{flex:1;height:100%;display:flex;justify-content:center;align-items:flex-end;gap:2px;min-width:0}.bar{width:42%;max-width:22px;background:var(--acc);border-radius:2px 2px 0 0}.bar.rd{background:var(--mut);opacity:.8}
.none{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;color:var(--mut);pointer-events:none}
.xax{grid-column:2;display:flex;gap:5px;font-size:13px;padding-top:8px;min-width:0;overflow:hidden}.xax i{flex:1;text-align:center;font-style:normal;white-space:nowrap;min-width:0}
@media(max-width:700px){.xax i:not(:nth-child(2n+1)){visibility:hidden}.area,.xax{gap:3px}}
.lg{display:flex;gap:24px;margin-top:12px}.lg span{display:flex;align-items:center;gap:8px}.lg i{width:16px;height:16px;border-radius:3px;background:var(--acc)}.lg i.rd{background:var(--mut)}
.ev{display:flex;align-items:center;gap:14px;padding:11px 0;border-bottom:1px solid var(--line)}.ev:last-child{border-bottom:0}.dot{width:12px;height:12px;border-radius:50%;background:var(--mut);flex:none}.dot.g{background:var(--ok)}.dot.r{background:var(--acc)}
.ev time{color:var(--fg);font-variant-numeric:tabular-nums;font-size:14px;min-width:42px}.ev span{min-width:0;overflow-wrap:anywhere}
body.dr .wrap{padding-right:min(560px,100%)}@media(max-width:1250px){body.dr .wrap{padding-right:16px}}
.drawer{position:fixed;top:0;right:0;bottom:0;width:min(560px,100%);background:var(--card);border-left:1px solid var(--line);z-index:20;display:flex;flex-direction:column;box-shadow:-16px 0 40px #0006}
.dh{display:flex;gap:10px;align-items:flex-start;padding:16px 18px;border-bottom:1px solid var(--line)}.dh h3{margin:0;font-size:18px;line-height:1.3;flex:1;overflow-wrap:anywhere}.dh .btn{padding:6px 10px}
.db{flex:1;overflow-y:auto;padding:4px 18px 24px}.db h4{margin:18px 0 8px;font-size:12px;text-transform:uppercase;letter-spacing:.07em;color:var(--mut);display:flex;align-items:center;gap:8px}
.meta{display:flex;gap:8px 18px;flex-wrap:wrap;align-items:center;margin-top:14px;color:var(--mut);font-size:14px}.meta .cat{color:var(--fg)}
.desc{white-space:pre-wrap;overflow-wrap:anywhere;background:var(--chip);border:1px solid var(--line);border-radius:8px;padding:10px 12px}
.kv{display:grid;grid-template-columns:110px 1fr;gap:4px 12px;font-size:14px}.kv span:nth-child(odd){color:var(--mut)}.kv span:nth-child(even){overflow-wrap:anywhere}
.lg2{border:1px solid var(--line);border-radius:8px;margin-bottom:8px;overflow:hidden}.lg2 summary{cursor:pointer;padding:8px 12px;display:flex;gap:8px;align-items:center}.lg2 summary small{color:var(--mut);margin-left:auto}
.lg2 pre{margin:0;padding:10px 12px;max-height:300px;overflow:auto;background:var(--bg);border-top:1px solid var(--line);font:12px/1.45 ui-monospace,Consolas,monospace;white-space:pre-wrap;overflow-wrap:anywhere}
.cmt{border:1px solid var(--line);border-radius:8px;padding:10px 12px;margin-bottom:8px}.cmt.staff{border-color:var(--acc)}.cmt header{all:unset;display:flex;gap:8px;align-items:baseline;margin-bottom:4px;font-size:13px;color:var(--mut)}.cmt header b{color:var(--fg)}.cmt div{white-space:pre-wrap;overflow-wrap:anywhere}
.shot{max-width:100%;border-radius:8px;border:1px solid var(--line);cursor:zoom-in}textarea.rt{width:100%;resize:vertical;padding:10px 12px;border:1px solid var(--line);border-radius:8px;background:var(--bg);color:var(--fg);font:inherit}textarea.rt:focus{outline:2px solid var(--acc);outline-offset:1px}
.acts{display:flex;gap:8px;flex-wrap:wrap}.btn.d{border-color:var(--ok);color:var(--ok)}.btn.x{border-color:var(--acc);color:var(--acc)}.btn.on{background:var(--chip)}
tr.sel td{background:var(--hov)}tr.sel td:first-child{box-shadow:inset 3px 0 0 var(--acc)}body.dr .xax i:not(:nth-child(2n+1)){visibility:hidden}tbody tr{cursor:pointer}
.login{max-width:520px;margin:12vh auto 0;padding:22px}.login h2{margin:0 0 12px;font-size:20px}form{display:flex;gap:8px;flex-wrap:wrap}
.login input{flex:1;min-width:200px;padding:10px 12px;border:1px solid var(--line);border-radius:8px;background:var(--bg);color:var(--fg);font:inherit}.login input:focus{outline:2px solid var(--acc);outline-offset:1px}.err{color:var(--acc);margin:10px 0 0}
</style>
<header><div class="top"><div class="logo"><svg viewBox="0 0 30 20"><path d="M7 0h5L5 20H0zM18 0h5l-7 20h-5zM29 0h5l-7 20h-5z" transform="translate(-4 0) scale(.9 1)"/></svg>MXB-UI</div><span class="sep"></span><span class="ttl">Reports</span><span class="pill">Admin</span><span class="sp"></span><span class="upd" id="upd"></span><button class="btn" id="rf" hidden><svg viewBox="0 0 24 24"><path d="M20 12a8 8 0 1 1-2.6-5.9M20 4v5h-5"/></svg>Refresh</button><button class="btn" id="out" hidden>Log out</button></div></header>
<div class="wrap">
<div class="card login" id="login"><h2>Admin login</h2><form id="f"><input id="pw" type="password" autocomplete="current-password" placeholder="Admin password" autofocus><button class="btn p">Log in</button></form><p class="err" id="msg"></p></div>
<div id="view" hidden>
<div class="card kpis" id="kpis"></div>
<div class="card rep"><div class="rh"><div><h2>Reports</h2><div class="tabs" id="tabs"></div></div>
<div class="tools"><label class="search"><svg viewBox="0 0 24 24"><circle cx="11" cy="11" r="7"/><path d="M20 20l-4-4"/></svg><input id="q" placeholder="Search reports..."></label>
<button class="btn" id="fb"><svg viewBox="0 0 24 24"><path d="M4 7h10M18 7h2M4 17h2M10 17h10M14 4v6M6 14v6"/></svg>Filters</button>
<select class="btn" id="so"><option value="new">Newest first</option><option value="old">Oldest first</option><option value="rep">Most replies</option></select>
<div class="fl" id="fl" hidden></div></div></div>
<div class="scroll"><table id="tb"></table></div><div class="pg"><span id="info"></span><div class="pn" id="pn"></div></div></div>
<div class="cols"><div class="card pad"><h2>Activity <span>&middot; Last 14 days (UTC)</span></h2><div class="plot"><div class="yax" id="yax"></div><div class="area" id="chart"><div class="none" id="none" hidden>No activity in the last 14 days</div></div><div class="xax" id="xax"></div></div><div class="lg"><span><i></i>Reports</span><span><i class="rd"></i>Plugin checks</span></div></div>
<div class="card pad"><h2>Latest events</h2><div id="events"></div></div></div>
</div></div>
<aside class="drawer" id="dr" hidden><div class="dh"><h3 id="dtitle"></h3><a class="btn" id="dext" target="_blank" rel="noopener" title="Open on GitHub"><svg viewBox="0 0 24 24"><path d="M14 4h6v6M20 4l-9 9M18 14v6H4V6h6"/></svg></a><button class="btn" id="dx" title="Close">\u2715</button></div><div class="db" id="dbody"></div></aside>
<script>
var KEY="mxbui-admin",tok="",timer=0,D=null,tab="all",page=1,PER=8,cats={},contactOnly=false;try{tok=sessionStorage.getItem(KEY)||""}catch(e){}
var IC={open:'<circle cx="12" cy="12" r="9"/><path d="M12 7.5v5.5M12 16.5v.1"/>',closed:'<circle cx="12" cy="12" r="9"/><path d="M8 12.5l3 3 5-6"/>',
crash:'<path d="M13 2L4 14h7l-1 8 9-12h-7z"/>',display:'<rect x="3" y="4" width="18" height="12" rx="2"/><path d="M8 20h8M12 16v4"/>',input:'<rect x="2" y="7" width="20" height="11" rx="5"/><path d="M7 10v5M4.5 12.5h5M16 11.5h.1M18.5 13.5h.1"/>',
sound:'<path d="M4 9v6h4l5 4V5L8 9zM16.5 8.5a5 5 0 0 1 0 7M19 6a8.5 8.5 0 0 1 0 12"/>',chat:'<path d="M4 5h16v11H9l-5 4z"/>',players:'<path d="M12 21s7-6.2 7-11.5A7 7 0 0 0 5 9.5C5 14.800 12 21 12 21z"/><circle cx="12" cy="9.500" r="2.500"/>',
menu:'<path d="M4 7h10M18 7h2M4 17h2M10 17h10M14 4v6M6 14v6"/>',performance:'<path d="M4 18a8 8 0 1 1 16 0M12 18l4-6"/>',other:'<path d="M12 3l9 5-9 5-9-5zM3 13l9 5 9-5M3 17.500l9 5 9-5"/>',
chatb:'<path d="M4 5h16v11H9l-5 4z"/>',eye:'<path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/>',ext:'<path d="M14 4h6v6M20 4l-9 9M18 14v6H4V6h6"/>',lock:'<rect x="5" y="11" width="14" height="9" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/>',chev:'<path d="M15 6l-6 6 6 6"/>',chevr:'<path d="M9 6l6 6-6 6"/>'};
var CN={display:"Graphics",input:"Controls / pad",sound:"Sound",chat:"Chat",players:"Players / map",menu:"Menus / settings",crash:"Crash / freeze",performance:"Slow / stutters",other:"Other"};
function ic(n){return'<svg viewBox="0 0 24 24">'+IC[n]+'</svg>'}
function $(i){return document.getElementById(i)}
function el(t,c,x){var e=document.createElement(t);if(c)e.className=c;if(x!=null)e.textContent=String(x);return e}
function show(on){$("login").hidden=on;$("view").hidden=!on;$("out").hidden=!on;$("rf").hidden=!on}
function ago(iso){var s=Math.max(0,(Date.now()-new Date(iso))/1000);if(s<90)return"just now";if(s<5400)return Math.round(s/60)+"m ago";if(s<129600)return Math.round(s/3600)+"h ago";return Math.round(s/86400)+"d ago"}
function pad(n){return(n<10?"0":"")+n}
function mon(d){return["Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"][+d.slice(5,7)-1]+" "+d.slice(8,10)}
function kpi(b,t){var k=el("div","kpi");k.appendChild(el("b",0,b));k.appendChild(el("span",0,t));$("kpis").appendChild(k)}
function chip(l,t){var c=el("span","chip");c.appendChild(el("small",0,l));c.appendChild(el("code",0,t));c.title="Click to copy";c.addEventListener("click",function(){try{navigator.clipboard.writeText(t)}catch(e){}c.style.borderColor="var(--ok)"});return c}
function list(){
  var q=$("q").value.trim().toLowerCase(),r=D.reports.filter(function(x){
    if(tab!=="all"&&x.state!==tab)return false;if(contactOnly&&!x.contact)return false;
    var on=Object.keys(cats).filter(function(k){return cats[k]});if(on.length&&!on.some(function(k){return x.cats.indexOf(k)>=0}))return false;
    return!q||(x.title+" #"+x.number+" "+x.cats.join(" ")).toLowerCase().indexOf(q)>=0});
  var s=$("so").value;r.sort(function(a,b){return s==="old"?a.number-b.number:s==="rep"?b.comments-a.comments||b.number-a.number:b.number-a.number});return r}
var cur=0;
function closeDrawer(){cur=0;document.body.classList.remove("dr");$("dr").hidden=true;drawTable()}
function api(path,opt){opt=opt||{};opt.headers={authorization:"Bearer "+tok,"content-type":"application/json"};opt.cache="no-store";return fetch(path,opt).then(function(r){return r.json().then(function(j){return[r.status,j]})})}
function openDrawer(n){cur=n;document.body.classList.add("dr");var d=$("dr");d.hidden=false;$("dbody").textContent="Loading ...";$("dtitle").textContent="#"+n;drawTable();
  api("/admin/api/issue/"+n).then(function(a){if(cur!==n)return;if(a[0]!==200){$("dbody").textContent=(a[1]&&a[1].error)||"Error";return}drawDetail(a[1])}).catch(function(){$("dbody").textContent="No connection."})}
function sect(b,t){var h=el("h4",0,t);b.appendChild(h);return h}
function drawDetail(r){
  $("dtitle").textContent="#"+r.number+"  "+r.title;var ext=$("dext");ext.href=r.url;var b=$("dbody");b.textContent="";
  var m=el("div","meta"),k=r.cats[0]||"other";m.innerHTML='<span class="st '+r.state+'">'+ic(r.state)+(r.state==="open"?"Open":"Closed")+'</span><span class="cat '+k+'">'+ic(k)+"<span></span></span>";
  m.querySelector(".cat span").textContent=r.cats.map(function(c){return CN[c]}).join(", ")||"Other";m.appendChild(el("span",0,"Received "+ago(r.created)));if(r.environment["MXB-UI"])m.appendChild(el("span",0,"MXB-UI "+r.environment["MXB-UI"]));
  r.labels.filter(function(l){return l==="game-related"}).forEach(function(l){m.appendChild(el("span","lbl",l))});b.appendChild(m);
  sect(b,"Status");var a=el("div","acts");
  function st(label,icn,cls,body){var x=el("button","btn "+cls);x.innerHTML=ic(icn)+label;x.addEventListener("click",function(){x.disabled=true;api("/admin/api/issue/"+r.number+"/state",{method:"POST",body:JSON.stringify(body)}).then(function(y){if(y[0]===200){load();openDrawer(r.number)}else{x.disabled=false;x.textContent=(y[1]&&y[1].error)||"Failed"}})});a.appendChild(x)}
  if(r.state==="open"){st("Close as done","closed","d",{state:"closed"});st("Close, not planned","closed","",{state:"closed",reason:"not_planned"})}else st("Reopen","open","x",{state:"open"});
  ["game-related"].forEach(function(l){var on=r.labels.indexOf(l)>=0,lb=el("button","btn"+(on?" on":""),(on?"\\u2713 ":"")+l);lb.title="Fault is in the game (candidate for Runtime Fixes) - sets / removes the GitHub label";lb.addEventListener("click",function(){lb.disabled=true;api("/admin/api/issue/"+r.number+"/label",{method:"POST",body:JSON.stringify({label:l,on:!on})}).then(function(){load();openDrawer(r.number)})});a.appendChild(lb)});b.appendChild(a);
  sect(b,"Description");b.appendChild(el("div","desc",r.description||"(no description)"));
  if(r.screenshot){sect(b,"Screenshot");var im=el("img","shot");im.src=r.screenshot;im.alt="Screenshot of the game";im.addEventListener("click",function(){window.open(r.screenshot,"_blank")});b.appendChild(im)}
  if(r.contact){sect(b,"Private contact");var v=el("div","rv");[["Name",r.contact.name],["GUID",r.contact.guid],["Discord",r.contact.discord]].filter(function(y){return y[1]}).forEach(function(y){v.appendChild(chip(y[0],y[1]))});b.appendChild(v)}
  var ks=Object.keys(r.environment);if(ks.length){sect(b,"Environment");var kv=el("div","kv");ks.forEach(function(x){kv.appendChild(el("span",0,x));kv.appendChild(el("span",0,r.environment[x]))});b.appendChild(kv)}
  if(r.logs.length){sect(b,"Crash log, state and dialogs");r.logs.forEach(function(x,i){var d=el("details","lg2"),s=el("summary",0,x.title);s.appendChild(el("small",0,x.text.length+" characters"));d.appendChild(s);if(i===0&&/^Log/.test(x.title)&&r.cats.indexOf("crash")>=0)d.open=true;var pr=el("pre",0,x.text);d.appendChild(pr);b.appendChild(d)})}
  sect(b,"GitHub comments ("+r.comments.length+")");if(!r.comments.length)b.appendChild(el("p","mut","No comments yet."));
  r.comments.forEach(function(c){var d=el("div","cmt"+(c.staff?" staff":"")),h=el("header");h.appendChild(el("b",0,c.author+(c.bot?" [bot]":"")));h.appendChild(el("span",0,(c.staff?"developer \\u00b7 ":"")+ago(c.created)));d.appendChild(h);d.appendChild(el("div",0,c.text));b.appendChild(d)});
  sect(b,"Reply on GitHub");var ta=el("textarea","rt");ta.placeholder="Public comment under the issue - the player sees it in My Reports. Do not write anything private.";ta.rows=4;b.appendChild(ta);
  var sr=el("button","btn p","Send reply"),sm=el("span","mut");sr.style.marginTop="8px";sr.addEventListener("click",function(){if(!ta.value.trim())return;sr.disabled=true;sm.textContent=" Sending ...";api("/admin/api/issue/"+r.number+"/comment",{method:"POST",body:JSON.stringify({text:ta.value})}).then(function(y){if(y[0]===200){load();openDrawer(r.number)}else{sr.disabled=false;sm.textContent=" "+((y[1]&&y[1].error)||"Failed")}})});b.appendChild(sr);b.appendChild(sm);
}
function drawTabs(){var t=$("tabs");t.textContent="";var n=D.reports,o=n.filter(function(x){return x.state==="open"}).length;
  [["all","All",n.length,null],["open","Open",o,"open"],["closed","Closed",n.length-o,"closed"]].forEach(function(x){var b=el("button","tab "+(x[0]==="open"?"o":x[0]==="closed"?"c":"")+(tab===x[0]?" on":""));
    b.innerHTML=(x[3]?ic(x[3]):"")+"<span>"+x[1]+"</span> <b>"+x[2]+"</b>";b.addEventListener("click",function(){tab=x[0];page=1;drawTabs();drawTable()});t.appendChild(b)})}
function drawTable(){
  var r=list(),pages=Math.max(1,Math.ceil(r.length/PER));if(page>pages)page=pages;var from=(page-1)*PER,rows=r.slice(from,from+PER),t=$("tb");t.textContent="";
  var h=el("tr");[["ID",0],["Status",0],["Category",0],["Report",0],["Replies",0],["Private contact","lock"],["Received",0],["",0]].forEach(function(x){var th=el("th");th.innerHTML=(x[1]?ic(x[1])+" ":"")+x[0];h.appendChild(th)});t.appendChild(h);
  if(!rows.length){var e=el("tr"),c=el("td",0,"No reports match.");c.colSpan=8;c.style.padding="18px 20px";c.style.color="var(--mut)";e.appendChild(c);t.appendChild(e)}
  rows.forEach(function(x){var tr=el("tr",x.number===cur?"sel":""),c=el("td"),a=el("a",0,"#"+x.number);a.href=x.url;a.target="_blank";a.rel="noopener";c.appendChild(a);tr.appendChild(c);
    c=el("td");c.innerHTML='<span class="st '+x.state+'">'+ic(x.state)+(x.state==="open"?"Open":"Closed")+"</span>";tr.appendChild(c);
    var k=x.cats[0]||"other";c=el("td");c.innerHTML='<span class="cat '+k+'">'+ic(k)+"<span></span></span>";c.querySelector("span span").textContent=x.cats.length>1?CN[k]+" +"+(x.cats.length-1):CN[k];tr.appendChild(c);
    c=el("td");var d=el("div","ttl2",x.title);d.title=x.title;c.appendChild(d);x.flags.forEach(function(f){c.appendChild(el("span","lbl",f))});tr.appendChild(c);
    c=el("td");c.innerHTML='<span class="cm">'+ic("chatb")+"<span>"+x.comments+"</span></span>";tr.appendChild(c);
    c=el("td");var cc=c;if(x.contact){var w=el("div","ct");if(x.contact.discord)w.innerHTML='<svg class="dc" viewBox="0 0 24 24" style="fill:currentColor;stroke:none"><path d="M19.300 5.300A16 16 0 0 0 15.400 4l-.5 1a14.500 14.500 0 0 0-5.800 0L8.600 4a16 16 0 0 0-3.900 1.300C2.200 9 1.500 12.600 1.900 16.200A16 16 0 0 0 6.700 18.600l1-1.600c-.6-.2-1.100-.5-1.600-.8l.4-.3c3.100 1.400 6.500 1.400 9.600 0l.4.300c-.5.300-1 .6-1.600.8l1 1.600a16 16 0 0 0 4.800-2.400c.5-4.200-.8-7.800-2.400-10.900zM9.300 14c-.9 0-1.600-.8-1.600-1.800s.7-1.800 1.600-1.800 1.600.8 1.600 1.800S10.200 14 9.300 14zm5.400 0c-.9 0-1.600-.8-1.600-1.800s.7-1.800 1.600-1.800 1.600.8 1.600 1.800-.7 1.800-1.600 1.800z"/></svg>';
      var b=el("button","btn");b.innerHTML=ic("eye")+"Reveal";b.addEventListener("click",function(){var v=el("div","rv");[["Name",x.contact.name],["GUID",x.contact.guid],["Discord",x.contact.discord]].filter(function(y){return y[1]}).forEach(function(y){v.appendChild(chip(y[0],y[1]))});cc.textContent="";cc.appendChild(v)});w.appendChild(b);cc.appendChild(w)}else c.appendChild(el("span","mut","-"));tr.appendChild(c);
    c=el("td",0,ago(x.created));c.title=x.created;c.style.whiteSpace="nowrap";tr.appendChild(c);
    c=el("td");a=el("a");a.href=x.url;a.target="_blank";a.rel="noopener";a.innerHTML=ic("ext");a.title="Open on GitHub";a.style.fontSize="20px";c.appendChild(a);tr.appendChild(c);tr.addEventListener("click",function(e){if(e.target.closest("a,button,.chip"))return;openDrawer(x.number)});t.appendChild(tr)});
  $("info").textContent=r.length?"Showing "+(from+1)+"\\u2013"+(from+rows.length)+" of "+r.length:"Showing 0 of 0";
  var pn=$("pn");pn.textContent="";var pv=el("button");pv.innerHTML=ic("chev");pv.disabled=page<=1;pv.addEventListener("click",function(){page--;drawTable()});pn.appendChild(pv);
  var lo=Math.max(1,Math.min(page-2,pages-4)),hi=Math.min(pages,lo+4);for(var i=lo;i<=hi;i++)(function(i){var b=el("button",i===page?"on":"",i);b.addEventListener("click",function(){page=i;drawTable()});pn.appendChild(b)})(i);
  var nx=el("button");nx.innerHTML=ic("chevr");nx.disabled=page>=pages;nx.addEventListener("click",function(){page++;drawTable()});pn.appendChild(nx)}
function drawFilters(){var f=$("fl");f.textContent="";var h=el("h4",0,"Category");f.appendChild(h);
  Object.keys(CN).forEach(function(k){var l=el("label"),c=el("input");c.type="checkbox";c.checked=!!cats[k];c.addEventListener("change",function(){cats[k]=c.checked;page=1;drawTable()});l.appendChild(c);l.appendChild(el("span",0,CN[k]));f.appendChild(l)});
  f.appendChild(el("h4",0,"Contact"));var l=el("label"),c=el("input");c.type="checkbox";c.checked=contactOnly;c.addEventListener("change",function(){contactOnly=c.checked;page=1;drawTable()});l.appendChild(c);l.appendChild(el("span",0,"Only with private contact"));f.appendChild(l)}
function render(j){
  D=j;var st=j.stats.map(function(s){var o={};for(var k in s)o[k]=s[k];var rs=j.reports.filter(function(r){return String(r.created).slice(0,10)===s.day});
    o.reports=Math.max(o.reports||0,rs.length);o.contacts=Math.max(o.contacts||0,rs.filter(function(r){return r.contact}).length);return o});
  var sum=function(f,n){return st.slice(0,n).reduce(function(a,s){return a+(s[f]||0)},0)};
  $("kpis").textContent="";kpi(sum("reports",1),"Reports today");kpi(sum("reports",7),"Last 7 days");kpi(sum("contacts",7),"With contact \\u00b7 7 days");kpi(sum("mine",1)+sum("public",1),"Plugin checks today");
  var open=j.reports.filter(function(r){return r.state==="open"}).length;kpi(open,"Open in latest "+j.reports.length);
  var days=st.slice().reverse(),mx=Math.max(4,Math.max.apply(null,days.map(function(s){return Math.max(s.reports||0,(s.mine||0)+(s.public||0))})));
  mx=Math.ceil(mx/4)*4;var ch=$("chart");ch.querySelectorAll(".col").forEach(function(n){n.remove()});$("xax").textContent="";$("yax").textContent="";
  [4,3,2,1,0].forEach(function(i){$("yax").appendChild(el("span",0,mx/4*i))});
  var any=false;days.forEach(function(s){var rd=(s.mine||0)+(s.public||0);if(s.reports||rd)any=true;
    var c=el("div","col");c.title=s.day+": "+(s.reports||0)+" reports, "+(s.contacts||0)+" with contact, "+(s.mine||0)+" mailbox checks, "+(s.public||0)+" list checks";
    var b1=el("div","bar"),b2=el("div","bar rd");b1.style.height=(s.reports||0)/mx*100+"%";b2.style.height=rd/mx*100+"%";c.appendChild(b1);c.appendChild(b2);ch.appendChild(c);$("xax").appendChild(el("i",0,mon(s.day)))});
  $("none").hidden=any;
  var ev=$("events");ev.textContent="";if(!j.events.length)ev.appendChild(el("p","mut","No events yet."));
  j.events.slice(0,7).forEach(function(e){var r=el("div","ev"),bad=/failed|error/i.test(e.ev),good=/^report received/i.test(e.ev),d=new Date(e.t);r.appendChild(el("i","dot "+(bad?"r":good?"g":"")));
    r.appendChild(el("time",0,pad(d.getHours())+":"+pad(d.getMinutes())));var txt=e.ev.charAt(0).toUpperCase()+e.ev.slice(1);
    if(good){var m=/#(\\d+)/.exec(e.info||""),rep=m&&j.reports.filter(function(x){return x.number==m[1]})[0];txt="Report "+(m?"#"+m[1]:"")+(rep?" \\u00b7 "+CN[rep.cats[0]||"other"]:"")}else if(e.info)txt+=" - "+e.info;
    r.appendChild(el("span",0,txt));ev.appendChild(r)});
  drawTabs();drawFilters();drawTable();$("upd").textContent="Updated "+pad(new Date().getHours())+":"+pad(new Date().getMinutes())+":"+pad(new Date().getSeconds());
}
function load(){
  fetch("/admin/api/overview",{headers:{authorization:"Bearer "+tok},cache:"no-store"}).then(function(r){return r.json().then(function(j){return[r.status,j]})}).then(function(a){
    if(a[0]!==200){tok="";try{sessionStorage.removeItem(KEY)}catch(e){}clearInterval(timer);show(false);$("msg").textContent=a[0]===404?"The admin view is not set up (ADMIN_TOKEN missing or shorter than ${ADMIN_MIN} characters).":a[0]===401?"Wrong password.":(a[1]&&a[1].error)||"Error";return}
    show(true);render(a[1]);
  }).catch(function(){$("msg").textContent="No connection."});
}
function start(){load();clearInterval(timer);timer=setInterval(function(){if(!document.hidden)load()},30000)}
$("f").addEventListener("submit",function(e){e.preventDefault();tok=$("pw").value;$("pw").value="";$("msg").textContent="";try{sessionStorage.setItem(KEY,tok)}catch(x){}start()});
$("out").addEventListener("click",function(){tok="";D=null;try{sessionStorage.removeItem(KEY)}catch(e){}clearInterval(timer);show(false)});
$("rf").addEventListener("click",load);$("dx").addEventListener("click",closeDrawer);document.addEventListener("keydown",function(e){if(e.key==="Escape"&&cur)closeDrawer()});
$("q").addEventListener("input",function(){page=1;drawTable()});$("so").addEventListener("change",function(){page=1;drawTable()});
$("fb").addEventListener("click",function(e){e.stopPropagation();$("fl").hidden=!$("fl").hidden});document.addEventListener("click",function(e){if(!$("fl").contains(e.target))$("fl").hidden=true});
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
