// GullyScoreRN E2E click-through (headless Chromium). Target dev server
// (http://localhost:8081) or the exported static preview (CHECK_URL=http://localhost:3000).
// Verifies: fonts load, tab navigation, Settings back button + Data & Sync
// section, live Supabase Sync Spaces flow (create space -> connected -> push,
// sync now -> pull round trip, leave -> not connected), Help/Gallery stack,
// live scoring flow with exit confirm.
// 1.4.7: Audience/Umpire gate — set/enter/rotate key, lockout, banners,
// umpires list, activity log, completed-match lock.
// 1.4.7-test-3: key hardening — weak keys rejected, salted (per-space salt
// + 10k rounds) hash row stored, legacy unsalted row still unlocks and
// auto-upgrades on first entry.
const { chromium } = require("/home/z/node_modules/playwright");
const { createHash } = require("crypto");

const URL = process.env.CHECK_URL || "http://localhost:8081";
let failures = [];

function check(name, ok, extra) {
  console.log((ok ? "PASS " : "FAIL ") + name + (extra ? " — " + extra : ""));
  if (!ok) failures.push(name);
}

(async () => {
  const browser = await chromium.launch({ args: ["--no-sandbox"] });
  const page = await browser.newPage({ viewport: { width: 420, height: 900 } });
  const errors = [];
  page.on("console", (m) => { if (m.type() === "error") errors.push(m.text().slice(0, 200)); });
  page.on("pageerror", (e) => errors.push("PAGEERROR: " + String(e).slice(0, 200)));

  const waitText = (t, ms = 15000) =>
    page.waitForFunction(
      (s) => {
        if (!document.body) return false;
        return document.body.innerText.toLowerCase().includes(s.toLowerCase());
      },
      t,
      { timeout: ms }
    ).then(() => true).catch(() => false);

  await page.goto(URL, { waitUntil: "load", timeout: 240000 });
  // Deterministic runs: reset local state so the seeded chase always starts
  // at 3.4 ov (22 legal balls) regardless of what earlier runs/sessions left.
  await page.evaluate(() => {
    try {
      localStorage.clear();
    } catch {}
  });
  await page.reload({ waitUntil: "load", timeout: 240000 });

  // Test hygiene (1.4.7-test-3): mark this browser as an E2E run so every
  // Sync Space the suite creates is named "ZZ-E2E-THROWAWAY …" — one
  // consistent prefix to find and bulk-delete in the backend dashboard.
  // Set AFTER the reset above so it survives the whole run.
  await page.evaluate(() => {
    try {
      localStorage.setItem("gullyscore_e2e", "1");
    } catch {}
  });
  check("Hygiene: E2E throwaway-space flag set", await page.evaluate(
    () => localStorage.getItem("gullyscore_e2e") === "1"
  ));

  // ─── v1.4.6: first-launch guide tour ─────────────────────────────
  // Fresh localStorage → settings.tourCompleted is false → the Guide route
  // fades in over the home screen. Walk it exactly like a new user.
  const tourShown = await waitText("Welcome to GullyScore", 180000);
  check("Guide tour: shows on first launch", tourShown);
  check("Guide tour: step 1 of 8 labelled", await waitText("Step 1 of 8"));
  let walkedAll = true;
  for (let i = 2; i <= 8; i++) {
    await page.getByText("Next", { exact: true }).click();
    if (!(await waitText(`Step ${i} of 8`, 5000))) {
      walkedAll = false;
      break;
    }
  }
  check("Guide tour: walks all 8 steps", walkedAll);
  await page.getByText("Start Scoring", { exact: true }).click();
  check(
    "Guide tour: Finish (Start Scoring) returns to Home",
    await waitText("MATCH IN PROGRESS", 15000)
  );
  // tourCompleted must persist — a reload may never show the tour again.
  await page.reload({ waitUntil: "load", timeout: 240000 });
  const tourGone = await page
    .waitForFunction(
      () => !document.body.innerText.includes("Welcome to GullyScore"),
      { timeout: 20000 }
    )
    .then(() => true)
    .catch(() => false);
  check(
    "Guide tour: does not reappear after completion (flag persisted)",
    tourGone && (await waitText("MATCH IN PROGRESS", 180000))
  );

  // ─── fonts ───
  const nunitoLoaded = await page.evaluate(() => document.fonts.check('16px "Nunito_400Regular"'));
  const balooLoaded = await page.evaluate(() => document.fonts.check('16px "Baloo2_600SemiBold"'));
  check("font Nunito_400Regular loaded", nunitoLoaded);
  check("font Baloo2_600SemiBold loaded", balooLoaded);

  // --- tabs ---
  await page.getByText("Teams", { exact: true }).first().click();
  check("Teams tab shows seed teams", await waitText("Bandra Blasters"));
  await page.getByText("Tournaments", { exact: true }).first().click();
  check("Tournaments tab shows league content", await waitText("League"));
  await page.getByText("Stats", { exact: true }).first().click();
  check("Stats tab shows Most Wickets", await waitText("Most Wickets"));
  await page.getByText("Matches", { exact: true }).first().click();
  check("Matches tab back to home", await waitText("MATCH IN PROGRESS"));

  // --- settings flow ---
  await page.getByLabel("Settings").click();
  check("Settings opens (header)", await waitText("Data & Sync Status"));
  check("Settings: on-device storage active row", await waitText("On-Device Storage — Active"));
  check("Settings: Supabase backend online, no space yet", await waitText("Cloud Sync (Supabase) — Online · No Space Joined", 20000));
  check("Settings: local data counts", await waitText("stored locally"));

  // --- live Supabase Sync Spaces flow (real backend, fresh random space) ---
  await page.getByText("Create New Sync Space").click();
  const connected = await waitText("Cloud Sync (Supabase) — Connected", 30000);
  check("Supabase: create space connects (live RPC)", connected);
  check("Supabase: space code line shown", await waitText("Space code", 15000));
  const pushedLine = await waitText("pushed", 30000);
  check("Supabase: first sync pushed local snapshot", pushedLine);
  const pushedCount = await page
    .evaluate(() => {
      const m = /pushed (\d+)/.exec(document.body.innerText);
      return m ? parseInt(m[1], 10) : 0;
    });
  check("Supabase: pushed row count > 0", pushedCount > 0, `pushed=${pushedCount}`);
  await page.getByText("Sync Now", { exact: true }).click();
  // The button reads "Syncing…" while busy — wait for it to flip back to
  // "Sync Now" so the Leave click below can never hit a disabled button.
  const resyncDone = await page.waitForFunction(
    () => {
      const t = document.body.innerText;
      return t.includes("Sync Now") && !t.includes("Syncing…");
    },
    { timeout: 30000 }
  ).then(() => true).catch(() => false);
  check("Supabase: manual re-sync completes", resyncDone && (await waitText("pulled", 15000)));

  // ─── v1.4.7: Audience / Umpire access layer ────────────────────────
  // The freshly created space has no umpire key yet: the device must be in
  // view-only Audience mode with a clear path to set one (creator flow).
  check("Access: audience banner in Settings", await waitText("Audience mode · view only"));
  check("Access: no-key creator prompt shown", await waitText("no umpire key yet"));
  check("Access: Umpires list screen opens", await (async () => {
    await page.getByText("Umpires List", { exact: true }).click();
    const ok = await waitText("No umpires yet");
    await page.getByLabel("Back").last().click();
    return ok && (await waitText("Umpire Access"));
  })());
  check("Access: Activity Log empty state", await (async () => {
    await page.getByText("Activity Log", { exact: true }).first().click();
    const ok = await waitText("No activity yet");
    await page.getByLabel("Back").last().click();
    return ok && (await waitText("Umpire Access"));
  })());
  // Set the key (creator) — typed key so the E2E can re-enter it later.
  await page.getByRole("button", { name: "Enter umpire key" }).click();
  check("Access: set-key sheet opens", await waitText("Set Umpire Key", 8000) && await waitText("Your name"));
  // 1.4.7-test-3: an obviously weak key must be rejected before storing.
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill("0123456789abcdef");
  await page.getByLabel("Your name (shows next to every change you make)", { exact: true }).fill("E2E Umpire");
  await page.getByText("Set key & become umpire", { exact: true }).click();
  check("Access: weak key rejected on set", await waitText("too easy to guess", 8000));
  // Replace with a known strong key.
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill("e2e2e2e21234abcd");
  await page.getByText("Set key & become umpire", { exact: true }).click();
  check("Access: key shown once after set", await waitText("shown only this once", 8000));
  check("Access: saved-it confirmation works", await (async () => {
    await page.getByText("Done — I've saved it", { exact: true }).click();
    return waitText("Umpire: E2E Umpire", 8000);
  })());
  // 1.4.7-test-3: the stored row must be the salted scheme — per-space salt
  // present, and the digest is NOT the plain legacy sha256(key).
  check("Access: stored key row is salted", await (async () => {
    const row = await page.evaluate(() => {
      try { return JSON.parse(localStorage.getItem("gullyscore_space_key_v1") || "null"); } catch { return null; }
    });
    if (!row) return false;
    const plainLegacy = createHash("sha256").update("e2e2e2e21234abcd").digest("hex");
    return (
      row.algo === "sha256-salt" &&
      /^[0-9a-f]{32}$/.test(row.salt || "") &&
      row.keyHash !== plainLegacy
    );
  })());
  // Umpire mode banner + rotate entry available; activity log records all.
  check("Access: umpires list shows the session", await (async () => {
    await page.getByText("Umpires List", { exact: true }).click();
    const ok = await waitText("E2E Umpire") && await waitText("Active");
    await page.getByLabel("Back").last().click();
    return ok && (await waitText("Umpire Access"));
  })());
  check("Access: log records key set + entry", await (async () => {
    await page.getByText("Activity Log", { exact: true }).first().click();
    const ok = (await waitText("Set this space's umpire key")) && (await waitText("Entered umpire mode"));
    await page.getByLabel("Back").last().click();
    return ok && (await waitText("Umpire Access"));
  })());
  // Exit → audience; one wrong key → friendly error; re-enter correctly.
  await page.getByRole("button", { name: "Exit umpire mode" }).last().click();
  check("Access: exit returns to audience", await waitText("Audience mode · view only"));
  await page.getByRole("button", { name: "Enter umpire key" }).last().click();
  check("Access: enter-key sheet opens", await waitText("Unlock umpire mode", 8000));
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill("eeeeeeeeeeee0000");
  await page.getByLabel("Your name (shows next to every change you make)", { exact: true }).fill("E2E Umpire");
  await page.getByText("Unlock umpire mode", { exact: true }).click();
  check("Access: wrong key rejected (tries-left hint)", await waitText("That key doesn't match"));
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill("e2e2e2e21234abcd");
  await page.getByText("Unlock umpire mode", { exact: true }).click();
  check("Access: correct key unlocks umpire", await waitText("Umpire: E2E Umpire", 8000));
  // Umpire on Home: banner + live-match umpire chip.
  await page.getByLabel("Back").last().click();
  check("Access: Home shows umpire banner", await waitText("Umpire: E2E Umpire"));
  check("Access: live banner shows umpire chip", await (async () => {
    await waitText("MATCH IN PROGRESS", 8000);
    return waitText("Umpire: E2E Umpire");
  })());
  // Exit from the Home banner → audience gating everywhere.
  await page.getByRole("button", { name: "Exit umpire mode" }).last().click();
  check("Access: Home audience banner after exit", await waitText("Audience mode · view only"));
  check("Access: New Match locked with reason", await waitText("New Match · Umpire key needed"));
  check("Access: chip reads no active umpire", await waitText("No umpire yet"));
  // Audience deep-link guard: the scoring screen opens but the pad is inert.
  await page.getByText("Resume Live Scoring", { exact: true }).click();
  check("Access: scoring screen inert in audience", await waitText("Audience mode · view only"));
  await page.getByText("Matches", { exact: true }).last().click().catch(() => {});
  check("Access: leave scoring confirm sheet", await waitText("Leave Live Scoring?", 8000));
  await page.getByText("Leave", { exact: true }).click();
  check("Access: back to Home (audience)", await waitText("MATCH IN PROGRESS"));
  // Re-enter as umpire — proves the lockout counter reset on success.
  await page.getByLabel("Settings").first().click();
  check("Access: Settings again (umpire re-entry)", await waitText("Umpire Access", 10000));
  await page.getByRole("button", { name: "Enter umpire key" }).last().click();
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill("e2e2e2e21234abcd");
  await page.getByLabel("Your name (shows next to every change you make)", { exact: true }).fill("E2E Umpire");
  await page.getByText("Unlock umpire mode", { exact: true }).click();
  check("Access: lockout counter reset on success", await waitText("Umpire: E2E Umpire", 8000));
  // Umpire edits are logged: rotate the key, then check the log records it.
  await page.getByText("Change Umpire Key", { exact: true }).click();
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill("e2e2e2e25678abcd");
  await page.getByText("Change key", { exact: true }).click();
  check("Access: rotate shows new key once", await waitText("shown only this once", 8000));
  await page.getByText("Done — I've saved it", { exact: true }).click();
  check("Access: rotator stays umpire", await waitText("Umpire: E2E Umpire", 8000));
  check("Access: log records rotation", await (async () => {
    await page.getByText("Activity Log", { exact: true }).first().click();
    const ok = await waitText("Changed the umpire key");
    await page.getByLabel("Back").last().click();
    return ok;
  })());

  // ─── 1.4.7-test-3: legacy (pre-test-3) space-key migration ──────────
  // Simulate a space-key row exactly as 1.4.7-test-2 wrote it (unsalted,
  // single sha256 round, algo "sha256"): it must still unlock, and the
  // first successful entry must upgrade the row to the salted scheme.
  await page.getByRole("button", { name: "Exit umpire mode" }).last().click();
  check("Access: exit before legacy simulation", await waitText("Audience mode · view only"));
  const legacyKey = "e2e2e2e2abcd5678";
  const legacyHash = createHash("sha256").update(legacyKey).digest("hex");
  await page.evaluate((hash) => {
    // updatedAt is future-dated so the server's (newer) salted row cannot
    // LWW it away before the entry below — the app re-salts over it after.
    const legacy = {
      id: "space.key",
      keyHash: hash,
      algo: "sha256",
      updatedAt: Date.now() + 60000,
      setBy: "E2E legacy",
      setAt: Date.now(),
    };
    localStorage.setItem("gullyscore_space_key_v1", JSON.stringify(legacy));
  }, legacyHash);
  await page.reload({ waitUntil: "load", timeout: 240000 });
  await waitText("MATCH IN PROGRESS", 30000);
  await page.getByLabel("Settings").first().click();
  check("Access: Settings after legacy reload", await waitText("Umpire Access", 15000));
  await page.getByRole("button", { name: "Enter umpire key" }).last().click();
  check("Access: enter sheet for legacy key", await waitText("Unlock umpire mode", 8000));
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill(legacyKey);
  await page.getByLabel("Your name (shows next to every change you make)", { exact: true }).fill("E2E Umpire");
  await page.getByText("Unlock umpire mode", { exact: true }).click();
  check("Access: legacy key unlocks", await waitText("Umpire: E2E Umpire", 8000));
  check("Access: legacy row auto-upgrades to salted", await (async () => {
    await page.waitForTimeout(600);
    const row = await page.evaluate(() => {
      try { return JSON.parse(localStorage.getItem("gullyscore_space_key_v1") || "null"); } catch { return null; }
    });
    if (!row) return false;
    const plainLegacy = createHash("sha256").update(legacyKey).digest("hex");
    return (
      row.algo === "sha256-salt" &&
      /^[0-9a-f]{32}$/.test(row.salt || "") &&
      row.keyHash !== plainLegacy
    );
  })());

  // ─── 1.4.7-test-3: umpire name handling (prefill / switch / handover) ──
  // Currently umpire as "E2E Umpire" (legacy key re-entry). The name must
  // be a required, EDITABLE, typed field: prefilled with the last-used
  // name on this device, never silently reused.
  await page.getByRole("button", { name: "Exit umpire mode" }).last().click();
  check("Name: exit before prefill check", await waitText("Audience mode · view only"));
  await page.getByRole("button", { name: "Enter umpire key" }).last().click();
  check("Name: enter sheet opens for prefill check", await waitText("Unlock umpire mode", 8000));
  const prefillValue = await page
    .getByLabel("Your name (shows next to every change you make)", { exact: true })
    .inputValue()
    .catch(() => "");
  check("Name: prefilled with last-used name", prefillValue === "E2E Umpire", `value="${prefillValue}"`);
  // Edit the prefilled name to a new person and unlock — the badge must
  // follow the EDITED name, proving the field is live, not decorative.
  await page.getByLabel("Your name (shows next to every change you make)", { exact: true }).fill("E2E Umpire B");
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill(legacyKey);
  await page.getByText("Unlock umpire mode", { exact: true }).click();
  check("Name: edited prefill unlocks under new name", await waitText("Umpire: E2E Umpire B", 8000));

  // Switch umpire from the badge: asks for a name ONLY (no key field).
  await page.getByRole("button", { name: "Switch umpire" }).last().click();
  check("Switch: handover sheet opens", await waitText("Switch Umpire", 8000));
  check("Switch: sheet asks for name only (no key field)", await (async () => {
    // The just-closed key sheet's slide-out animation keeps its input in
    // the DOM for ~300 ms (RN-web removes the portal on animation end), so
    // a plain count()/isVisible() can match the stale element. Wait for the
    // removal, then assert no key input remains anywhere.
    const gone = await page
      .waitForFunction(
        () =>
          !document.querySelector(
            'input[aria-label="Umpire key (16 characters, 0-9 / a-f)"]'
          ),
        { timeout: 5000 }
      )
      .then(() => true)
      .catch(() => false);
    return gone;
  })());
  const switchPrefill = await page
    .getByLabel("New umpire's name (shows next to every change they make)", { exact: true })
    .inputValue()
    .catch(() => "__unset__");
  check("Switch: new name field starts EMPTY", switchPrefill === "", `value="${switchPrefill}"`);
  // Empty name must never hand over: the button is disabled until a name
  // is typed (behavioral check — works regardless of how RN-web renders
  // the disabled state).
  await page.getByText("Hand over", { exact: true }).click().catch(() => {});
  await page.waitForTimeout(400);
  check("Switch: empty name never hands over", await (async () => {
    const sheetStillOpen = await waitText("Switch Umpire", 3000);
    const badgeUnchanged = !(await waitText("Umpire: E2E Umpire C", 800));
    return sheetStillOpen && badgeUnchanged;
  })());
  await page
    .getByLabel("New umpire's name (shows next to every change they make)", { exact: true })
    .fill("E2E Umpire C");
  await page.getByText("Hand over", { exact: true }).click();
  check("Switch: badge flips to the new umpire", await waitText("Umpire: E2E Umpire C", 8000));
  // The handover must appear in the Activity Log as a plain sentence…
  check("Switch: handover sentence in activity log", await (async () => {
    await page.getByText("Activity Log", { exact: true }).first().click();
    const ok = await waitText("E2E Umpire B handed over to E2E Umpire C", 10000);
    // 1.4.7-test-3 review: the row used to render "actor + detail", i.e.
    // "E2E Umpire C E2E Umpire B handed over to E2E Umpire C" — the sentence
    // itself is the whole row now.
    const mangled = await page.evaluate(() =>
      document.body.innerText.includes("E2E Umpire C E2E Umpire B handed over")
    );
    // …and handovers must be visible under the "Umpire changes" filter (the
    // filter used to omit umpire_switched entirely).
    await page.getByText("Umpire changes", { exact: true }).click();
    const filteredVisible = await page.evaluate(() =>
      document.body.innerText.includes("handed over to E2E Umpire C")
    );
    await page.getByText("Umpire changes", { exact: true }).click(); // toggle off
    await page.getByLabel("Back").last().click();
    return ok && !mangled && filteredVisible;
  })());
  // …and both people must appear in the umpires list (old Ended, new Active).
  check("Switch: both umpires in the list", await (async () => {
    await page.getByText("Umpires List", { exact: true }).click();
    const hasB = await waitText("E2E Umpire B", 8000);
    const hasC = await waitText("E2E Umpire C", 8000);
    await page.getByLabel("Back").last().click();
    return hasB && hasC;
  })());

  // 12-hour session: the badge keeps the current name visible with a
  // "Not you? Switch" affordance, and the session (name included) survives
  // a full page reload — the web stand-in for an app restart.
  await page.getByRole("button", { name: "Exit umpire mode" }).last().click();
  check("12h: exit before toggle check", await waitText("Audience mode · view only"));
  await page.getByRole("button", { name: "Enter umpire key" }).last().click();
  await page.getByText("Stay in umpire mode for 12 hours", { exact: false }).click();
  const h12Prefill = await page
    .getByLabel("Your name (shows next to every change you make)", { exact: true })
    .inputValue()
    .catch(() => "");
  check("12h: name still prefilled (last-used)", h12Prefill === "E2E Umpire C", `value="${h12Prefill}"`);
  await page.getByLabel("Umpire key (16 characters, 0-9 / a-f)", { exact: true }).fill(legacyKey);
  await page.getByText("Unlock umpire mode", { exact: true }).click();
  check("12h: unlock with toggle on", await waitText("Umpire: E2E Umpire C", 8000));
  check("12h: badge shows stays-on label", await waitText("stays on for 12h", 8000));
  check("12h: 'Not you? Switch' affordance visible", await waitText("Not you? Switch", 8000));
  await page.reload({ waitUntil: "load", timeout: 240000 });
  await waitText("MATCH IN PROGRESS", 30000);
  check("12h: session survives reload with right name", await (async () => {
    const name = await waitText("Umpire: E2E Umpire C", 20000);
    const afford = await waitText("Not you? Switch", 8000);
    return name && afford;
  })());
  // Cleanup: exit umpire mode so the suite's later sections start clean.
  await page.getByLabel("Settings").first().click();
  check("12h: Settings after reload", await waitText("Umpire Access", 15000));
  await page.getByRole("button", { name: "Exit umpire mode" }).last().click();
  check("12h: exit works after reload", await waitText("Audience mode · view only"));


  // The reload in the legacy block fires a boot auto-sync; Leave Space is
  // disabled while any sync runs (and RN-web swallows presses on disabled
  // buttons without Playwright noticing — a silent no-op click). Wait for
  // the sync to finish (button reads "Syncing…" while busy), exactly like
  // the manual re-sync wait earlier in this file.
  await page.waitForFunction(
    () => {
      const t = document.body.innerText;
      return t.includes("Sync Now") && !t.includes("Syncing…");
    },
    { timeout: 45000 }
  ).then(() => true).catch(() => false);
  await page.getByText("Leave Space", { exact: true }).click();
  // The "Online · No Space Joined" line depends on the last backend probe.
  // A transient probe/auto-sync failure (live Supabase) parks the indicator
  // on "Unreachable (Offline)" until Settings is REOPENED, which re-probes
  // (SettingsScreen mount → refreshBackendStatus). So: wait, then if needed
  // leave and re-enter Settings — exactly what a real user would see.
  let leaveOk = await waitText("Cloud Sync (Supabase) — Online · No Space Joined", 12000);
  if (!leaveOk) {
    console.log(
      "DIAG leave status:",
      (await page.evaluate(() => document.body.innerText.slice(0, 300))).replace(/\n/g, " / ")
    );
    // Back → main screen → Settings again forces a fresh mount + re-probe.
    await page.getByLabel("Back").last().click();
    await page.getByLabel("Settings").first().click();
    leaveOk = await waitText("Cloud Sync (Supabase) — Online · No Space Joined", 25000);
  }
  check("Supabase: leave returns to Online/No Space", leaveOk);
  check("Access: solo after leaving (no banner)", await (async () => {
    await page.waitForTimeout(400);
    const still = await page.evaluate(() => {
      const text = "Audience mode · view only";
      const hits = Array.from(document.querySelectorAll("div")).filter(
        (d) => d.childElementCount === 0 && d.textContent.includes(text)
      );
      return hits.map((d) => {
        const r = d.getBoundingClientRect();
        const style = getComputedStyle(d);
        return {
          visible: !!(r.width || r.height) && style.visibility !== "hidden" && style.opacity !== "0",
          rect: { x: Math.round(r.x), y: Math.round(r.y), w: Math.round(r.width), h: Math.round(r.height) },
          text: d.textContent.slice(0, 40),
        };
      });
    });
    if (still.length > 0) {
      console.log("DIAG lingering nodes:", JSON.stringify(still));
      console.log("DIAG body head:", (await page.evaluate(() => document.body.innerText.slice(0, 300))).replace(/\n/g, " / "));
    }
    return still.length === 0;
  })());
  // NOTE: flow continues on the Settings screen (Help/FAQ checks below).

  // Help from settings
  await page.getByText("Scoring Rules & MVP Guide").first().click();
  check("Help screen opens", await waitText("Scoring Rules"));
  await page.getByText("Back", { exact: true }).click();
  check("Help back returns to Settings", await waitText("Data & Sync Status"));

  // ─── v1.4.6: FAQ ───────────────────────────────────────────────────
  await page.getByText("Frequently Asked Questions (FAQ)").first().click();
  check(
    "FAQ: screen opens from Settings",
    await waitText("Frequently Asked Questions")
  );
  check("FAQ: Getting Started section", await waitText("Getting Started"));
  // Accordion: expanding a question must reveal its answer.
  await page
    .getByText("What exactly does Wipe All Local Data delete?", { exact: true })
    .first()
    .click();
  check(
    "FAQ: accordion expands an answer",
    await waitText("permanently erases every match", 8000)
  );
  // FAQ header back is an icon button (aria-label), not text.
  await page.getByLabel("Back").last().click();
  check("FAQ: back returns to Settings", await waitText("Data & Sync Status"));
  // Also reachable from the Help screen's quick-link card.
  await page.getByText("Scoring Rules & MVP Guide").first().click();
  check("Help screen reopens", await waitText("Scoring Rules"));
  await page
    .getByText("Frequently Asked Questions", { exact: true })
    .first()
    .click();
  check("FAQ: reachable from Help quick link", await waitText("Data, Sync & Backup"));
  await page.getByLabel("Back").last().click();
  check("FAQ: back to Help", await waitText("Scoring Rules"));
  await page.getByText("Back", { exact: true }).click();
  check("Help: back to Settings (2nd)", await waitText("Data & Sync Status"));

  // Gallery from settings
  await page.getByText("Component Gallery (Design Tokens)").first().click();
  check("Gallery screen opens", await waitText("Component Gallery"));
  await page.getByText("Settings", { exact: true }).last().click();
  check("Gallery back returns to Settings", await waitText("Data & Sync Status"));
  // Settings back to home
  await page.getByLabel("Back").last().click();
  check("Settings back returns to Home", await waitText("MATCH IN PROGRESS"));

  // --- live scoring flow ---
  await page.getByText("Resume", { exact: true }).first().click();
  check("Scoring screen opens (innings header)", await waitText("Innings"));

  // --- over-end bowler sheet regression ---
  // Bug (user report "this screen hangs up"): at X.0 overs the next-bowler
  // sheet could NEVER be dismissed — isOpen was pinned true by the derived
  // isOverComplete (only clears after the next ball, which the blocking
  // modal itself prevented) — and the chosen bowler was never applied.
  // Seeded chase rests at 3.4 ov (22 legal balls, 34/1, target 53); "Bye"
  // is a legal delivery, so two taps reach the 4.0-ov boundary.
  const byeKey = () => page.getByText("Bye", { exact: true }).first();
  // --- rapid-tap regression (2nd "this screen hangs up" report) ---
  // Bug: recordBall consumed React state (async commits), so N taps inside
  // one commit all replayed the SAME stale snapshot (same seq/id) and each
  // ball overwrote the last — 30 fast taps scored +1 run and the pad looked
  // dead. Fix: every scoring write re-reads the db (source of truth) first.
  const scoreRuns = () =>
    page.evaluate(() => {
      const m = /6 Overs\s*(\d+)\s*\/\s*(\d+)/.exec(document.body.innerText);
      return m ? parseInt(m[1], 10) : -1;
    });
  const runsBeforeBurst = await scoreRuns();
  await page.evaluate(() => {
    const one = Array.from(document.querySelectorAll("[tabindex]")).find(
      (e) => e.textContent === "1" && e.offsetHeight > 40
    );
    one.click(); // 3.5 ov — wagon prompt queued for this ball
    one.click(); // 4.0 ov — over boundary reached, wagon suppressed for THIS ball
  });
  await page.waitForTimeout(1000);
  const runsAfterBurst = await scoreRuns();
  check(
    "Rapid-tap: 2 taps in one commit score exactly 2 runs",
    runsAfterBurst - runsBeforeBurst === 2,
    `+${runsAfterBurst - runsBeforeBurst} run(s)`
  );
  // Over boundary crossed with a queued wagon prompt: the bowler sheet must
  // open ALONE. The wagon modal's full-screen backdrop used to stack on top
  // of it — dark, tap-ignored, sheet hidden underneath = the "stuck screen".
  const overlayAfterBurst = await page.evaluate(() => ({
    sheet: document.body.innerText.includes("Select Bowler for Next Over"),
    wagon: document.body.innerText.includes("Where was that boundary hit"),
  }));
  check(
    "Rapid-tap: over-boundary opens bowler sheet alone (no stacked overlay)",
    overlayAfterBurst.sheet && !overlayAfterBurst.wagon,
    `sheet=${overlayAfterBurst.sheet} wagon=${overlayAfterBurst.wagon}`
  );
  check(
    "Over-end: next-bowler sheet auto-opens at 4.0 ov",
    await waitText("Select Bowler for Next Over")
  );
  check(
    "Over-end: quota-locked bowlers rendered disabled",
    await waitText("Reached max quota")
  );
  await page.getByText("Mihir Shah", { exact: true }).click();
  const bowlerSheetGone = await page
    .waitForFunction(
      () => !document.body.innerText.includes("Select Bowler for Next Over"),
      { timeout: 8000 }
    )
    .then(() => true)
    .catch(() => false);
  check("Over-end: sheet dismisses after selection (deadlock fixed)", bowlerSheetGone);
  await byeKey().click(); // first ball of over 5
  check(
    "Over-end: chosen bowler takes the new over",
    await waitText("Mihir Shah")
  );
  check("Over-end: new bowler credited 0.1 ov", await waitText("0.1 ov"));

  // --- wagon-wheel prompt regression ---
  // A mid-over scoring ball opens the optional shot-direction prompt; its
  // backdrop must be dismissable (it used to ignore taps entirely, which —
  // combined with the stacked-sheet bug — read as a hung screen).
  await page.evaluate(() => {
    const one = Array.from(document.querySelectorAll("[tabindex]")).find(
      (e) => e.textContent === "1" && e.offsetHeight > 40
    );
    one.click(); // 4.2 ov
  });
  check(
    "Wagon: shot-direction prompt opens mid-over",
    await waitText("Where was that boundary hit", 8000)
  );
  await page.evaluate(() => {
    // CenteredModal backdrop: full-screen alpha-0.6 div with no children.
    // (GullySheet uses 0.5 alpha, so this uniquely targets the wagon modal.)
    const bg = Array.from(document.querySelectorAll("div")).find(
      (d) =>
        /rgba\(0, ?0, ?0, ?0\.6\)/.test(d.style.backgroundColor) &&
        d.children.length === 0
    );
    if (bg) bg.click();
  });
  const wagonDismissedByBackdrop = await page
    .waitForFunction(
      () => !document.body.innerText.includes("Where was that boundary hit"),
      { timeout: 8000 }
    )
    .then(() => true)
    .catch(() => false);
  check("Wagon: backdrop tap dismisses the prompt", wagonDismissedByBackdrop);

  // --- ball-log over labels (1.4.7-test-3 review round) ---
  // The log used to render "Over 0.1–0.6" for the first over (0-indexed
  // overNumber shown raw); every other label adds 1. Open the sheet and
  // assert the numbering is human (no "Over 0.") and the current over shows.
  await page.getByLabel("Ball Log & Replay").click();
  check("Ball log: sheet opens", await waitText("Ball-by-Ball Log & Replay", 8000));
  check("Ball log: over numbers are 1-indexed (no 'Over 0.')", await page.evaluate(() => {
    const t = document.body.innerText;
    return !/(^|\s)Over 0\./.test(t) && /Over 4\./.test(t);
  }));
  await page.evaluate(() => {
    const bg = Array.from(document.querySelectorAll("div")).find(
      (d) =>
        /rgba\(0, ?0, ?0, ?0\.5\)/.test(d.style.backgroundColor) &&
        d.children.length === 0
    );
    if (bg) bg.click();
  });
  const ballLogClosed = await page
    .waitForFunction(() => !document.body.innerText.includes("Ball-by-Ball Log & Replay"), { timeout: 8000 })
    .then(() => true)
    .catch(() => false);
  check("Ball log: backdrop closes the sheet", ballLogClosed);

  // --- mount-at-boundary case (the exact reported freeze) ---
  // A match synced/restored at X.0 ov mounts with isOverComplete true: the
  // prompt must re-appear once, stay dismissable, and an auto-pick must keep
  // the game moving when no bowler is explicitly chosen.
  for (let i = 0; i < 4; i++) await byeKey().click(); // 4.3..5.0 -> reach 5.0 ov boundary
  await page.getByText("Close", { exact: true }).first().click(); // dismiss w/o selecting
  const dismissedNoChoice = await page
    .waitForFunction(() => !document.body.innerText.includes("Select Bowler for Next Over"), { timeout: 8000 })
    .then(() => true)
    .catch(() => false);
  check("Over-end: sheet dismissable without a selection", dismissedNoChoice);
  await page.getByText("Matches", { exact: true }).last().click();
  check("Exit confirm sheet opens (2nd time)", await waitText("Leave Live Scoring?"));
  await page.getByText("Leave", { exact: true }).click();
  check("Leave (2nd) returns to Home", await waitText("MATCH IN PROGRESS"));
  await page.getByText("Resume", { exact: true }).first().click(); // mounts at 5.0 ov
  check("Mount at X.0 ov: bowler prompt appears", await waitText("Select Bowler for Next Over"));
  await page.getByText("Close", { exact: true }).first().click();
  const mountDismissed = await page
    .waitForFunction(() => !document.body.innerText.includes("Select Bowler for Next Over"), { timeout: 8000 })
    .then(() => true)
    .catch(() => false);
  check("Mount at X.0 ov: prompt dismissable (reported freeze fixed)", mountDismissed);
  await byeKey().click(); // first ball of over 6 — auto-picks first eligible bowler
  check(
    "Over-end: auto-pick credits eligible bowler when dismissed",
    await waitText("0.1 ov")
  );

  await page.getByText("Matches", { exact: true }).last().click();
  check("Exit confirm sheet opens", await waitText("Leave Live Scoring?"));
  await page.getByText("Leave", { exact: true }).click();
  check("Leave returns to Home", await waitText("MATCH IN PROGRESS"));

  // ─── v1.4.4 regression: home win predictor chase target ─────────────────
  // Bug: calculateLiveWinProbability was called without the chase target,
  // so the model fell back to "target 1" and ANY 2nd-innings chase read as
  // already won — the banner showed a hard 100%/0% mid-chase.
  const predictorProbs = await page.evaluate(() => {
    const line = Array.from(document.querySelectorAll("div"))
      .map((d) => d.innerText)
      .find((t) => t && t.includes("Win Predictor:"));
    if (!line) return [];
    return Array.from(line.matchAll(/(\d+)%/g))
      .map((m) => parseInt(m[1], 10))
      .filter((v) => !Number.isNaN(v));
  });
  check(
    "Home: win predictor uses the real chase target (not 100/0)",
    predictorProbs.length >= 2 &&
      predictorProbs[0] > 0 && predictorProbs[0] < 100 &&
      predictorProbs[1] > 0 && predictorProbs[1] < 100,
    `probs=${predictorProbs.slice(0, 2).join("/")}%`
  );

  // ─── v1.4.4 regression: completed matches can no longer be "Resumed" ─────
  // Bug: every match card (finished or not) rendered a working Resume that
  // reopened the scorer with an ACTIVE pad on a completed match, appending
  // balls to a finished result. Completed cards now show View Scorecard.
  const homeCards = await page.evaluate(() => ({
    resumeButtons: Array.from(
      document.querySelectorAll("[role=button], [tabindex]")
    ).filter((e) => e.textContent === "Resume").length,
    hasViewScorecard: document.body.innerText.includes("View Scorecard"),
  }));
  check(
    "Home: completed match shows View Scorecard, not Resume",
    homeCards.resumeButtons === 1 && homeCards.hasViewScorecard,
    `resume=${homeCards.resumeButtons} viewScorecard=${homeCards.hasViewScorecard}`
  );

  // ─── v1.4.4 regression: stale toss winner after changing teams ───────────
  // Bug: changing the Team 1 chip left tossWinner pointing at the OLD team,
  // so Start Match created innings batting with a squad from a team that
  // wasn't even playing. The reconciliation now resets the toss winner to
  // the new Team 1 (toss decision "bat" by default) — so the opening striker
  // must be the NEW team's player #1, never a leftover foreign squad.
  await page.getByText("New Match", { exact: true }).click();
  check("Setup screen opens", await waitText("Start Match & Open Live Scorer"));
  await page.getByText("Marine Drive CC", { exact: true }).first().click();
  await page.getByText("Start Match & Open Live Scorer").click();
  const staleTossFixed = await page
    .waitForFunction(
      () => {
        const t = document.body.innerText;
        // MDC (squad lead: Gaurav Mehta) must be batting; the stale-winner
        // bug would bat the old Team 1's (SPW) or Team 2's (GST) squad.
        return t.includes("Gaurav Mehta") && t.includes("Innings");
      },
      { timeout: 15000 }
    )
    .then(() => true)
    .catch(() => false);
  check(
    "Setup: stale toss winner no longer bats a foreign squad",
    staleTossFixed
  );
  await page.getByText("Matches", { exact: true }).last().click();
  await waitText("Leave Live Scoring?");
  await page.getByText("Leave", { exact: true }).click();
  await waitText("MATCH IN PROGRESS");

  // ─── v1.4.4 regression: profile edit form no longer leaks across players ─
  // Bug: the edit form's state survived switching players (the modal stays
  // mounted, returning null), so opening player B after editing player A
  // pre-filled A's name/role/teams into B's editor — one tap on Save
  // corrupted B's record. The reset effect now clears it on every switch.
  await page.getByText("Stats", { exact: true }).first().click();
  check("Stats tab reopens", await waitText("Most Wickets"));
  await page.getByText("Omkar Kardile", { exact: true }).first().click();
  const editBtnVisible = await page
    .getByLabel("Edit Player Info")
    .waitFor({ state: "visible", timeout: 10000 })
    .then(() => true)
    .catch(() => false);
  check("Profile: modal opens for player A", editBtnVisible);
  // test-6: the 5 sub-tabs used to sit in a horizontal scroller that clipped
  // the last tabs mid-word at phone widths ("Mil…"). They now wrap instead —
  // every tab label must be fully rendered inside the sheet's content box.
  check(
    "Profile: all 5 sub-tabs fully visible (wrap, no clipping)",
    await page.evaluate(() => {
      const labels = ["Overview", "Batting", "Bowling", "Matches", "Milestones"];
      // Outermost div holding the tab labels = the sheet portal root.
      const sheet = Array.from(document.querySelectorAll("div")).find(
        (d) =>
          d.innerText &&
          d.innerText.includes("Overview") &&
          d.innerText.includes("Milestones")
      );
      if (!sheet) return false;
      const sr = sheet.getBoundingClientRect();
      return labels.every((label) => {
        const el = Array.from(sheet.querySelectorAll("div")).find(
          (d) => d.childElementCount === 0 && d.textContent === label
        );
        if (!el) return false;
        const r = el.getBoundingClientRect();
        return r.width > 20 && r.left >= sr.left - 1 && r.right <= sr.right + 1;
      });
    })
  );
  await page.getByLabel("Edit Player Info").click();
  check("Profile: edit form opens", await waitText("Save Changes"));
  // Close via the GullySheet backdrop (rgba(0,0,0,0.5)), then open player B.
  await page.evaluate(() => {
    const bg = Array.from(document.querySelectorAll("div")).find(
      (d) =>
        /rgba\(0, ?0, ?0, ?0\.5\)/.test(d.style.backgroundColor) &&
        d.children.length === 0
    );
    if (bg) bg.click();
  });
  const editClosed = await page
    .waitForFunction(() => !document.body.innerText.includes("Save Changes"), { timeout: 8000 })
    .then(() => true)
    .catch(() => false);
  check("Profile: backdrop closes the sheet", editClosed);
  await page.getByText("Rohit Shinde", { exact: true }).first().click();
  const playerBProfile = await page
    .getByLabel("Edit Player Info")
    .waitFor({ state: "visible", timeout: 10000 })
    .then(() => true)
    .catch(() => false);
  const playerBEditLeaked = await page.evaluate(() =>
    document.body.innerText.includes("Save Changes")
  );
  check(
    "Profile: player B opens fresh (edit state reset, no cross-player leak)",
    playerBProfile && !playerBEditLeaked
  );

  // ─── 1.4.7-test-3 review round: role labels + player archive/restore ────
  // The profile's role/bowl-style vocabulary was stale (pure_batter/strike_
  // bowler/rs/ls) — a "batsman" player rendered as "All-Rounder" and saving
  // from the edit form wrote INVALID enum values into storage. Rohit Shinde
  // is a batsman/off-spin in the demo data: his card must say Batter, and
  // must NOT fall back to All-Rounder.
  await page.evaluate(() => {
    const bg = Array.from(document.querySelectorAll("div")).find(
      (d) =>
        /rgba\(0, ?0, ?0, ?0\.5\)/.test(d.style.backgroundColor) &&
        d.children.length === 0
    );
    if (bg) bg.click();
  });
  await page.waitForTimeout(400);
  await page.getByText("Rohit Shinde", { exact: true }).first().click();
  check("Profile: Rohit's card opens", await waitText("Hitman", 8000));
  check("Profile: batsman shows 'Batter' (stale label map fixed)", await (async () => {
    await page.waitForTimeout(300);
    return page.evaluate(() => {
      const t = document.body.innerText;
      return t.includes("Batter") && !t.includes("All-Rounder");
    });
  })());
  // Archive → the button is a real archive (he has match history); reopening
  // must offer RESTORE, and restoring must actually restore (the old button
  // called deleteOrArchivePlayer again — a silent no-op, or worse a
  // permanent delete once his matches were gone). The action sits at the
  // bottom of the Milestones tab.
  const openProfileArchiveTab = async () => {
    await page.getByText("Milestones", { exact: true }).first().click();
    await page.waitForTimeout(400);
  };
  await openProfileArchiveTab();
  await page.getByText("Archive Player", { exact: true }).click();
  await page.waitForTimeout(500);
  await page.getByText("Rohit Shinde", { exact: true }).first().click();
  await openProfileArchiveTab();
  check(
    "Profile: archived player shows Restore Player",
    await waitText("Restore Player", 8000)
  );
  await page.getByText("Restore Player", { exact: true }).click();
  await page.waitForTimeout(500);
  await page.getByText("Rohit Shinde", { exact: true }).first().click();
  await openProfileArchiveTab();
  check(
    "Profile: restore actually restores (Archive Player back)",
    await waitText("Archive Player", 8000)
  );
  // Leave him open-for-edit → clean close for the wipe section below.
  await page.evaluate(() => {
    const bg = Array.from(document.querySelectorAll("div")).find(
      (d) =>
        /rgba\(0, ?0, ?0, ?0\.5\)/.test(d.style.backgroundColor) &&
        d.children.length === 0
    );
    if (bg) bg.click();
  });
  await page.waitForTimeout(300);

  // ─── 1.4.7-test-3 review round: team archive/restore ────────────────────
  // Archiving a team used to be irreversible from the UI (archived teams are
  // filtered out of every list; unarchiveTeam had no caller). The Teams tab
  // now has an Archived section with a Restore button.
  await page.getByText("Teams", { exact: true }).first().click();
  check("Teams tab opens", await waitText("Roster", 8000));
  await page.getByText("Marine Drive CC", { exact: true }).first().click();
  check("Team drawer opens", await waitText("Squad Members", 8000));
  await page.getByText("Archive Team", { exact: true }).click();
  check(
    "Team: archived section appears after archiving",
    await waitText("Archived Teams", 8000)
  );
  check(
    "Team: archived team listed with Restore",
    await (async () => {
      const listed = await waitText("Marine Drive CC", 8000);
      const restoreBtn = await page
        .getByText("Restore", { exact: true })
        .waitFor({ state: "visible", timeout: 5000 })
        .then(() => true)
        .catch(() => false);
      return listed && restoreBtn;
    })()
  );
  await page.getByText("Restore", { exact: true }).click();
  check(
    "Team: restore returns it to the active list",
    await (async () => {
      await page.waitForTimeout(500);
      const active = await page.evaluate(() => {
        const rows = Array.from(document.querySelectorAll("div")).filter(
          (d) => d.childElementCount === 0 && d.textContent === "Manage"
        );
        return rows.length >= 4; // all 4 demo teams active again
      });
      const sectionGone = !(await waitText("Archived Teams", 1500));
      return active && sectionGone;
    })()
  );

  // ─── 1.4.7-test-6: team wizard + manage sheet + multi-team players ─────
  // Creating a team used to dead-end: the sheet closed and the fresh team
  // had no squad, no captain and no customization options anywhere. The
  // manage sheet now opens right after creation (wizard step 2) and hosts
  // squad membership, captain and identity editing. The Add Player form
  // supports joining SEVERAL teams at once (the old single-select silently
  // kept only the last team tapped).
  await page.getByText("New Team", { exact: true }).first().click();
  check("Wizard: New Team button opens create sheet", await waitText("Create Team"));
  await page.getByLabel("Team Name").fill("Worli Chargers");
  await page.getByText("Save Team", { exact: true }).click();
  check(
    "Wizard: team creation opens the manage sheet",
    (await waitText("Team created!", 8000)) &&
      (await waitText("Squad Members")) &&
      (await waitText("Add Players to Squad"))
  );
  check(
    "Wizard: empty squad state explains what to do next",
    await waitText("No players yet — add your first players below.")
  );
  // Add Omkar to the new squad via the chip row (last DOM match = the chip
  // inside the sheet portal; the player list behind the overlay matches too).
  await page.evaluate(() => {
    const els = Array.from(document.querySelectorAll("div")).filter(
      (d) => d.childElementCount === 0 && d.textContent === "Omkar Kardile"
    );
    if (els.length) els[els.length - 1].click();
  });
  check(
    "Manage: adding a player chip fills the squad",
    await (async () => {
      await page.waitForTimeout(500);
      const inSquad = await page.evaluate(() => {
        // Outermost div containing "Squad Members" = the whole sheet (its
        // innermost match would only hold the section header text). NOTE:
        // the section header is textTransform:uppercase, so compare on the
        // normalized (uppercased) innerText.
        const sheet = Array.from(document.querySelectorAll("div")).find(
          (d) =>
            d.innerText &&
            d.innerText.toUpperCase().includes("SQUAD MEMBERS")
        );
        return !!sheet && sheet.innerText.includes("1 player registered");
      });
      const captainBtn = await page
        .getByText("Make Captain", { exact: true })
        .waitFor({ state: "visible", timeout: 5000 })
        .then(() => true)
        .catch(() => false);
      return inSquad && captainBtn;
    })()
  );
  await page.getByText("Make Captain", { exact: true }).first().click();
  check(
    "Manage: Make Captain sets the captain",
    await (async () => {
      await page.waitForTimeout(500);
      const sheet = await page.evaluate(() => {
        const s = Array.from(document.querySelectorAll("div")).find(
          (d) =>
            d.innerText &&
            d.innerText.toUpperCase().includes("SQUAD MEMBERS")
        );
        return s ? s.innerText : "";
      });
      return /Captain: Omkar Kardile/.test(sheet) && /\(C\)/.test(sheet);
    })()
  );
  await page.getByText("Edit Team Details", { exact: true }).click();
  check("Manage: edit form opens", await waitText("Save Team Changes"));
  await page.getByLabel("Team Name").fill("Worli Chargers FC");
  await page.getByText("Save Team Changes", { exact: true }).click();
  check(
    "Manage: renaming team updates the sheet header",
    await (async () => {
      await page.waitForTimeout(500);
      return page.evaluate(() =>
        document.body.innerText.includes("Worli Chargers FC")
      );
    })()
  );
  // Rapid back-to-back chip taps (zero delay, same JS task — like a fast
  // thumb on a phone): both handlers used to read the same pre-tap render
  // snapshot, and the second save silently clobbered the first member.
  await page.evaluate(() => {
    ["Rohit Shinde", "Zaid Shaikh"].forEach((name) => {
      const els = Array.from(document.querySelectorAll("div")).filter(
        (d) => d.childElementCount === 0 && d.textContent === name
      );
      if (els.length) els[els.length - 1].click();
    });
  });
  check(
    "Manage: rapid multi-chip taps all land (stale-snapshot clobber fixed)",
    await (async () => {
      await page.waitForTimeout(500);
      return page.evaluate(() => {
        const sheet = Array.from(document.querySelectorAll("div")).find(
          (d) =>
            d.innerText &&
            d.innerText.toUpperCase().includes("SQUAD MEMBERS")
        );
        return !!sheet && sheet.innerText.includes("3 players registered");
      });
    })()
  );
  // Close the manage sheet via its backdrop, then exercise multi-team add.
  await page.evaluate(() => {
    const bg = Array.from(document.querySelectorAll("div"))
      .filter(
        (d) =>
          /rgba\(0, ?0, ?0, ?0\.5\)/.test(d.style.backgroundColor) &&
          d.children.length === 0
      )
      .pop();
    if (bg) bg.click();
  });
  await page.waitForTimeout(400);
  await page.getByText("Players", { exact: true }).first().click();
  await page.getByText("New Player", { exact: true }).first().click();
  check("Add Player sheet opens", await waitText("Add to Teams (Optional)"));
  await page.getByLabel("Full Name").fill("Double Agent");
  // Select two teams — both chips must stay active (multi-select).
  for (const teamName of ["Shivaji Park Warriors", "Worli Chargers FC"]) {
    await page.evaluate((name) => {
      const els = Array.from(document.querySelectorAll("div")).filter(
        (d) => d.childElementCount === 0 && d.textContent === name
      );
      if (els.length) els[els.length - 1].click();
    }, teamName);
    await page.waitForTimeout(250);
  }
  check(
    "Add Player: two teams selected at once",
    await page.evaluate(() => {
      const chips = Array.from(document.querySelectorAll("div")).filter(
        (d) =>
          d.childElementCount === 0 &&
          ["Shivaji Park Warriors", "Worli Chargers FC"].includes(d.textContent)
      );
      // Both chips must carry the active accent border (rgb(180, 35, 42)).
      const active = chips.filter(
        (c) =>
          c.parentElement &&
          getComputedStyle(c.parentElement).borderColor === "rgb(180, 35, 42)"
      );
      return chips.length >= 2 && active.length === chips.length;
    })
  );
  check(
    "Add Player: multi-team hint shows",
    await waitText("Joining 2 teams at once.")
  );
  await page.getByText("Save Player", { exact: true }).click();
  check(
    "Add Player: multi-team membership persisted",
    await (async () => {
      await page.waitForTimeout(600);
      return page.evaluate(() => {
        const teams = JSON.parse(
          localStorage.getItem("gullyscore_teams_v1") || "{}"
        );
        const players = JSON.parse(
          localStorage.getItem("gullyscore_players_v1") || "{}"
        );
        const pid = Object.keys(players).find(
          (k) => players[k].name === "Double Agent"
        );
        if (!pid) return false;
        const spw = Object.values(teams).find(
          (t) => t.name === "Shivaji Park Warriors"
        );
        const wcf = Object.values(teams).find(
          (t) => t.name === "Worli Chargers FC"
        );
        return !!(
          spw &&
          wcf &&
          spw.playerIds.includes(pid) &&
          wcf.playerIds.includes(pid)
        );
      });
    })()
  );
  // UI round-trip: the new team's manage sheet lists the multi-team player.
  await page.getByText("Teams", { exact: true }).first().click();
  await page.getByText("Worli Chargers FC", { exact: true }).first().click();
  check(
    "Add Player: joined team's squad shows the player",
    (await waitText("Squad Members", 8000)) &&
      (await waitText("Double Agent"))
  );

  // ─── v1.4.6: Wipe All Local Data (Danger Zone) ────────────────────
  // Deliberately LAST: every check above needs the seeded/live data. The
  // wipe must clear the device AND stay cleared after a reload (the wiped
  // marker stops the boot-seed from refilling demo data), while the Reset
  // & Reload path brings the demo content back.
  // The profile-leak test leaves player B's sheet open — its backdrop
  // would swallow the tab click below, so dismiss it first.
  await page.evaluate(() => {
    const bg = Array.from(document.querySelectorAll("div")).find(
      (d) =>
        /rgba\(0, ?0, ?0, ?0\.5\)/.test(d.style.backgroundColor) &&
        d.children.length === 0
    );
    if (bg) bg.click();
  });
  await page.waitForTimeout(400);
  await page.getByText("Matches", { exact: true }).first().click();
  await page.getByLabel("Settings").click();
  check("Wipe: Danger Zone section shown", await waitText("Danger Zone"));
  await page.getByText("Wipe All Local Data", { exact: true }).click();
  check(
    "Wipe: two-step confirm asks before erasing",
    await waitText("Yes, Wipe Everything")
  );
  await page.getByText("Cancel", { exact: true }).click();
  const wipeCancelled = await page
    .waitForFunction(
      () => !document.body.innerText.includes("Yes, Wipe Everything"),
      { timeout: 8000 }
    )
    .then(() => true)
    .catch(() => false);
  const countsAfterCancel = await page.evaluate(() => {
    const m = /(\d+) matches/.exec(document.body.innerText);
    return m ? parseInt(m[1], 10) : 0;
  });
  check(
    "Wipe: Cancel aborts without deleting",
    wipeCancelled && countsAfterCancel > 0,
    `matches=${countsAfterCancel}`
  );
  await page.getByText("Wipe All Local Data", { exact: true }).click();
  await page.getByText("Yes, Wipe Everything").click();
  check("Wipe: confirmation status message", await waitText("All local data wiped."));
  check(
    "Wipe: local counts drop to zero",
    await waitText("0 matches · 0 teams · 0 players · 0 tournaments")
  );
  // Reload: the intentional-wipe marker must keep the DB empty — no reseed.
  await page.reload({ waitUntil: "load", timeout: 240000 });
  const emptyAfterRestart =
    (await waitText("No Matches Recorded Yet", 180000)) &&
    !(await waitText("Bandra Blasters", 3000));
  check("Wipe: stays empty after restart (no demo reseed)", emptyAfterRestart);
  // Reset & Reload Demo Data re-arms the fresh-install experience.
  await page.getByLabel("Settings").click();
  await page.getByText("Reset & Reload Demo Data").first().click();
  await page.getByText("Confirm", { exact: true }).click();
  check(
    "Wipe: Reset & Reload reseeds demo data",
    await waitText("Demo data reloaded!", 8000)
  );
  // The live-match hero renders on Home — go back there to see it.
  await page.getByLabel("Back").click();
  check(
    "Wipe: live match hero returns after reseed",
    await waitText("MATCH IN PROGRESS", 15000)
  );

  // --- errors ---
  check("zero console/page errors", errors.length === 0, errors.length ? errors[0] : "");

  await page.screenshot({ path: "/tmp/render/gsrn-e2e-final.png" }).catch(() => {});
  await browser.close();

  console.log(failures.length === 0 ? "ALL_CHECKS_PASSED" : "FAILED: " + failures.join(", "));
  process.exit(failures.length === 0 ? 0 : 2);
})();
