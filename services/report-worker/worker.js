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

const MAX_BYTES = 524288;      // 512 KB per report (without a screenshot)
const SHOT_BYTES = 1572864;    // a screenshot: at most 1.5 MB (as JPEG)
const SHOT_TTL = 31536000;     // kept for a year
const PER_HOUR = 6;            // reports per sender and hour
const PER_DAY_ALL = 300;       // reports per day from everybody
const CATEGORIES = { display: "Display / graphics", input: "Controls / gamepad", sound: "Sound", chat: "Chat",
  players: "Player list / map", menu: "Menus / settings", crash: "Crash / freeze", performance: "Slow / stutters", other: "Something else" };
const FIELDS = { category: 120, text: 4000, plugin: 40, game: 40, edition: 20, theme: 60, windows: 60, page: 120, dialogs: 2000, state: 20000, log: 480000 };
const COMMENT_MAX = 60000;     // (GitHub: 65536 characters per issue body / comment)

export default {
  async fetch(request, env) {
    if (env.ENABLED !== "1") return answer(503, { ok: false, error: "reports are switched off" });
    if (request.method === "GET") return shot(request, env);
    if (request.method !== "POST") return answer(405, { ok: false, error: "POST only" });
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

    const limited = await spamLimit(request, env);
    if (limited) return answer(429, { ok: false, error: "too many reports - try again later" });

    const id = new Date().toISOString().replace(/[-:]/g, "").replace("T", "-").slice(0, 15) + "-" + hex(3);
    try {
      let shotUrl = "";
      if (jpeg) { await env.RATE.put("shot:" + id, jpeg, { expirationTtl: SHOT_TTL }); shotUrl = new URL("shot/" + id + ".jpg", request.url).href; }
      const issue = await github(env, "POST", "/issues", {
        title: title(cats, r),
        body: body(id, cats, r, shotUrl),
        labels: ["report", ...cats.map((c) => "report: " + c)],
      });
      const comments = [];
      if (r.state) comments.push(details("Game state (" + r.state.length + " characters)", r.state, "json"));
      chunks(r.log, COMMENT_MAX - 200).forEach((part, i, all) => comments.push(details("Log" + (all.length > 1 ? " (part " + (i + 1) + " of " + all.length + ")" : ""), part, "")));
      for (const c of comments) await github(env, "POST", "/issues/" + issue.number + "/comments", { body: c });
      return answer(200, { ok: true, id: id + " #" + issue.number });
    } catch (e) {
      return answer(502, { ok: false, error: "could not store the report" });
    }
  },
};

function answer(status, obj) {
  return new Response(JSON.stringify(obj), { status, headers: { "content-type": "application/json; charset=utf-8", "cache-control": "no-store", "x-content-type-options": "nosniff" } });
}
function clean(v, max) {
  if (typeof v !== "string") return "";
  return [...v.replace(/[\u0000-\u0008\u000B\u000C\u000E-\u001F\u007F]/g, "")].slice(0, max).join("");
}
function hex(n) { return [...crypto.getRandomValues(new Uint8Array(n))].map((b) => b.toString(16).padStart(2, "0")).join(""); }

// text from a player shown in Markdown: no mentions / references that notify people, no closing of our code fences
function safe(t) { return t.replace(/@/g, "@​").replace(/#(\d)/g, "#​$1"); }
function fence(t, lang) { const f = "```"; return f + lang + "\n" + t.replace(/```/g, "`​``") + "\n" + f; }
function details(summary, t, lang) { return "<details><summary>" + summary + "</summary>\n\n" + fence(t, lang) + "\n\n</details>"; }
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
function body(id, cats, r, shotUrl) {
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
    shotUrl ? "\n**Screenshot of the game** (as it was before the report window opened):\n\n![screenshot](" + shotUrl + ")" : "",
  ].join("\n");
}

async function github(env, method, path, data) {
  const res = await fetch("https://api.github.com/repos/" + env.REPO + path, {
    method,
    headers: { authorization: "Bearer " + env.GITHUB_TOKEN, accept: "application/vnd.github+json", "x-github-api-version": "2022-11-28",
      "user-agent": "mxb-ui-report-worker", "content-type": "application/json" },
    body: JSON.stringify(data),
  });
  if (!res.ok) throw new Error("github " + res.status);
  return res.json();
}

// spam limit: per sender (a hash of the address + a salt of the day) and per day for everybody; KV keys expire after 2 days
async function spamLimit(request, env) {
  const day = new Date().toISOString().slice(0, 10), now = Math.floor(Date.now() / 1000);
  let salt = await env.RATE.get("salt:" + day);
  if (!salt) { salt = hex(32); await env.RATE.put("salt:" + day, salt, { expirationTtl: 172800 }); }
  const ip = request.headers.get("cf-connecting-ip") || "";
  const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(day + "|" + salt + "|" + ip));
  const who = "who:" + [...new Uint8Array(digest)].map((b) => b.toString(16).padStart(2, "0")).join("");
  const all = +(await env.RATE.get("all:" + day) || 0);
  const mine = JSON.parse((await env.RATE.get(who)) || "[]").filter((t) => t > now - 3600);
  if (mine.length >= PER_HOUR || all >= PER_DAY_ALL) return true;
  mine.push(now);
  await env.RATE.put(who, JSON.stringify(mine), { expirationTtl: 7200 });
  await env.RATE.put("all:" + day, String(all + 1), { expirationTtl: 172800 });
  return false;
}
