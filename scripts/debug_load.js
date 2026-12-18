// Debug probe: load the preview, watch console/page errors, sample DOM state,
// screenshot — to diagnose "stuck at loading".
const { chromium } = require("/home/z/node_modules/playwright");

(async () => {
  const browser = await chromium.launch();
  const page = await browser.newPage();
  const logs = [];
  page.on("console", (m) => logs.push(`[console.${m.type()}] ${m.text().slice(0, 300)}`));
  page.on("pageerror", (e) => logs.push(`[pageerror] ${e.message.slice(0, 500)}`));
  page.on("requestfailed", (r) =>
    logs.push(`[reqfail] ${r.url().slice(0, 120)} ${r.failure() ? r.failure().errorText : ""}`),
  );
  await page.goto("http://localhost:3000/", { waitUntil: "domcontentloaded", timeout: 30000 });
  for (let i = 0; i < 15; i++) {
    await page.waitForTimeout(1000);
    if (i !== 2 && i !== 14) continue;
    const state = await page
      .evaluate(() => ({
        text: (document.body.innerText || "").slice(0, 150),
        rootKids: document.getElementById("root") ? document.getElementById("root").children.length : -1,
        svg: document.querySelectorAll("svg").length,
      }))
      .catch((e) => ({ err: e.message.slice(0, 200) }));
    console.log(`t=${i + 1}s`, JSON.stringify(state));
  }
  console.log("--- LOGS (first 40) ---");
  console.log(logs.slice(0, 40).join("\n") || "(no logs)");
  await page.screenshot({ path: "/tmp/render/load-check.png" }).catch((e) => console.log("shot fail", e.message));
  await browser.close();
})().catch((e) => {
  console.error("PROBE_CRASH", e.message);
  process.exit(1);
});
