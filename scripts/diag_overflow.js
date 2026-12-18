// Diagnose the fixed-width offender leaked after opening the scoring screen.
const { chromium } = require("/home/z/node_modules/playwright");
const URL = process.env.CHECK_URL || "http://localhost:3000";

(async () => {
  const browser = await chromium.launch({ args: ["--no-sandbox"] });
  const ctx = await browser.newContext({ viewport: { width: 360, height: 640 } });
  const page = await ctx.newPage();
  await ctx.addInitScript(() => {
    try { localStorage.setItem("gullyscore_settings_v1", JSON.stringify({ tourCompleted: true })); } catch (e) {}
  });
  const waitText = (t, ms = 20000) =>
    page.waitForFunction((s) => document.body && document.body.innerText.toLowerCase().includes(s.toLowerCase()),
      t, { timeout: ms }).then(() => true).catch(() => false);
  await page.goto(URL, { waitUntil: "load", timeout: 240000 });
  await waitText("MATCH IN PROGRESS", 60000);
  await page.getByText("Resume", { exact: true }).first().click().catch(() => {});
  await waitText("Swap Strike", 30000);
  await page.waitForTimeout(600);
  const info = await page.evaluate(() => {
    const vw = window.innerWidth;
    const out = [];
    for (const el of document.querySelectorAll("*")) {
      const cs = getComputedStyle(el);
      if (cs.display === "none" || cs.visibility === "hidden") continue;
      const r = el.getBoundingClientRect();
      if (r.width === 0 && r.height === 0) continue;
      if (r.right > vw + 3) {
        // walk up for identifying context
        let anc = el, chain = [];
        for (let i = 0; i < 4 && anc; i++) {
          const csA = getComputedStyle(anc);
          chain.push(`<${anc.tagName.toLowerCase()} w=${Math.round(anc.getBoundingClientRect().width)} pos=${csA.position} display=${csA.display}>`);
          anc = anc.parentElement;
        }
        out.push({
          tag: el.tagName.toLowerCase(),
          cls: String(el.className).slice(0, 60),
          w: Math.round(r.width), right: Math.round(r.right),
          text: (el.textContent || "").trim().slice(0, 60),
          html: el.outerHTML.slice(0, 300),
          chain,
        });
        if (out.length >= 8) break;
      }
    }
    return { vw, docScrollW: document.documentElement.scrollWidth, out };
  });
  console.log(JSON.stringify(info, null, 1).slice(0, 6000));
  await browser.close();
})();
