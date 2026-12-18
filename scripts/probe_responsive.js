// GullyScoreRN responsive-layout probe (headless Chromium).
// Loads the exported web build at several viewports and MEASURES layout
// overflow on every main screen: horizontal document overflow, elements
// rendered past the right/left edge, and console/page errors.
//
// Hardened 2026-11-11 (test-5 round):
//  - --disable-dev-shm-usage (sandbox /dev/shm is 64M — renderer crashes)
//  - fresh browser per viewport + try/catch so one crash can't kill the run
//  - ONLY="name,name" env filter to re-run single viewports
//  - wicket-sheet step uses the REAL strings ("WICKET" button, "Select
//    Dismissal Type" step) and FAILS if the core control doesn't open
//  - letterbox check: on >=768px the web shell must render as a centered
//    <=640px column (WebResponsiveShell caps #root at 620px)
// Usage: CHECK_URL=http://localhost:3000 node scripts/probe_responsive.js
//        ONLY=small-360 node scripts/probe_responsive.js
const { chromium } = require("/home/z/node_modules/playwright");

const URL = process.env.CHECK_URL || "http://localhost:3000";
// [name, width, height] — portrait-locked app, widths that matter:
// 320 tiny legacy, 360 small Android, 412 modern Android, 768 tablet/fold,
// 1280 desktop web (landscape only happens on web).
const ALL_VIEWPORTS = [
  ["tiny-320", 320, 568],
  ["small-360", 360, 640],
  ["modern-412", 412, 915],
  ["tablet-768", 768, 1024],
  ["wide-1280", 1280, 800],
];
const ONLY = (process.env.ONLY || "").split(",").map((s) => s.trim()).filter(Boolean);
const VIEWPORTS = ONLY.length ? ALL_VIEWPORTS.filter(([n]) => ONLY.includes(n)) : ALL_VIEWPORTS;
const TOL = 3; // px tolerance

let failures = [];
function check(name, ok, extra) {
  console.log((ok ? "PASS " : "FAIL ") + name + (extra ? " — " + extra : ""));
  if (!ok) failures.push(name + (extra ? " — " + extra : ""));
}

async function measureOverflow(page) {
  return page.evaluate((tol) => {
    const vw = window.innerWidth;
    const docOverflow = document.documentElement.scrollWidth - vw;
    // Pass 1: raw rect scan (no getComputedStyle interleaved — that forces
    // a style+layout recalc PER ELEMENT and thrashes the renderer).
    const past = [];
    const all = document.querySelectorAll("*");
    for (const el of all) {
      const r = el.getBoundingClientRect();
      if (r.width === 0 && r.height === 0) continue;
      if (r.right > vw + tol || r.left < -tol) {
        past.push(el);
        if (past.length >= 60) break;
      }
    }
    // Pass 2: classify each offender by VISUAL truth, not raw rects.
    // An element is a REAL failure only if nothing between it and the
    // viewport clips/scrolls it and no ancestor hides it. Rects alone lie:
    //  - content inside a horizontal ScrollView legitimately extends past
    //    the viewport edge (tab bars)          -> "scrolled" (by design)
    //  - content clipped by overflow:hidden     -> "clipped" (review)
    //  - inactive native-stack screens stay mounted behind the active one
    //    (opacity/transform/aria-hidden hidden) -> "hidden" (skip)
    const real = [], scrolled = [], clipped = [];
    for (const el of past) {
      const elR = el.getBoundingClientRect();
      let node = el, opacity = 1, verdict = "real";
      while (node && node instanceof Element) {
        const cs = getComputedStyle(node);
        if (cs.display === "none" || cs.visibility === "hidden" ||
            node.getAttribute("aria-hidden") === "true") { verdict = "hidden"; break; }
        opacity *= parseFloat(cs.opacity || "1");
        if (opacity < 0.05) { verdict = "hidden"; break; }
        const ox = cs.overflowX;
        if (ox === "hidden" || ox === "clip" || ox === "auto" || ox === "scroll") {
          const aR = node.getBoundingClientRect();
          if (aR.width > 0 && (elR.right > aR.right + tol || elR.left < aR.left - tol)) {
            verdict = (ox === "auto" || ox === "scroll") ? "scrolled" : "clipped";
            break;
          }
        }
        node = node.parentElement;
      }
      if (verdict === "hidden") continue;
      const txt = (el.textContent || "").trim().slice(0, 40);
      const desc = `<${el.tagName.toLowerCase()}> right=${Math.round(elR.right)} left=${Math.round(elR.left)} w=${Math.round(elR.width)} "${txt}"`;
      if (verdict === "real") { real.push(desc); if (real.length >= 6) break; }
      else if (verdict === "scrolled") { if (scrolled.length < 4) scrolled.push(desc); }
      else { if (clipped.length < 4) clipped.push(desc); }
    }
    return { vw, docOverflow, bad: real, scrolled, clipped };
  }, TOL);
}

