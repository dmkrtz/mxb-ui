// Local test of worker.js (node test.mjs): GitHub and the KV store are mocked - nothing leaves this PC.
import worker from "./worker.js";
const kv = new Map(), calls = [];
const RATE = { get: async (k, o) => { const v = kv.get(k) ?? null; return v && o && o.type === "arrayBuffer" ? v.buffer : v; }, put: async (k, v) => { kv.set(k, v); } };
const env = { ENABLED: "1", REPO: "dmkrtz/mxb-ui", GITHUB_TOKEN: "test", RATE };
let issueNo = 0;
globalThis.fetch = async (url, init) => {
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
