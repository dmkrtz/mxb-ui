// Local test of worker.js (node test.mjs): GitHub and the KV store are mocked - nothing leaves this PC.
import worker from "./worker.js";
const kv = new Map(), calls = [];
const RATE = { get: async (k) => kv.get(k) ?? null, put: async (k, v) => { kv.set(k, v); } };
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
  theme: "dark-mxbui", windows: "10.0.26200", page: "home/settings", dialogs: "idd_options", state: '{"a":1}', log: "x".repeat(130000) + "```end" };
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
env.ENABLED = "0"; r = await post(good); ok(r.status === 503, "switched off -> 503");