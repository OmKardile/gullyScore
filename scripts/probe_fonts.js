// Probe: identify the exact 404 resource and the font-loading timeline
// when the preview app boots at :3000.
const { chromium } = require("/home/z/node_modules/playwright");

(async () => {
  const browser = await chromium.launch({ args: ["--no-sandbox"] });
  const page = await browser.newPage({ viewport: { width: 420, height: 900 } });
  const bad = [];
  const reqs = [];
  page.on("response", (r) => {
    if (r.status() >= 400) bad.push(`${r.status()} ${r.url()}`);
  });
  page.on("requestfailed", (r) =>
    bad.push(`REQFAIL ${r.url()} ${r.failure() ? r.failure().errorText : ""}`)
  );
  page.on("console", (m) => {
    if (m.type() === "error") bad.push(`console: ${m.text().slice(0, 180)}`);
  });
  page.on("request", (r) => {
    const u = r.url();
    if (u.includes("gstatic") || u.includes("fonts") || !u.startsWith("http://localhost:3000"))
      reqs.push(u);
  });
  await page.goto("http://localhost:3000/", { waitUntil: "load", timeout: 60000 });
  for (const t of [2, 5, 10, 15]) {
    await page.waitForTimeout(3000);
    const st = await page.evaluate(() => ({
      nunito: document.fonts.check('16px "Nunito_400Regular"'),
      baloo: document.fonts.check('16px "Baloo2_600SemiBold"'),
      faces: [...document.fonts].map((f) => `${f.family}:${f.status}`).slice(0, 12),
      booted: (document.body.innerText || "").includes("MATCH IN PROGRESS"),
    }));
    console.log(`t~${t}s`, JSON.stringify(st));
  }
  console.log("--- non-local requests ---");
  console.log(reqs.join("\n") || "(none)");
  console.log("--- errors ---");
  console.log(bad.length ? bad.join("\n") : "(none)");
  await browser.close();
})().catch((e) => {
  console.error("CRASH", e);
  process.exit(1);
});
