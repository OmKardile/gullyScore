// Visual probe for the v1.4.6 screens: guide tour, FAQ, Help & Learning,
// Danger Zone, and the new Home header help icon. Saves screenshots to
// /tmp/render/ for review.
const { chromium } = require("/home/z/node_modules/playwright");

const URL = process.env.CHECK_URL || "http://localhost:3000";
const waitText = (page, t, ms = 20000) =>
  page
    .waitForFunction(
      (s) => document.body && document.body.innerText.toLowerCase().includes(s.toLowerCase()),
      t,
      { timeout: ms }
    )
    .then(() => true)
    .catch(() => false);

(async () => {
  const browser = await chromium.launch({ args: ["--no-sandbox"] });
  const page = await browser.newPage({ viewport: { width: 420, height: 900 } });
  const errors = [];
  page.on("console", (m) => { if (m.type() === "error") errors.push(m.text().slice(0, 150)); });
  page.on("pageerror", (e) => errors.push("PAGEERROR: " + String(e).slice(0, 150)));

  await page.goto(URL, { waitUntil: "load", timeout: 240000 });
  await page.evaluate(() => { try { localStorage.clear(); } catch {} });
  await page.reload({ waitUntil: "load", timeout: 240000 });

  // 1. Guide tour first step (wait for the 260ms entrance fade to settle)
  await waitText(page, "Welcome to GullyScore", 180000);
  await page.waitForTimeout(800);
  await page.screenshot({ path: "/tmp/render/v146-tour-step1.png" });

  // 2. Tour mid step (step 4)
  for (let i = 0; i < 3; i++) { await page.getByText("Next", { exact: true }).click(); await waitText(page, `Step ${i + 2} of 7`, 5000); }
  await page.waitForTimeout(600);
  await page.screenshot({ path: "/tmp/render/v146-tour-step4.png" });

  // 3. Finish tour
  for (let i = 4; i < 7; i++) { await page.getByText("Next", { exact: true }).click(); await waitText(page, `Step ${i + 1} of 7`, 5000); }
  await page.getByText("Start Scoring", { exact: true }).click();
  await waitText(page, "MATCH IN PROGRESS", 15000);
  await page.screenshot({ path: "/tmp/render/v146-home-helpicon.png" });

  // 4. Settings: Help & Learning + Danger Zone
  await page.getByLabel("Settings").click();
  await page.getByText("Help & Learning").scrollIntoViewIfNeeded();
  await page.evaluate(() => window.scrollBy(0, -60));
  await page.waitForTimeout(500);
  await page.screenshot({ path: "/tmp/render/v146-settings-help.png" });
  await page.getByText("Danger Zone").scrollIntoViewIfNeeded();
  await page.evaluate(() => window.scrollBy(0, -80));
  await page.waitForTimeout(500);
  await page.screenshot({ path: "/tmp/render/v146-settings-danger.png" });

  // 5. Danger confirm row open
  await page.getByText("Wipe All Local Data", { exact: true }).click();
  await waitText(page, "Yes, Wipe Everything");
  await page.waitForTimeout(400);
  await page.screenshot({ path: "/tmp/render/v146-settings-wipe-confirm.png" });
  await page.getByText("Cancel", { exact: true }).click();
  await page.waitForTimeout(300);

  // 6. FAQ screen
  await page.getByText("Frequently Asked Questions (FAQ)").first().click();
  await waitText(page, "Getting Started");
  await page.screenshot({ path: "/tmp/render/v146-faq-collapsed.png" });
  await page.getByText("What exactly does Wipe All Local Data delete?", { exact: true }).first().scrollIntoViewIfNeeded();
  await page.getByText("What exactly does Wipe All Local Data delete?", { exact: true }).first().click();
  await waitText(page, "permanently erases every match");
  await page.waitForTimeout(400);
  await page.screenshot({ path: "/tmp/render/v146-faq-expanded.png" });

  // 7. Help screen quick-link card
  await page.getByLabel("Back").last().click();
  await page.getByText("Scoring Rules & MVP Guide").first().click();
  await waitText(page, "Scoring Rules");
  await page.screenshot({ path: "/tmp/render/v146-help-faqcard.png" });

  console.log("errors:", errors.length ? errors : "none");
  await browser.close();
  console.log("PROBE_DONE");
})();
