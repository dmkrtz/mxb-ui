// Local test of worker.js (node test.mjs): GitHub and the KV store are mocked - nothing leaves this PC.
import worker from "./worker.js";
const kv = new Map(), calls = [];
const READ_LIMIT_TRIES = 125;
const RATE = { get: async (k, o) => { const v = kv.get(k) ?? null; return v && o && o.type === "arrayBuffer" ? v.buffer : v; }, put: async (k, v) => { kv.set(k, v); } };
const env = { ENABLED: "1", REPO: "dmkrtz/mxb-ui", GITHUB_TOKEN: "test", RATE };
let issueNo = 0;
const reads = {};   // GET path (after /repos/dmkrtz/mxb-ui) -> the answer of the mocked GitHub
globalThis.fetch = async (url, init) => {
  if (init.method === "GET") { calls.push({ url, get: true }); const k = url.replace("https://api.github.com/repos/dmkrtz/mxb-ui", "").replace(/[?&]_=\d+$/, ""); return { ok: k in reads, status: k in reads ? 200 : 404, json: async () => reads[k] }; }
  calls.push({ url, body: JSON.parse(init.body) });
  return { ok: true, json: async () => (url.endsWith("/issues") ? { number: ++issueNo } : {}) };
};
const post = (obj, ip = "1.2.3.4", raw) => worker.fetch(new Request("https://reports.example/", { method: "POST",
  headers: { "content-type": "application/json", "cf-connecting-ip": ip }, body: raw ?? JSON.stringify(obj) }), env);
const ok = (c, m) => { console.log((c ? "PASS " : "FAIL ") + m); if (!c) process.exitCode = 1; };
const good = { category: "input,menu", text: "Pad does nothing in Settings\n@someone look #5", plugin: "0.11.7", game: "beta21g", edition: "steam",
  theme: "mxbui-dark", windows: "10.0.26200", page: "home/settings", dialogs: "idd_options", state: '{"a":1}', log: "x".repeat(130000) + "```end" };
