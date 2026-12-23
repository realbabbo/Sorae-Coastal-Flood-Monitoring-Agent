// Deterministic, dependency-free bundler. No external files are loaded by START.html.
import fs from "node:fs";
const read = (p) => fs.readFileSync(p, "utf8"),
  b64 = (p) => fs.readFileSync(p).toString("base64");
const files = Object.fromEntries(
  fs
    .readdirSync("src")
    .filter((p) => /\.[ch]$/.test(p))
    .sort()
    .map((p) => [p, read("src/" + p)]),
);
const shots = ["08220558", "08220648", "08221554", "08230713"].map(
  (t) => fs.existsSync("data/photos/office_" + t + ".jpg") ? "data:image/jpeg;base64," + b64("data/photos/office_" + t + ".jpg") : null,
);
const runs = JSON.parse(read("results/runs.json"));
for (const scenario of ["mock", "outage"]) runs.push(JSON.parse(read("results/" + scenario + ".json")));
const fields = read("data/replay.csv")
  .trim()
  .split(/\r?\n/)
  .slice(1)
  .map((row) => row.split(",").map(Number));
const minute = read("data/minute.csv")
  .trim()
  .split(/\r?\n/)
  .slice(1)
  .map((row) => row.split(",").slice(0, 6).map(Number));
const bundle = JSON.stringify({ files, shots, runs, fields, minute, wasm: b64("web/policy.wasm") }).replace(
  /</g,
  "\\u003c",
);
const html = read("web/shell.html")
  .replace("/*STYLE*/", () => read("web/console.css"))
  .replace("/*BUNDLE*/", () => bundle)
  .replace("/*PROGRAM*/", () => read("web/console.js"));
fs.writeFileSync("START.html", html);
console.log("START.html", Buffer.byteLength(html), "bytes", runs.length, "traces");
