#!/bin/bash
# Pack a full snapshot of the sandbox (source, repo, uploads, configs) into download/
set -euo pipefail

HOME_Z=/home/z
STAGE_ROOT=$HOME_Z/.stage-sandbox
STAGE=$STAGE_ROOT/gullyscore-sandbox
OUT=$HOME_Z/my-project/download/gullyscore-sandbox-2026-11-11.zip

rm -rf "$STAGE_ROOT"
mkdir -p "$STAGE/home-root-files" "$HOME_Z/my-project/download"

# 1) my-project/ — all code + repo history + uploads, minus platform-owned/credential items
rsync -a --exclude='skills' --exclude='.env' --exclude='node_modules' --exclude='.expo' --exclude='download' --exclude='dist' --exclude='app/build' --exclude='.toolchain' "$HOME_Z/my-project/" "$STAGE/my-project/"

# 2) /home/z root config files (non-secret)
cp -a "$HOME_Z/.gitconfig" "$HOME_Z/pyproject.toml" "$HOME_Z/uv.lock" "$STAGE/home-root-files/"

# 3) README manifest at zip root
cat > "$STAGE/SANDBOX-README.txt" <<'EOF'
GULLYSCORE — SANDBOX SNAPSHOT (2026-11-11, UTC)
==============================================

This zip is a full snapshot of the working sandbox (the /home/z home
directory), packed at your request. Everything that is project work,
repo history, or your own uploaded material is inside.

WHAT'S NEW SINCE THE 2026-11-05 SNAPSHOT
-----------------------------------------
- v1.4.7-test-3 (versionCode 8): umpire names on shared phones
  ("Switch umpire" flow) + a scoring/CRUD fix round.
- v1.4.7-test-4 (versionCode 9) — FULL REVIEW ROUND, all published on
  GitHub releases (OmKardile/gullyScore, tags v1.4.7-test-3/-test-4):
    * Retired-hurt / retired-out: explicit "which batter is leaving"
      flow (type -> batter -> substitute -> end position), single-batter
      boundary, regression notes in the activity log.
    * Team player cap now min(playersPerSide-1, squad-1) enforced through
    engine, prediction engine and win-condition text.
    * restorePlayer / unarchiveTeam chains fixed; pre-existing save
      failures now surface (no more silent drops); LWW roster updates.
- APK: GullyScore-RN-1.4.7-test-4.apk — arm64-v8a, R8-minified,
  debug-signed, 31.9 MB, SHA-256 760793b2...c93733. Also in this zip
  under my-project/GullyScoreRN/apk/ (plus 1.4.5/1.4.6 builds).
- QA artifacts: 16-page functional test plan (TC-15.1..15.7 review-round
  section) and 6-page real-phone checklist (RP-1..16) — on the GitHub
  release and regenerated under download/.
- E2E suite grew to 136 checks (check_web.js) across the exported web
  build; engine unit suite 8/8; tsc strict clean.
- v1.4.7-test-5 (versionCode 10) — RESPONSIVE / LAYOUT HARDENING, done
  2026-11-11 and fully verified (this snapshot contains the final state):
    * Multi-viewport proof: headless-Chromium probe at 320 / 360 / 412 /
      768 / 1280 px across 14 screen states (home, scoring, wicket sheet,
      exit sheet, 5 tabs, match detail, scorecard, match setup) — zero
      overflow, zero console errors (scripts/probe_responsive.js).
    * GullySegmented wraps instead of clipping (the 4th Tournaments
      sub-tab was unreachable below ~360dp).
    * Long-name truncation, scoring-header pinning, odometer/run-key
      font-scale clamps, sheets/dialogs centred at maxWidth 620, web
      letterbox shell with theme background.
    * Full regression on the final source: tsc strict clean, engine 8/8,
      E2E 136/136, responsive probe all-green.
    * APK built: GullyScore-RN-1.4.7-test-5.apk (versionCode 10,
      arm64-v8a, R8-minified, debug-signed, 31.9 MB, SHA-256
      45e293...30152). In download/ and apk/ (mirror branch gs-main).
    * Test-5 QA PDFs: 18-page functional plan (103 cases, new chapter 16
      TC-16.1..16.7) + real-phone checklist (19 cases, RP-17..19).
    * Mirror branch gs-main is staged (replay + ship commit) and verified
      as a clean fast-forward over remote main — publish with a fresh PAT
      when available (the previous one was exposed in chat and MUST be
      rotated before use; it has been deleted from the sandbox).