async function visit(page, label) {
  const m = await measureOverflow(page);
  const okOverflow = m.docOverflow <= TOL;
  const okEls = m.bad.length === 0;
  if (m.scrolled.length) console.log(`INFO ${label}: in-scroller (by design) — ${m.scrolled.slice(0, 2).join(" ; ")}`);
  if (m.clipped.length) console.log(`INFO ${label}: clipped by overflow:hidden — ${m.clipped.slice(0, 2).join(" ; ")}`);
  check(
    `${label}: no horizontal overflow`,
    okOverflow && okEls,
    okOverflow && okEls
      ? ""
      : `docOverflow=${m.docOverflow}px vw=${m.vw}` + (m.bad.length ? ` | past-edge: ${m.bad.slice(0, 3).join(" ; ")}` : "")
  );
}

async function runViewport(browser, name, w, h) {
  console.log(`\n===== VIEWPORT ${name} ${w}x${h} =====`);
  const ctx = await browser.newContext({ viewport: { width: w, height: h } });
  const page = await ctx.newPage();
  const errors = [];
  page.on("console", (m) => { if (m.type() === "error") errors.push(m.text().slice(0, 160)); });
  page.on("pageerror", (e) => errors.push("PAGEERROR: " + String(e).slice(0, 160)));

  const waitText = (t, ms = 20000) =>
    page.waitForFunction(
      (s) => document.body && document.body.innerText.toLowerCase().includes(s.toLowerCase()),
      t, { timeout: ms }
    ).then(() => true).catch(() => false);

  await ctx.addInitScript(() => {
    // skip the first-launch tour — the layout probe is about screens, not
    // the onboarding (db.ts merges partial settings over DEFAULT_SETTINGS)
    try { localStorage.setItem("gullyscore_settings_v1", JSON.stringify({ tourCompleted: true })); } catch (e) {}
  });
  await page.goto(URL, { waitUntil: "load", timeout: 240000 });
  // defensive: walk the tour if the seed ever stops working
  if (await waitText("Step 1 of 8", 20000)) {
    for (let i = 2; i <= 8; i++) {
      const next = page.getByText("Next", { exact: true });
      if (await next.count()) { await next.click().catch(() => {}); await waitText(`Step ${i} of 8`, 8000); }
    }
    await page.getByText("Start Scoring", { exact: true }).click().catch(() => {});
  }
  await waitText("MATCH IN PROGRESS", 60000);

  await visit(page, `${name} home`);

  // letterbox check (web shell): >=768px must read as a centered app column
  if (w >= 768) {
    const lb = await page.evaluate(() => {
      const root = document.getElementById("root");
      if (!root) return null;
      const r = root.getBoundingClientRect();
      return { left: Math.round(r.left), width: Math.round(r.width), vw: window.innerWidth };
    });
    const ok = lb && lb.width <= 640 && Math.abs(lb.left - (lb.vw - lb.left - lb.width)) <= 8;
    check(`${name}: centered app column (letterbox)`, !!ok,
      ok ? `col=${lb.width}px left=${lb.left}` : `root=${JSON.stringify(lb)}`);
  }

  // scoring screen (most complex layout)
  await page.getByText("Resume", { exact: true }).first().click().catch(() => {});
  await waitText("Swap Strike", 15000);
  await page.waitForTimeout(250);
  await visit(page, `${name} scoring`);
  // wicket sheet open state (core control — must open at every size)
  await page.getByText("WICKET", { exact: true }).first().click().catch(() => {});
  const wicketOpen = await waitText("Select Dismissal Type", 8000);
  if (wicketOpen) {
    await page.waitForTimeout(250);
    await visit(page, `${name} wicket-sheet`);
    await page.getByText("Close", { exact: true }).first().click().catch(() => {});
    await page.waitForTimeout(200);
  } else {
    check(`${name} wicket-sheet opens`, false, "WICKET button did not reveal 'Select Dismissal Type'");
  }
  // exit scoring
  await page.getByText("Exit", { exact: true }).first().click().catch(() => {});
  await waitText("Leave Scoring", 6000);
  await visit(page, `${name} exit-sheet`);
  await page.getByText("Leave", { exact: true }).first().click().catch(() => {});
  await waitText("MATCH IN PROGRESS", 8000);

  // Full reload before the tab sweep — same pattern the 136-check E2E suite
  // uses: the SPA's renderer heap grows across screen switches (SQLite wasm
  // + RN-web view churn) and the renderer dies after ~12 states on this
  // 3.9 GB box. A reload resets it; localStorage keeps tour/match state.
  await page.reload({ waitUntil: "load", timeout: 240000 });
  await waitText("MATCH IN PROGRESS", 60000);

  for (const [tab, marker] of [
    ["Teams", "Bandra Blasters"],
    ["Tournaments", "League"],
    ["Stats", "Most Wickets"],
    ["Settings", "Data & Sync Status"],
    ["Help", "guide"],
  ]) {
    await page.getByText(tab, { exact: true }).first().click().catch(() => {});
    await waitText(marker, 10000);
    await page.waitForTimeout(200);
    await visit(page, `${name} ${tab.toLowerCase()}`);
  }

  // Match detail (completed seeded match): summary + MVP + segmented tabs.
  // Reload first: deterministic Home state (SPA heap reset too).
  await page.reload({ waitUntil: "load", timeout: 240000 });
  await waitText("MATCH IN PROGRESS", 60000);
  await page.getByText("View Scorecard", { exact: true }).first().click().catch(() => {});
  const detailOpen = await waitText("Player of the Match (MVP)", 10000);
  if (detailOpen) {
    await page.waitForTimeout(300);
    await visit(page, `${name} match-detail`);
    await page.getByText("Scorecard", { exact: true }).first().click().catch(() => {});
    await waitText("Batting", 8000);
    await page.waitForTimeout(300);
    await visit(page, `${name} match-detail-scorecard`);
  } else {
    check(`${name} match-detail opens`, false, "'View Scorecard' did not open match detail");
  }

  // Match setup — the densest form (team pickers, overs stepper, rules).
  // Fresh reload again so we start from a clean Home.
  await page.reload({ waitUntil: "load", timeout: 240000 });
  await waitText("MATCH IN PROGRESS", 60000);
  await page.getByText("New Match", { exact: true }).first().click().catch(() => {});
  const setupOpen = await waitText("Start Match & Open Live Scorer", 10000);
  if (setupOpen) {
    await page.waitForTimeout(400);
    await visit(page, `${name} match-setup`);
  } else {
    check(`${name} match-setup opens`, false, "'New Match' did not open the setup screen");
  }
  check(`${name}: zero console/page errors`, errors.length === 0, errors.slice(0, 2).join(" | "));
  await ctx.close();
}

(async () => {
  for (const [name, w, h] of VIEWPORTS) {
    // fresh browser per viewport: isolates renderer crashes AND returns all
    // memory to the OS before the next (heavy) RN-web page-load sequence
    let browser = null;
    try {
      browser = await chromium.launch({
        args: ["--no-sandbox", "--disable-dev-shm-usage"],
      });
      await runViewport(browser, name, w, h);
    } catch (e) {
      check(`${name}: viewport run completed`, false, String(e).slice(0, 140));
    } finally {
      if (browser) await browser.close().catch(() => {});
    }
  }
  console.log(failures.length ? `\nRESPONSIVE_FAILURES: ${failures.length}` : "\nALL_RESPONSIVE_CHECKS_PASSED");
  process.exit(failures.length ? 1 : 0);
})();
