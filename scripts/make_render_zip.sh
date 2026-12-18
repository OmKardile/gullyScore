#!/bin/bash
# GullyScore — Render deploy bundle (v1.4.4)
# Packs the RN app (pre-built dist/ + full source + render.yaml +
# README-DEPLOY.md) into download/GullyScore-Render-Deploy.zip so the user
# can drop it over their GitHub clone and push (Render auto-deploys).
set -euo pipefail

HOME_Z=/home/z
SRC=$HOME_Z/my-project/GullyScoreRN
STAGE_ROOT=$HOME_Z/.stage-render
STAGE=$STAGE_ROOT/gullyscore-web
OUT=$HOME_Z/my-project/download/GullyScore-Render-Deploy.zip

rm -rf "$STAGE_ROOT"
mkdir -p "$STAGE" "$HOME_Z/my-project/download"

# Full source + prebuilt dist, minus local-only/secret-ish folders.
rsync -a \
  --exclude 'node_modules' \
  --exclude '.expo' \
  --exclude '.git' \
  --exclude 'android' \
  --exclude 'apk' \
  --exclude '*.log' \
  "$SRC/" "$STAGE/"

# Sanity: dist must be the freshly built one and the fix must be in the source.
grep -q "LIVE-STATE RULE" "$STAGE/src/components/scoring/ScoringScreen.tsx" \
  || { echo "FAIL: fix marker missing from staged source"; exit 1; }
test -f "$STAGE/dist/index.html" \
  || { echo "FAIL: dist/index.html missing"; exit 1; }
JS=$(ls "$STAGE"/dist/_expo/static/js/web/index-*.js | head -1)
grep -q "$(basename "$JS")" "$STAGE/dist/index.html" \
  || { echo "FAIL: index.html does not reference the built bundle"; exit 1; }

# Zip it (top-level folder gullyscore-web/, same convention as before).
cd "$STAGE_ROOT"
rm -f "$OUT"
zip -r -q -X "$OUT" gullyscore-web

# Verify.
unzip -t "$OUT" > /dev/null && echo "PASS: zip integrity OK"
echo "--- size ---"; du -h "$OUT"
echo "--- entry count ---"; unzip -l "$OUT" | tail -1
echo "--- spot checks ---"
for pat in "gullyscore-web/render.yaml" \
           "gullyscore-web/README-DEPLOY.md" \
           "gullyscore-web/dist/index.html" \
           "gullyscore-web/dist/_expo/static/js/web/" \
           "gullyscore-web/dist/fonts/Nunito-400Regular.ttf" \
           "gullyscore-web/src/components/scoring/ScoringScreen.tsx" \
           "gullyscore-web/App.tsx" \
           "gullyscore-web/package.json" \
           "gullyscore-web/public/fonts/Baloo2-400Regular.ttf"; do
  unzip -l "$OUT" | grep -F "$pat" >/dev/null && echo "OK  ${pat}" || echo "MISSING  ${pat}"
done

rm -rf "$STAGE_ROOT"
echo "DONE"
