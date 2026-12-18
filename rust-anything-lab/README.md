# rust-anything-lab (C++ edition)

A self-contained lab for [erkamyaman/rust-anything](https://github.com/erkamyaman/rust-anything)
— the toolkit for rewriting an existing app **one unit at a time, proved
against the original's recorded behavior**. Everything lives in this one
folder; the GullyScore RN app is only ever **read**, never written.

History: the first port round was done in Rust (1124/1124 proved, egui UI).
The app is now **rebuilt in C++** (the Rust tree is gone); the same
recorded-behavior proof carries over — the engine was re-proved against the
identical case set.

## What is in here

**The whole GullyScore engine, ported to C++ and PROVED.** The lab runs the
Record → Port → Check loop against the real TypeScript engines:

- **1124 recorded cases** (`cases.jsonl`) — curated edge cases + deterministic
  seeded fuzz (short-squad all-out, last-man, extras quirks, chase branches,
  MVP bonus tiers, NRR scenarios, stable-sort ties, non-ASCII names, …).
- **diff: 1124/1124 cases match — PASS** — every ported function behaves
  identically to the TypeScript original on every recorded input
  (`./check.sh` re-proves it end to end: record → build → tests → diff with
  the stale-recording fingerprint guard).
- Ported units (`cpp/engine/src/`, same honest deviations as the Rust round):
  - `scoringEngine.ts` — 11/11 exports
  - `playerStatsEngine.ts` — `calculatePlayerDetailedStats` (pure override path)
  - `predictionEngine.ts` — 6/6 exports (the Monte Carlo simulator is random
    by design; only its deterministic branch is record-provable, the rest
    ports the algorithm with a seeded PRNG — documented deviation)
- JS semantics are ported exactly where they bite: `Number.toFixed` decimal
  rounding (`js_helpers.h`), object insertion order (`ordered_json` maps),
  `0`-falsy fallbacks, and JSON int/float equivalence.

**A GullyScore Android app in pure C++** (`cpp/`): Dear ImGui + OpenGL ES 3
on NativeActivity (no Java/Kotlin code at all), built on the proved engine:

- Match setup: teams, editable player lists, rules (overs, ball type, wide /
  no-ball values, free hit, last man, max overs per bowler, no consecutive overs)
- Live scoring: crease state with automatic strike rotation, over-end swaps
  with bowler picker (constrained by the rules), wickets (all 14 types,
  fielders, runs completed, retired hurt), extras (wide / no-ball / bye /
  leg-bye), free-hit indicator, undo (event-sourced), ball commentary,
  live win probability + projected score
- Full scorecards per innings (batting, bowling, FOW, extras), match result
  text, MVP top-5, innings break with chase target
- **Night Stadium UI** (the visual design survives the rewrite): dark
  broadcast-console look, condensed scoreboard numerals (Nimbus Sans Narrow
  Bold, converted to TTF for stb_truetype), Carlito body + Liberation Mono,
  gradient run-pad tiles, over ball chips, animated win-prob split bar,
  score flash, zebra scorecard tables, MVP podium. Fonts are APK assets and
  embedded fallbacks.

Not in this round (the RN app keeps them): player career profiles,
tournaments, offline persistence, sync — the app is a scoring console on the
proved engine.

## Layout

- `cpp/engine/` — the proved engine (pure, no UI deps) + the case checker
  (`gs_check`) and unit tests (`gs_tests`)
- `cpp/app/` — state machine (event-sourced, fully headless-testable) +
  Night Stadium ImGui UI + desktop (GLFW) and Android (NativeActivity) entries
- `cpp/third_party/` — Dear ImGui 1.91.8 + nlohmann/json (vendored)
- `record/`, `cases.jsonl`, `recorded-from.json` — the recording artifacts
  from the original TS engines (unchanged — the proof corpus)
- `scripts/` — SDK setup, APK build, screenshot probes
- `android-sdk/` — Android SDK + NDK (gitignored, self-contained)

## Build & run

```sh
bash scripts/setup-android-sdk.sh   # once (SDK + NDK inside the lab)
bash cpp/build_host.sh              # engine tests + checker + state tests
./cpp/build/gs_check cases.jsonl   # the 1124-case diff gate
bash cpp/build-apk.sh               # GullyScore-cpp-1.0.0.apk (arm64-v8a)
bash ./check.sh                     # the full gate (needs `bun` for record)
```

Desktop UI (Xvfb screenshot harness):
```sh
Xvfb :99 -screen 0 412x960x24 +extension GLX &
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 \
  LD_LIBRARY_PATH=/tmp/gl-libs/usr/lib/x86_64-linux-gnu \
  SHOTS_OUT=/tmp/shots ./cpp/build/gs_app
```
(the desktop binary needs GLFW/GL dev libs pulled into /tmp/gl-libs on this
sandbox — see LEARNING.md for the notes)
