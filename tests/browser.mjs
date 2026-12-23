import { chromium } from "playwright";
import fs from "node:fs";
import path from "node:path";
import { pathToFileURL } from "node:url";
import { spawn } from "node:child_process";
import assert from "node:assert/strict";
const b = await chromium.launch({
  executablePath: process.env.CHROME_BIN || undefined,
  headless: true,
});
const page = await b.newPage({ viewport: { width: 1500, height: 960 } });
page.setDefaultTimeout(4500);
const errors = [],
  external = [];
page.on("pageerror", (e) => errors.push(String(e)));
page.on("request", (req) => {
  if (
    req.url().startsWith("http") &&
    !req.url().startsWith("http://127.0.0.1:8765/")
  )
    external.push(req.url());
});
const current = () => page.locator(".node.active").getAttribute("data-node");
const click = (selector) => page.locator(selector).click();
const pick = (id) => click('[data-node="' + id + '"]');
const shot = async (name) => {
  if (process.env.SAVE_SHOTS)
    await page.screenshot({ path: "assets/" + name + ".png" });
};
const url = pathToFileURL(path.resolve("START.html")).href;
let child;
try {
  await page.goto(url);
  console.log("Chromium", b.version());
  const embedded = JSON.parse(await page.locator("#payload").textContent());
  for (const [k, v] of Object.entries(embedded.files))
    assert.equal(v, fs.readFileSync("src/" + k, "utf8"));
  assert.deepEqual(
    embedded.runs.slice(0, 80),
    JSON.parse(fs.readFileSync("results/runs.json")),
  );
  assert.deepEqual(
    embedded.runs[80],
    JSON.parse(fs.readFileSync("results/mock.json")),
  );
  assert.equal(
    embedded.wasm,
    fs.readFileSync("web/policy.wasm").toString("base64"),
  );
  assert.deepEqual(embedded.runs[81], JSON.parse(fs.readFileSync("results/outage.json")));
  assert.equal(await page.locator(".node .letter").count(), 0);
  assert.equal(
    await page.evaluate(
      () =>
        runs.filter(
          (r) =>
            engine.enforce(
              r.cm,
              r.lag,
              r.low,
              r.high,
              r.missing,
              r.conflict,
              r.proposal,
            ) === r.decision &&
            engine.interval(r.decision) === r.cycle &&
            engine.action(r.decision) === r.action,
        ).length,
    ),
    82,
  );
  console.log(
    "PASS embedded C/H files, 82 C logs, WASM/native action + interval consistency",
  );
  for (const [w, h] of [
    [1366, 768],
    [1920, 1080],
    [1500, 960],
  ]) {
    await page.setViewportSize({ width: w, height: h });
    await page.waitForTimeout(80);
    const bounds = await page.evaluate(() => {
      const p = [...document.querySelectorAll(".shots img, .fielddata tr + tr")];
      return [
        p.length,
        p.every(
          (x) =>
            x.tagName === "TR" ? x.cells.length === 3 && x.offsetWidth > 0 && x.getBoundingClientRect().bottom < innerHeight : x.naturalWidth > 0 &&
            x.getBoundingClientRect().top ===
              p[0].getBoundingClientRect().top &&
            x.getBoundingClientRect().bottom < innerHeight,
        ),
        document.querySelector("#diagram").clientWidth / innerWidth,
        document.body.scrollWidth <= innerWidth,
      ];
    });
    assert(
      bounds[0] === 3 &&
        bounds[1] &&
        bounds[2] > 0.36 &&
        bounds[2] < 0.42 &&
        bounds[3],
    );
  }
  await shot("start");
  if (process.env.SAVE_SHOTS) {
    await page.evaluate(() => {
      document
        .querySelectorAll(".node")
        .forEach((n) => n.classList.remove("active"));
    });
    await page
      .locator("#diagram")
      .screenshot({ path: "assets/architecture.png" });
    await page.evaluate(() => render());
  }
  await click("[data-mode=step]");
  let total = 0;
  for (const id of "ABCDEFGHIJKLMN") {
    await pick(id);
    assert.equal(await current(), id);
    assert.equal(
      await page.evaluate(
        () =>
          document.querySelector("#active").textContent ===
          labels[events[idx].id],
      ),
      true,
    );
    assert((await page.locator("#output").innerText()).length > 40);
    const opts = await page.locator("#func option").allTextContents();
    for (const name of opts) {
      await page.selectOption("#func", { label: name });
      const file = (await page.locator("#filename").textContent()).slice(4);
      const lines = embedded.files[file].split("\n");
      const list = await page
        .locator(".line")
        .evaluateAll((els) =>
          els.map((el) => [
            +el.dataset.line,
            el.querySelector("code").textContent,
          ]),
        );
      for (const [n, txt] of list) assert.equal(lines[n - 1], txt);
      assert.equal(await page.locator(".line.hit").count(), 1);
      assert(list[0][1].includes(name.slice(0, -1)));
      total++;
    }
    if (id === "D" || id === "I" || id === "M") {
      await pick(id);
      await shot("node_" + id);
    }
  }
  console.log(
    "PASS 14/14 nodes,",
    total,
    "function views and line numbers, field records at 1366/1920/1500 px",
  );
  await page.context().grantPermissions(["clipboard-read","clipboard-write"]);
  await click("#copy");
  await page.waitForFunction(()=>document.getElementById("copy").textContent==="복사됨"||document.querySelector("dialog[open]"));
  assert(
    (await page.locator("#copy").innerText()) === "복사됨" ||
      (await page.locator("dialog").isVisible()),
  );
  if (await page.locator("dialog").isVisible()) await click("#close");
  await click('[data-fb="3"]');
  assert.match(await page.locator("#feedbackState").innerText(), /확인 불가/);
  await click("#logs");
  assert.equal(await page.locator("[data-log]").count(), 19);
  await click('[data-log="3"]');
  assert.equal(await current(), "C");
  await click("#next");
  assert.equal(await current(), "D");
  await click("#back");
  assert.equal(await current(), "C");
  await click("#reset");
  assert.equal(await current(), "A");
  await click("#screen");
  await page.waitForTimeout(200);
  assert(await page.evaluate(() => !!document.fullscreenElement));
  await click("#screen");
  await page.waitForTimeout(200);
  await click("#photos");
  assert.equal(await page.locator("#output img, #output .fielddata tr + tr").count(), 4);
  await click("#view");
  await click("[data-mode=auto]");
  await page.selectOption("#speed", "4");
  await click("#start");
  await page.waitForTimeout(150);
  await click("#play");
  const paused = await current();
  await page.waitForTimeout(1350);
  assert.equal(await current(), paused);
  await page.evaluate(() => {
    window.visited = [];
    new MutationObserver(() => {
      window.visited.push(document.querySelector(".node.active")?.dataset.node);
    }).observe(document.querySelector("#active"), { childList: true });
  });
  await click("#play");
  await page.waitForFunction(
    () => idx === events.length - 1 && !playing,
    {},
    { timeout: 26000 },
  );
  assert.equal(await current(), "N");
  const visited = await page.evaluate(() => [
    window.visited.join(""),
    events.map((x) => x.id).join(""),
  ]);
  assert.equal(visited[0].slice(0, visited[1].length), visited[1]);
  console.log(
    "PASS automatic playback (4x), pause/resume, back/forward/reset, log jump, copy, fullscreen, feedback",
    visited[1],
  );
  for (let i = 0; i < 82; i++) {
    await page.selectOption("#case", String(i));
    await page.evaluate(() => selectNode("G"));
    assert(
      await page.evaluate(() =>
        document
          .querySelector("#output")
          .innerText.includes(actions[run.decision]),
      ),
    );
  }
  await shot("mock");
  await click("[data-mode=live]");
  assert(await page.locator("dialog").isVisible());
  await click("#close");
  assert.equal(external.length, 0);
  const env = {
    ...process.env,
    KMA_AUTH_KEY: "",
    KHOA_SERVICE_KEY: "",
    OPENAI_API_KEY: "",
  };
  child = spawn(
    process.platform === "win32" ? "bin/Sorae.exe" : "bin/sorae",
    ["--serve"],
    { env, stdio: ["ignore", "pipe", "inherit"] },
  );
  await new Promise((resolve, reject) => {
    child.stdout.once("data", resolve);
    child.once("error", reject);
    child.once("exit", () => reject(Error("HTTP listener exited")));
  });
  const base = "http://127.0.0.1:8765/";
  assert.equal((await fetch(base + "run", { method: "POST" })).status, 403);
  assert.equal(
    (
      await fetch(base + "run", {
        method: "POST",
        headers: { Origin: base.slice(0, -1), "X-Sorae-Run": "1" },
      })
    ).status,
    503,
  );
  await page.goto(base);
  await click("[data-mode=live]");
  await click("#start");
  await page.locator("dialog[open]").waitFor();
  assert.match(
    await page.locator("#info").innerText(),
    /새로운 실행 결과가 없습니다/,
  );
  assert.deepEqual(errors, []);
  console.log(
    "PASS 82 outcome displays; offline external requests=0; loopback GET, rejection=403, missing keys=503, LIVE UI error. page errors=0",
  );
} finally {
  if (child) child.kill();
  await b.close();
}