CONTENTS
--------
my-project/
  GullyScore/          Original Kotlin + Jetpack Compose Android app
                       (Room DB, Supabase sync, scoring engine + tests,
                        full docs/ set, business & technical docs).
  GullyScoreRN/        React Native app — 1:1 port of the web app.
                       Expo SDK 58 / RN 0.88 / React 19 / TypeScript.
                       Includes android/ prebuild config with release
                       keystore, tuned gradle.properties, applicationId
                       dev.omkardile.gullyscore, arm64-v8a build config.
  GullyScoreRN-src/    Canonical clean source copy of the RN app
                       (no node_modules). READ FIRST:
                         - BUILD-RN.md     -> how to build the APK
                         - CONVENTIONS.md  -> web->RN porting rules used
  scripts/             Provisioning / build / watchdog scripts used in
                       the sandbox (gsrn_build.sh, restore_toolchain.sh,
                       provision_all.sh, supabase helpers, ...).
  upload/              YOUR original material: gullyscore.zip as uploaded,
                       plus extracted/ and webapp/ (the React 19 + Vite +
                       Tailwind web app that was ported to RN).
  .git/                Full git history of all work in this sandbox.
  .gitignore
home-root-files/
  .gitconfig, pyproject.toml, uv.lock   (non-secret /home/z root config)

EXCLUDED (and why)
------------------
- skills/                  Platform tooling (31 MB), not project content.
- .env                     Contains the sandbox DATABASE_URL credential;
                           never pack credentials into archives.
- .venv .bun .npm .npm-global .cache .local .agent-browser
                           Regenerable platform runtimes / caches.
- node_modules             Excluded (regenerable). Restore with: bun install
- dist/ (web export)       Excluded (regenerable). Rebuild with:
                           cd GullyScoreRN && npm run build:web
- Android toolchain        JDK 21, Android SDK (platform 37, build-tools
                           37.0.0) and NDK 27.1.12297006 were wiped by the
                           sandbox auto-recycle. See "REBUILDING THE APK".
- /tmp                     Transient platform storage.

STATE NOTE — THE APK
--------------------
Current build: GullyScore-RN-1.4.7-test-5.apk (versionCode 10), in
my-project/download/ and on the mirror branch gs-main apk/ (test-4 and
earlier builds are on GitHub releases and in git history).
Binaries never survive sandbox auto-recycles — only source and git
history do. All source is inside this zip (plus the full .git), so
nothing is ever lost: check out any commit and rebuild.
IMPORTANT: the sandbox /download/ folder and preview links are EPHEMERAL
(they disappear between sessions). For permanent access use (1) this zip
on your machine, (2) the GitHub repo + releases.

REBUILDING THE APK
------------------
Full instructions: my-project/GullyScoreRN-src/BUILD-RN.md
Short version (needs JDK 21, Android SDK w/ platform 37 + build-tools
37.0.0, NDK 27.1.12297006; ~4 GB RAM machine):
  cd GullyScoreRN-src && bun install
  npx expo prebuild -p android   (android/ is already configured —
                                  keep the committed build.gradle,
                                  gradle.properties and keystores)
  cd android && ./gradlew assembleRelease
  -> android/app/build/outputs/apk/release/app-release.apk
The android/ config is memory-tuned for a 4 GB machine (Gradle
Xmx1024m, single worker, arm64-v8a only). Expect ~26 MB output.

SIGNING KEY
-----------
android/app/gullyscore-release.keystore is included (alias
gullyscore, store password gullyscore2026 — also documented in
BUILD-RN.md). Keep it safe: APKs signed with it install as updates
over the app you already have; losing it means a new app identity.
EOF

# 4) zip it
cd "$STAGE_ROOT"
rm -f "$OUT"
zip -r -q -X "$OUT" gullyscore-sandbox

# 5) verify
unzip -t "$OUT" > /dev/null && echo "PASS: zip integrity OK"
echo "--- size ---"; du -h "$OUT"
echo "--- entry count ---"; unzip -l "$OUT" | tail -1
echo "--- spot checks ---"
for pat in "SANDBOX-README.txt" \
           "my-project/GullyScoreRN-src/BUILD-RN.md" \
           "my-project/GullyScoreRN/android/app/build.gradle" \
           "my-project/GullyScoreRN-src/android/app/gullyscore-release.keystore" \
           "my-project/GullyScore/app/src/main/kotlin/dev/omkardile/gullyscore/MainActivity.kt" \
           "my-project/upload/gullyscore.zip" \
           "my-project/.git/HEAD" \
           "my-project/GullyScoreRN/App.tsx" \
           "home-root-files/.gitconfig"; do
  # fixed-string match, no -q (grep -q's early exit SIGPIPEs unzip under
  # pipefail and turns matches into false MISSINGs); >/dev/null reads all
  # input so unzip finishes cleanly
  unzip -l "$OUT" | grep -F "$pat" >/dev/null && echo "OK  ${pat}" || echo "MISSING  ${pat}"
done

# 6) cleanup stage
rm -rf "$STAGE_ROOT"
echo "DONE"
