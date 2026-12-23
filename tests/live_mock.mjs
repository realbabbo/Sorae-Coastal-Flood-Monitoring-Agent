// Linux only. This child executable contains no network client implementation.
import { chromium } from "playwright";
import { execFileSync, spawn } from "node:child_process";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), "sorae-test-"));
const read = (name) => fs.readFileSync(path.join(tmp, "results", name), "utf8");
let server, browser;
try {
  fs.mkdirSync(path.join(tmp, "results"));
  fs.cpSync("data", path.join(tmp, "data"), { recursive: true });
  fs.copyFileSync("START.html", path.join(tmp, "START.html"));
  const app = path.join(tmp, "test-only");
  execFileSync("cc", [
    "-std=c11", "-Wall", "-Wextra", "-Isrc", "-Ivendor/cjson",
    "src/main.c", "src/server.c", "src/record.c", "src/engine.c", "src/policy.c",
    "src/data.c", "src/adapter.c", "vendor/cjson/cJSON.c", "tests/live_mock.c",
    "-Wl,--wrap=time", "-lm", "-o", app,
  ]);
  const env = {
    KMA_AUTH_KEY: "fixture-kma",
    KHOA_SERVICE_KEY: "fixture-khoa",
    OPENAI_API_KEY: "fixture-secret",
  };
  server = spawn(app, ["--serve"], { env, cwd: tmp, stdio: ["ignore", "pipe", "inherit"] });
  await new Promise((resolve, reject) => {
    server.stdout.once("data", resolve);
    server.once("error", reject);
    server.once("exit", () => reject(Error("Port 8765 unavailable")));
  });
  browser = await chromium.launch({ executablePath: process.env.CHROME_BIN || undefined });
  const page = await browser.newPage({ viewport: { width: 1500, height: 960 } });
  page.setDefaultTimeout(6500);
  const errors = [];
  page.on("pageerror", (error) => errors.push(error.message));
  await page.goto("http://127.0.0.1:8765/");
  await page.click("[data-mode=live]");
  await page.click("#start");
  await page.waitForFunction(() => !busy && session.length === 1);
  const first = await page.evaluate(() => run);
  assert.equal(first.time, 202408230645);
  assert.equal(first.cm, 952);
  assert.deepEqual(first.steps.map((s) => s.station), [631, 565]);
  assert.equal(first.failures, 0);
  assert.equal(first.proposal, 0);
  assert.equal(first.decision, 2);
  assert.equal(first.cycle, 60);
  assert.match(await page.innerText("#output"), /우선점검/);
  assert.match(await page.innerText("#output"), /모의 응답/);
  await page.click('[data-node="N"]');
  await page.click('[data-fb="1"]');
  await page.waitForFunction(() => stored() === "물 확인");
  assert.equal(read("feedback.csv").trim(), "202408230645,1,202408230648");
  await page.click("#start");
  await page.waitForFunction(() => !busy && session.length === 2);
  const second = await page.evaluate(() => run);
  assert.equal(second.time, 202408230649);
  assert.equal(second.feedback, "202408230645=1");
  assert.equal(second.missing, 4);
  assert.equal(second.failures, 1);
  assert.equal(second.decision, 1);
  assert.equal(second.cycle, 180);
  assert.match(await page.innerText("#output"), /재확인/);
  assert.deepEqual(read("live.jsonl").trim().split("\n").map((x) => JSON.parse(x)), [first, second]);
  assert(!read("live.jsonl").includes("fixture-"));
  assert.deepEqual(errors, []);
  console.log("PASS simulated LIVE round 1: server to browser, 952cm, 631->565, M to priority, 60s");
  console.log("PASS feedback written and included in next model request; two JSON lines match browser");
  console.log("PASS simulated outage round 2: tide unavailable, four missing, fallback verify, 180s");
  console.log("Test-only fixtures and clock. No external network calls or real API credentials.");
} finally {
  if (browser) await browser.close();
  if (server) server.kill();
  fs.rmSync(tmp, { recursive: true, force: true });
}
