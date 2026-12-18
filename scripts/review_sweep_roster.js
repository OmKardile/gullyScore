// Review round (post test-6): targeted sweep for "such bugs" — responsive
// layout regressions on the roster screens. Drives the exported preview at
// 320 / 390 / 768 widths and checks for horizontal overflow, clipped text
// and broken wrapping on: team cards, team manage sheet, add player sheet
// (multi-team chips), player profile modal (tab wrap + MVP stats).
const { chromium } = require("/home/z/node_modules/playwright");

const URL = "http://localhost:3000";
const WIDTHS = [320, 390, 768];
let failures = [];

function check(name, ok, extra) {
  console.log((ok ? "PASS " : "FAIL ") + name + (extra ? " — " + extra : ""));
  if (!ok) failures.push(name);
}

// Any element wider than the viewport (scrollWidth > clientWidth on body)
// means horizontal overflow — the class of layout bug the user reported.
const overflowProbe = () => {
  const doc = document.documentElement;
  const bodyOverflow = Math.max(
    doc.scrollWidth - doc.clientWidth,
    document.body ? document.body.scrollWidth - document.body.clientWidth : 0
  );
  return bodyOverflow;
};

(async () => {
  const browser = await chromium.launch({ args: ["--no-sandbox"] });
  for (const width of WIDTHS) {
    const page = await browser.newPage({
      viewport: { width, height: 860 },
    });
    const errors = [];
    page.on("pageerror", (e) => errors.push(String(e).slice(0, 160)));

    await page.goto(URL, { waitUntil: "load", timeout: 120000 });
    await page.evaluate(() => { try { localStorage.clear(); } catch {} });
    await page.reload({ waitUntil: "load", timeout: 120000 });

    // Walk (or skip) the first-launch guide tour the same way check_web.js
    // does — it overlays the home screen until Start Scoring / Skip Tour.
    const onTour = await page
      .waitForFunction(
        () => document.body && document.body.innerText.includes("Step 1 of 8"),
        { timeout: 30000 }
      )
      .then(() => true)
      .catch(() => false);
    if (onTour) {
      // Skip straight through: Next x7 then Start Scoring.
      for (let i = 0; i < 7; i++) {
        await page
          .getByText("Next", { exact: true })
          .click()
          .catch(() => {});
        await page.waitForTimeout(150);
      }
      await page.getByText("Start Scoring", { exact: true }).click().catch(() => {});
      await page.waitForTimeout(800);
    }

    // --- Roster tab: team list (bottom tab is labelled "Teams") ---
    await page.getByText("Teams", { exact: true }).first().click();
    await page.waitForTimeout(900);
    await page
      .waitForFunction(
        () => document.body && document.body.innerText.includes("Roster"),
        { timeout: 20000 }
      )
      .catch(() => {});

    let ofw = await page.evaluate(overflowProbe);
    check(`[${width}] roster list: no horizontal overflow`, ofw <= 1, `overflow=${ofw}px`);

    // Team card rows: every card's Manage label visible & inside viewport
    const manageVisible = await page.evaluate(() => {
      const els = Array.from(document.querySelectorAll("*"));
      const rows = els.filter(
        (e) =>
          e.childElementCount === 0 &&
          /^Manage$/.test((e.textContent || "").trim())
      );
      if (!rows.length) return "no-manage-label";
      const bad = rows.filter(
        (r) => r.getBoundingClientRect().right > window.innerWidth + 1
      );
      return bad.length ? `clipped=${bad.length}` : "ok";
    });
    check(`[${width}] team cards: Manage action fully visible`, manageVisible === "ok", manageVisible);

    // --- Open the manage sheet on the first team ---
    const manageBtn = page.locator("text=Manage").first();
    if (await manageBtn.count()) {
      await manageBtn.click();
      await page.waitForTimeout(700);
      ofw = await page.evaluate(overflowProbe);
      check(`[${width}] team manage sheet: no horizontal overflow`, ofw <= 1, `overflow=${ofw}px`);
      const hasSquad = await page
        .locator("text=Squad Members")
        .count()
        .then((c) => c > 0);
      check(`[${width}] manage sheet: Squad Members section`, hasSquad);
      const hasEdit = await page
        .locator("text=Edit Team Details")
        .count()
        .then((c) => c > 0);
      check(`[${width}] manage sheet: Edit Team Details present`, hasEdit);
      await page.locator("text=Close").last().click();
      await page.waitForTimeout(400);
    }

    // --- Players tab -> profile modal (tab wrap fix area) ---
    const playersTab = page.locator("text=Players").first();
    if (await playersTab.count()) {
      await playersTab.click();
      await page.waitForTimeout(500);
      const profileBtn = page.locator("text=Profile").first();
      if (await profileBtn.count()) {
        await profileBtn.click();
        await page.waitForTimeout(700);
        ofw = await page.evaluate(overflowProbe);
        check(`[${width}] player profile modal: no horizontal overflow`, ofw <= 1, `overflow=${ofw}px`);
        // All five sub-tabs fully visible (the old clipped scroller bug)
        const tabs = await page.evaluate(() => {
          const want = ["Overview", "Batting", "Bowling", "Matches", "Milestones"];
          return want.filter((w) => {
            const els = Array.from(document.querySelectorAll("*")).filter(
              (e) =>
                e.childElementCount === 0 &&
                (e.textContent || "").trim() === w
            );
            return els.some(
              (e) => e.getBoundingClientRect().right <= window.innerWidth + 1
            );
          });
        });
        check(
          `[${width}] profile sub-tabs all fully visible`,
          tabs.length === 5,
          `visible=${tabs.join(",") || "none"}`
        );
        // Overview MVP row: Bat/Bowl/Field each intact (no torn wrapping)
        const mvp = await page.evaluate(() => {
          const els = Array.from(document.querySelectorAll("*")).filter(
            (e) => e.childElementCount === 0 && /^Field: \d/.test((e.textContent || "").trim())
          );
          return els.length ? "ok" : "missing";
        });
        check(`[${width}] profile MVP stat row intact`, mvp === "ok", mvp);
        await page.locator("text=Close").last().click().catch(() => {});
        await page.keyboard.press("Escape").catch(() => {});
        await page.waitForTimeout(400);
      }
    }

    // --- Add Player sheet: multi-team chips wrap, not overflow ---
    const newPlayer = page.locator("text=New Player").first();
    if (await newPlayer.count()) {
      await newPlayer.click();
      await page.waitForTimeout(600);
      ofw = await page.evaluate(overflowProbe);
      check(`[${width}] add player sheet: no horizontal overflow`, ofw <= 1, `overflow=${ofw}px`);
      const teamsLabel = await page
        .locator("text=Add to Teams (Optional)")
        .count()
        .then((c) => c > 0);
      check(`[${width}] add player: multi-team chips label`, teamsLabel);
      await page.locator("text=Close").last().click().catch(() => {});
      await page.waitForTimeout(300);
    }

    check(`[${width}] zero page errors`, errors.length === 0, errors[0] || "");
    await page.close();
  }
  await browser.close();
  if (failures.length) {
    console.log("SWEEP_FAILURES=" + failures.length);
    process.exit(1);
  }
  console.log("ALL_SWEEP_CHECKS_PASSED");
})();
