// Smoke-test the actual file entry. No keyboard or pointer input is sent.
import { chromium } from 'playwright';
import { pathToFileURL } from 'node:url';
import path from 'node:path';
import assert from 'node:assert/strict';
const browser = await chromium.launch({executablePath:process.env.CHROME_BIN || undefined});
try {
  const p=await browser.newPage({viewport:{width:1366,height:768}});
  const errors=[],calls=[];
  p.on("pageerror", e=>errors.push(e.message));
  p.on("request", r=>{if(/^https?:/.test(r.url()))calls.push(r.url())});
  await p.addInitScript(()=>{
    // Preserve order and control state, but use a shorter test clock.
    window.setTimeout = ((schedule)=>(fn,ms,...args)=>schedule(fn, Math.max(40,ms/20),...args))(window.setTimeout.bind(window));
    window.records=[];
    addEventListener("DOMContentLoaded",()=>{
      if(!document.querySelector("#active")) return;
      const record=()=>{const e=events[idx];window.records.push([run.time,e.id,run.decision,run.cycle,run.steps.length]);};
      record();new MutationObserver(record).observe(document.getElementById('active'), {childList:true});
    });
  });
  await p.goto(pathToFileURL(path.resolve(process.argv[2] || '00_START.html')).href);
  await p.waitForFunction(()=>window.records?.some(row=>row[1]==="M"&&row[0]===202408230645)&&!playing,null,{timeout:18000});
  const log=await p.evaluate(()=>window.records);
  assert.deepEqual(log.filter(x=>x[1]==="G"),[[202408230644,"G",1,180,4],[202408230645,"G",2,60,2]]);
  assert.equal(log[0][1],"J");
  assert.equal(log.at(-1)[1],"N");
  assert.equal(await p.locator("video,iframe,object,embed,.letter").count(),0);
  assert.equal(await p.locator("#runtime").textContent(),"C11 · WASM ✓");
  assert.deepEqual(calls,[]);assert.deepEqual(errors,[]);
  console.log("PASS 00_START: automatic replay without clicks. 06:44 (4 reads, verify 180s), 06:45 (2 reads, priority 60s).");
  console.log("PASS no presentation, no video, no external requests; WASM active; 0 page errors.");
} finally {await browser.close();}
