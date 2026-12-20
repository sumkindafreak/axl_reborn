"use strict";
const {chromium} = require("playwright");
const {spawn} = require("node:child_process");
const {once} = require("node:events");
const path = require("node:path");
const assert = require("node:assert/strict");

(async () => {
  const server = spawn(process.env.PYTHON || "python3", ["-B", path.join(__dirname, "browser-fixture.py")]);
  let browser;
  const failFast = setTimeout(() => { server.kill(); }, 20000);
  try {
    const [buffer] = await once(server.stdout, "data");
    const url = buffer.toString().trim();
    browser = await chromium.launch({executablePath:process.env.AXL_CHROMIUM || undefined,
      args:["--no-sandbox"]});
    const page = await browser.newPage({viewport:{width:390,height:844}});
    const errors = [];
    page.on("pageerror", e => errors.push(e.message));
    await page.addInitScript(() => {
      // Test control flow only, never request a real mic or rely on an OS voice.
      class MockRecognition {
        static available(options) {
          if (!options.processLocally) throw Error("Cloud microphone requested");
          return Promise.resolve("available");
        }
        get processLocally() { return this._local; }
        set processLocally(value) { this._local=value; }
        start() {
          if (!this.processLocally) throw Error("Cloud microphone requested");
          queueMicrotask(() => {
            if (this.onresult) this.onresult({results:[[{transcript:"Hello from the local mic"}]]});
            if (this.onend) this.onend();
          });
        }
        abort() {}
      }
      window.SpeechRecognition = MockRecognition;
      window.SpeechSynthesisUtterance = function(text) { this.text = text; };
      Object.defineProperty(window, "speechSynthesis", {value:{
        getVoices: () => [{localService:false, lang:"en-GB"}, {localService:true, lang:"en-GB"}],
        speak: utterance => {
          if (!utterance.voice.localService) throw Error("Cloud voice requested");
          window.testUtterance = utterance;
          utterance.onstart();
          utterance.onboundary({name:"word",charLength:6});
        },
        cancel: () => {}
      }});
    });
    await page.goto(url);
    await page.waitForFunction(() => !document.querySelector("#send").disabled);
    await page.getByRole("button", {name:"Use local mic"}).click();
    assert.equal(await page.locator("#message").inputValue(), "Hello from the local mic");
    assert.equal(await page.locator("#transcript strong").count(), 0);
    await page.getByRole("button", {name:"Send", exact:true}).click();
    await page.waitForFunction(() => document.querySelector("#transcript").textContent.includes("AXL test reply"));
    await page.waitForFunction(() => document.querySelector("#state").textContent.includes("Speaking"));
    await page.evaluate(() => window.testUtterance.onboundary({name:"word",charLength:6}));
    assert.equal(await page.locator("#jaw").textContent(), "68%");
    assert.equal(await page.locator("#transcript img").count(), 0);
    await page.getByRole("button", {name:"Interrupt"}).click();
    await page.evaluate(() => window.testUtterance.onboundary({name:"word",charLength:6}));
    assert.equal(await page.locator("#jaw").textContent(), "0%");
    assert.equal(await page.locator("#state").textContent(), "Idle");
    await page.getByRole("button", {name:"Clear chat"}).click();
    assert.equal(await page.locator("#transcript").textContent(), "");
    assert.equal(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), true);
    assert.deepEqual(errors, []);
    console.log("PASS: Chromium loopback smoke (mock model, microphone and voice; no hardware).");
  } finally {
    clearTimeout(failFast);
    server.kill();
    if (browser) await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