let r = await post(good); let j = await r.json();
ok(r.status === 200 && j.ok && /#1$/.test(j.id), "valid report -> 200 with id " + j.id);
const issue = calls[0].body;
ok(issue.title.startsWith("[Report] Controls / gamepad, Menus / settings: Pad does nothing"), "title: " + issue.title);
ok(issue.labels.join() === "report,report: input,report: menu", "labels: " + issue.labels.join());
ok(!/@someone/.test(issue.body) && /@\u200bsomeone/.test(issue.body) && !/ #5/.test(issue.body), "mentions / issue refs neutralised");
ok(issue.body.length < 65536 && calls.slice(1).every((c) => c.body.body.length < 65536), "body and comments under GitHub's limit");
ok(calls.length === 1 + 1 + 3, "comments: state + log in 3 parts (" + (calls.length - 1) + ")");
ok(!calls.slice(1).some((c) => /```end/.test(c.body.body)), "a ``` in the log cannot close the code block");
for (const at of ["mxbikes.exe+0x45b0", "mxbui_core-3248-1.dll+0x55e7b"]) {   // a crash report gets no label of its own: "game-related" is set by hand after the assessment
  calls.length = 0; await post({ ...good, category: "crash", text: "Crash report (sent by MXB-UI after the game crashed)\n\ncode=0xc0000005\nat=" + at + "\nours=1", log: "" }, "5.5.5.5");
  ok(calls[0].body.labels.join() === "report,report: crash", "crash at " + at + " -> no automatic label: " + calls[0].body.labels.join());
}
r = await post({ ...good, category: "hacking" }); ok(r.status === 400, "unknown category -> 400");
r = await post(null, "1.2.3.4", "not json"); ok(r.status === 400, "not JSON -> 400");
r = await post({ ...good, log: "y".repeat(600000) }); ok(r.status === 413, "over 512 KB -> 413");
for (let i = 0; i < 5; i++) await post({ ...good, log: "" }, "9.9.9.9");
r = await post({ ...good, log: "" }, "9.9.9.9"); ok(r.status === 200, "6th report of a sender in an hour -> still ok");
r = await post({ ...good, log: "" }, "9.9.9.9"); ok(r.status === 429, "7th report of a sender in an hour -> 429");
r = await post({ ...good, log: "" }, "8.8.8.8"); ok(r.status === 200, "another sender -> ok");
ok(![...kv.keys()].some((k) => k.includes("9.9.9.9")) && ![...kv.values()].some((v) => String(v).includes("9.9.9.9")), "no IP address stored");
// screenshot: a small JPEG (FF D8 FF ...) is stored and shown in the issue; a large one / not a JPEG is refused
calls.length = 0;
const jpg = Buffer.from([0xff, 0xd8, 0xff, 0xe0, 1, 2, 3, 4, 0xff, 0xd9]).toString("base64");
r = await post({ ...good, log: "", screenshot: jpg }, "7.7.7.7"); j = await r.json();
const sid = (j.id || "").split(" ")[0];
ok(r.status === 200 && kv.has("shot:" + sid), "report with a screenshot -> stored as shot:" + sid);
ok(/!\[screenshot\]\(https:\/\/reports\.example\/shot\/[0-9-a-f]+\.jpg\)/.test(calls[0].body.body), "the issue shows the screenshot");
r = await worker.fetch(new Request("https://reports.example/shot/" + sid + ".jpg"), env);
ok(r.status === 200 && r.headers.get("content-type") === "image/jpeg" && (await r.arrayBuffer()).byteLength === 10, "GET shot/<id>.jpg -> the JPEG");
r = await worker.fetch(new Request("https://reports.example/shot/../x.jpg"), env); ok(r.status === 404, "other paths -> 404");
r = await post({ ...good, log: "", screenshot: Buffer.from("not a jpeg").toString("base64") }, "6.6.6.6"); ok(r.status === 400, "screenshot not a JPEG -> 400");
r = await post({ ...good, log: "", screenshot: "A".repeat(2200000) }, "5.5.5.5"); ok(r.status === 413, "screenshot over 1.5 MB -> 413");
r = await post({ ...good, log: "z".repeat(470000), screenshot: Buffer.alloc(900000, 0xff).fill(0xd8, 1, 2).toString("base64") }, "4.4.4.4");
ok(r.status === 200, "a 470 KB log + a 900 KB screenshot -> ok (the screenshot has its own limit)");
env.ENABLED = "0"; r = await post(good); ok(r.status === 503, "switched off -> 503");
// ---- contact (private) and the mailbox
{
  env.ENABLED = "1"; env.ADMIN_TOKEN = "admin-token-for-the-test-1234";
  calls.length = 0;
  const inbox = "ab".repeat(32);
  const contact = { name: "Rider One\nline", guid: "FF0110000ABCDEF", discord: "rider#1234" };
  r = await post({ ...good, log: "", inbox, contact }, "3.3.3.3"); j = await r.json();
  ok(r.status === 200 && j.ok && typeof j.issue === "number", "report with contact + inbox -> ok, issue " + j.issue);
  const everything = JSON.stringify(calls.map((c) => c.body));
  ok(!/Rider One|FF0110000ABCDEF|rider#1234/.test(everything), "the contact is in no issue text, title or comment");
  ok(/Contact left:\*\* yes/.test(calls[0].body.body), "the issue says only: contact left: yes");
  const stored = JSON.parse(kv.get("contact:" + j.issue));
  ok(stored.name === "Rider One line" && stored.guid === "FF0110000ABCDEF" && stored.discord === "rider#1234", "contact kept in the KV store (one line)");
  ok(![...kv.keys()].some((k) => k.includes(inbox)) && [...kv.keys()].some((k) => /^box:[0-9a-f]{64}$/.test(k)), "only the hash of the mailbox key is stored");
  r = await post({ ...good, log: "", inbox: "short" }, "3.3.3.4"); j = await r.json();
  ok(r.status === 200 && ![...kv.keys()].some((k) => k.includes("short")), "a bad mailbox key is ignored (the report still goes through)");
  r = await post({ ...good, log: "" }, "3.3.3.5"); await r.json();
  ok(!/Contact left/.test(calls.at(-1).body?.body || calls.filter((c) => c.body && c.body.title).at(-1).body.body), "no contact -> no line in the issue");
  // GET contact/<n>
  const getContact = (n, auth) => worker.fetch(new Request("https://reports.example/contact/" + n, { headers: auth ? { authorization: auth } : {} }), env);
  const n1 = Object.keys(Object.fromEntries([...kv.entries()].filter(([k]) => k.startsWith("contact:")))).map((k) => +k.slice(8))[0];
  r = await getContact(n1); ok(r.status === 401, "contact without a token -> 401");
  r = await getContact(n1, "Bearer wrong"); ok(r.status === 401, "contact with a wrong token -> 401");
  r = await getContact(n1, "Bearer " + env.ADMIN_TOKEN); j = await r.json();
  ok(r.status === 200 && j.contact.discord === "rider#1234", "contact with the admin token -> the contact");
  r = await getContact(99999, "Bearer " + env.ADMIN_TOKEN); ok(r.status === 404, "no contact for this issue -> 404");
  const noAdmin = { ...env, ADMIN_TOKEN: undefined };
  r = await worker.fetch(new Request("https://reports.example/contact/" + n1, { headers: { authorization: "Bearer x" } }), noAdmin); ok(r.status === 404, "no ADMIN_TOKEN set -> the route does not exist");
  // POST mine
  const mineOf = (key, ip = "2.2.2.2") => worker.fetch(new Request("https://reports.example/mine", { method: "POST", headers: { "content-type": "application/json", "cf-connecting-ip": ip }, body: JSON.stringify({ key }) }), env);
  const owner = (id, text) => ({ id, body: text, created_at: "2026-12-18T10:00:00Z", author_association: "OWNER", user: { login: "dmkrtz", type: "User" } });
  const stranger = { id: 7, body: "me too", created_at: "2026-12-18T09:00:00Z", author_association: "NONE", user: { login: "someone", type: "User" } };
  const detail = { id: 8, body: "<!-- mxbui:detail -->\n<details><summary>Log</summary>\n\n```\nx\n```\n\n</details>", created_at: "x", author_association: "NONE", user: { login: "mxb-ui-reports[bot]", type: "Bot" } };
  const oldDetail = { id: 9, body: "<details><summary>Game state (5 characters)</summary>\n\n```json\n{}\n```\n\n</details>", created_at: "x", author_association: "NONE", user: { login: "mxb-ui-reports[bot]", type: "Bot" } };
  const fixedBot = { id: 12, body: "Fixed in v1.2.15 (Preview)", created_at: "2026-12-18T12:00:00Z", author_association: "NONE", user: { login: "github-actions[bot]", type: "Bot" } };
  const myNo = JSON.parse([...kv.entries()].find(([k]) => k.startsWith("box:"))[1])[0];
  reads["/issues/" + myNo] = { number: myNo, title: "[Report] Controls / gamepad: Pad does nothing", state: "open", created_at: "2026-12-17T10:00:00Z", comments: 5, body: "secret body is never sent" };
  reads["/issues/" + myNo + "/comments?per_page=100"] = [detail, oldDetail, stranger, owner(10, "Thanks - found the cause.\n<!-- hidden -->"), fixedBot];
  r = await mineOf(inbox); j = await r.json();
  ok(r.status === 200 && j.ok && j.reports.length === 1 && j.reports[0].number === myNo, "POST mine -> my report");
  ok(j.reports[0].title === "Controls / gamepad: Pad does nothing" && j.reports[0].state === "open", "title without [Report], state open");
  ok(j.reports[0].replies.map((x) => x.id).join() === "10,12", "replies: only owner / bot comments, no state / log detail comments, no strangers (" + j.reports[0].replies.map((x) => x.id) + ")");
  ok(j.reports[0].fixed_in === "1.2.15 (Preview)", "fixed in: " + j.reports[0].fixed_in);
  ok(!/hidden|secret body/.test(JSON.stringify(j)), "no HTML comments, no issue body in the answer");
  reads["/issues/" + myNo + "/comments?per_page=100"] = [{ ...fixedBot, id: 20 }, { ...fixedBot, id: 21, body: "Fixed in v1.2.16" }];
  kv.delete("mine:" + await (async () => { const d = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(inbox)); return [...new Uint8Array(d)].map((b) => b.toString(16).padStart(2, "0")).join(""); })());
  r = await mineOf(inbox, "2.2.2.9"); j = await r.json(); ok(j.reports[0].fixed_in === "1.2.16", "a Stable 'Fixed in' wins over the Preview one: " + j.reports[0].fixed_in);
  r = await mineOf("00".repeat(32)); j = await r.json(); ok(r.status === 200 && j.reports.length === 0, "an unknown key -> an empty list");
  r = await mineOf("nope"); ok(r.status === 400, "a bad key -> 400");
  const before = calls.length; await mineOf(inbox); ok(calls.length === before, "the answer is reused for a while (no new GitHub calls)");
  for (let i = 0; i < READ_LIMIT_TRIES; i++) r = await mineOf("11".repeat(32), "1.1.1.1");
  ok(r.status === 429, "too many reads from one sender -> 429");
  // GET public
  reads["/issues?labels=report&state=all&sort=created&direction=desc&per_page=25"] = [
    { number: myNo, title: "[Report] Sound: crackles", state: "closed", created_at: "x", comments: 2 },
    { number: 98, title: "a pull request", state: "open", created_at: "x", comments: 0, pull_request: {} }];
  reads["/issues/" + myNo + "/comments?per_page=100"] = [detail, fixedBot];
  r = await worker.fetch(new Request("https://reports.example/public"), env); j = await r.json();
  ok(r.status === 200 && j.reports.length === 1 && j.reports[0].state === "closed" && j.reports[0].fixed_in === "1.2.15 (Preview)", "GET public -> the report issues (no pull requests), closed, fixed in");
  ok(!/@|contact|discord/i.test(JSON.stringify(j)), "nothing private in the public list");
  // the old/new compatibility: the client must cope with every kind of answer - here: GitHub down
  reads["/issues?labels=report&state=all&sort=created&direction=desc&per_page=25"] = undefined; delete reads["/issues?labels=report&state=all&sort=created&direction=desc&per_page=25"]; kv.delete("public");
  r = await worker.fetch(new Request("https://reports.example/public"), env); j = await r.json(); ok(r.status === 502 && j.ok === false, "GitHub down -> 502 {ok:false}");
  r = await worker.fetch(new Request("https://reports.example/shot/../x.jpg"), env); ok(r.status === 404, "other GET paths -> 404");
  const wide = await worker.fetch(new Request("https://reports.example/mine", { method: "POST", headers: { "cf-connecting-ip": "5.4.3.2" }, body: JSON.stringify({ key: "ab".repeat(32) }) }), env);
  ok(/^[\x00-\x7f]*$/.test(await wide.text()), "answers are ASCII only");
  // ---- admin view
  env.ENABLED = "1";
  let ar = await worker.fetch(new Request("https://reports.example/admin"), env); const html = await ar.text();
  ok(ar.status === 200 && /type="password"/.test(html) && /no-store/.test(ar.headers.get("cache-control")) && /noindex/.test(ar.headers.get("x-robots-tag")) && !/admin-token-for-the-test/.test(html), "admin page: login form, no-store, noindex, no secret in it");
  const ov = (auth, ip = "6.6.6.1") => worker.fetch(new Request("https://reports.example/admin/api/overview", { headers: { ...(auth ? { authorization: auth } : {}), "cf-connecting-ip": ip } }), env);
  reads["/issues?labels=report&state=all&sort=created&direction=desc&per_page=100"] = [{ number: n1, title: "[Report] Sound: x", state: "open", created_at: "2026-12-18T09:00:00Z", comments: 2, labels: [{ name: "report" }, { name: "report: sound" }, { name: "game-related" }], html_url: "https://github.com/x/y/issues/" + n1 }];
  ar = await ov(); ok(ar.status === 401, "overview without a password -> 401");
  ar = await ov("Bearer " + env.ADMIN_TOKEN); j = await ar.json();
  ok(ar.status === 200 && j.reports.length === 1 && j.reports[0].contact && j.reports[0].contact.discord === "rider#1234", "overview with the password: the report with its private contact");
  // one report in detail + status management
  reads["/issues/77"] = { number: 77, title: "[Report] Crash / freeze: Crash report", state: "open", created_at: "2026-12-18T09:00:00Z", html_url: "https://github.com/x/y/issues/77", comments: 3,
    labels: [{ name: "report" }, { name: "report: crash" }], body: "Sent from the game\n\n**What happened:**\n\n> line one\n> line two\n\n| | |\n|---|---|\n| MXB-UI | 1.2.15 |\n| Page | home\\|x |\n\n![screenshot](https://reports.example/shot/20261218-090000-abcdef.jpg)\n" };
  reads["/issues/77/comments?per_page=100"] = [
    { id: 1, body: "<!-- mxbui:detail -->\n<details><summary>Log (part 1 of 1)</summary>\n\n```\nabc\ndef\n```\n\n</details>", user: { login: "app[bot]", type: "Bot" }, author_association: "NONE", created_at: "2026-12-18T09:00:01Z" },
    { id: 2, body: "Thanks, fixed in 1.2.16", user: { login: "dmkrtz", type: "User" }, author_association: "OWNER", created_at: "2026-12-18T10:00:00Z", html_url: "u" } ];
  const gi = (n, a) => worker.fetch(new Request("https://reports.example/admin/api/issue/" + n, { headers: { authorization: a || "" } }), env);
  ok((await gi(77)).status === 401, "issue detail without a password -> 401");
  ar = await gi(77, "Bearer " + env.ADMIN_TOKEN); const jd = await ar.json();
  ok(ar.status === 200 && jd.description === "line one\nline two" && jd.environment["MXB-UI"] === "1.2.15" && jd.environment.Page === "home|x" && jd.logs[0].text === "abc\ndef"
    && jd.screenshot === "/shot/20261218-090000-abcdef.jpg" && jd.comments.length === 1 && jd.comments[0].staff && jd.cats.join() === "crash", "issue detail: description, environment, log, comments");
  calls.length = 0;
  const ch = (path, body) => worker.fetch(new Request("https://reports.example/admin/api/issue/77/" + path, { method: "POST", headers: { authorization: "Bearer " + env.ADMIN_TOKEN }, body: JSON.stringify(body) }), env);
  ar = await ch("state", { state: "closed" }); ok(ar.status === 200 && calls.some((c) => c.body && c.body.state === "closed"), "status: close");
  calls.length = 0; ar = await ch("state", { state: "closed", reason: "not_planned" }); ok(ar.status === 200 && calls.some((c) => c.body && c.body.state_reason === "not_planned"), "status: close as not planned");
  calls.length = 0; ar = await ch("comment", { text: "  Fixed in 1.2.16  " }); ok(ar.status === 200 && calls.some((c) => c.url.endsWith("/issues/77/comments") && c.body.body === "Fixed in 1.2.16"), "reply: a comment under the issue");
  ar = await ch("comment", { text: "   " }); ok(ar.status === 400, "reply: empty -> 400");
  ar = await ch("state", { state: "bogus" }); ok(ar.status === 400, "status: only open / closed");
  ar = await ch("label", { label: "game-related", on: true }); ok(ar.status === 200 && calls.some((c) => c.body && c.body.labels && c.body.labels[0] === "game-related"), "label: set game-crash");
  ar = await ch("label", { label: "bug", on: true }); ok(ar.status === 400, "label: only the crash labels");
  ar = await worker.fetch(new Request("https://reports.example/admin/api/issue/77/state", { method: "POST", body: "{}" }), env); ok(ar.status === 401, "status change without a password -> 401");
  ok(j.stats.length === 14 && j.stats[0].reports >= 1 && j.events.some((e) => /^report #/.test(e.ev)), "overview: activity per day and events (reports counted)");
  ok(j.reports[0].cats.join() === "sound" && j.reports[0].flags.join() === "game-related" && j.reports[0].title === "x", "overview: category, crash flag and a title without the category prefix");
  ok(j.events.some((e) => e.ev === "admin login failed"), "a wrong password is an event");
  let last; for (let i = 0; i < 12; i++) last = await ov("Bearer wrong", "6.6.6.2");
  ok(last.status === 429, "too many wrong passwords from one sender -> 429");
  ar = await ov("Bearer " + env.ADMIN_TOKEN, "6.6.6.2"); ok(ar.status === 429 || ar.status === 200, "(the right password is still checked first)");
  ar = await worker.fetch(new Request("https://reports.example/admin/api/overview", { headers: { authorization: "Bearer short" } }), { ...env, ADMIN_TOKEN: "short" }); ok(ar.status === 404, "a password under 8 characters: the admin view does not exist");
  env.ENABLED = "0";
}
// GitHub App login: the token is fetched with a signed JWT, cached, and used for the issue
{
  const { privateKey } = await crypto.subtle.generateKey({ name: "RSASSA-PKCS1-v1_5", modulusLength: 2048, publicExponent: new Uint8Array([1, 0, 1]), hash: "SHA-256" }, true, ["sign", "verify"]);
  const pkcs8 = Buffer.from(await crypto.subtle.exportKey("pkcs8", privateKey)).toString("base64");
  const pem = "-----BEGIN PRIVATE KEY-----\n" + pkcs8.match(/.{1,64}/g).join("\n") + "\n-----END PRIVATE KEY-----\n";
  const seen = [];
  globalThis.fetch = async (url, init) => {
    seen.push({ url, auth: init.headers.authorization });
    if (url.includes("/access_tokens")) return { ok: true, status: 201, json: async () => ({ token: "ghs_inst" }) };
    return { ok: true, status: 201, json: async () => (url.endsWith("/issues") ? { number: 1 } : {}) };
  };
  const appEnv = { ...env, ENABLED: "1", GITHUB_TOKEN: undefined, APP_ID: "123", APP_PRIVATE_KEY: pem, INSTALLATION_ID: "456" };
  const p = (ip) => worker.fetch(new Request("https://reports.example/", { method: "POST", headers: { "content-type": "application/json", "cf-connecting-ip": ip }, body: JSON.stringify({ ...good, log: "" }) }), appEnv);
  let a = await p("9.9.9.1"); ok(a.status === 200, "app login: report ok");
  const tokReq = seen.find((x) => x.url.includes("/app/installations/456/access_tokens"));
  const jwt = tokReq && tokReq.auth.replace("Bearer ", "").split(".");
  ok(jwt && jwt.length === 3 && JSON.parse(Buffer.from(jwt[1], "base64url")).iss === "123", "app login: JWT with the app id");
  ok(seen.filter((x) => x.url.endsWith("/issues")).every((x) => x.auth === "Bearer ghs_inst"), "app login: the issue is written with the installation token");
  const n = seen.filter((x) => x.url.includes("/access_tokens")).length;
  await p("9.9.9.2"); ok(seen.filter((x) => x.url.includes("/access_tokens")).length === n, "app login: the token is cached");
}
