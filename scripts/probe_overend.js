// Visual probe: reproduce the user's exact freeze scenario (scoring screen at
// 4.0 ov with the next-bowler sheet open), then select a bowler and capture
// the recovered state. Screenshots to /tmp/render/.
const { chromium } = require("/home/z/node_modules/playwright");

(async () => {
  const browser = await chromium.launch({ args: ["--no-sandbox"] });
  const page = await browser.newPage({ viewport: { width: 420, height: 900 } });
  await page.goto("http://localhost:3000", { waitUntil: "load", timeout: 240000 });
  await page.waitForFunction(
    () => document.body && document.body.innerText.includes("MATCH IN PROGRESS"),
    { timeout: 180000 }
  );
  await page.getByText("Resume", { exact: true }).first().click();
  await page.waitForFunction(
    () => document.body.innerText.toLowerCase().includes("innings"),
    { timeout: 30000 }
  );
  const bye = () => page.getByText("Bye", { exact: true }).first();
  await bye().click();
  await bye().click(); // 4.0 ov boundary -> sheet opens
  await page.waitForFunction(
    () => document.body.innerText.includes("Select Bowler for Next Over"),
    { timeout: 15000 }
  );
  await page.screenshot({ path: "/tmp/render/gsrn-overend-sheet.png" });

  await page.getByText("Mihir Shah", { exact: true }).click();
  await page.waitForFunction(
    () => !document.body.innerText.includes("Select Bowler for Next Over"),
    { timeout: 8000 }
  );
  await bye().click(); // over 5, ball 1 under Mihir Shah
  await page.waitForFunction(() => document.body.innerText.includes("0.1 ov"), {
    timeout: 8000,
  });
  await page.screenshot({ path: "/tmp/render/gsrn-overend-recovered.png" });
  await browser.close();
  console.log("PROBE_DONE");
})();
