#!/usr/bin/env bash
# Push gs-main -> github.com/OmKardile/gullyScore main over HTTPS with the PAT.
# Token never touches .git/config (passed inline per-invocation only) and is
# redacted from all output.
set -euo pipefail
TOKEN=$(cat /tmp/.ghpat)
cd /home/z/my-project
git push "https://${TOKEN}@github.com/OmKardile/gullyScore.git" gs-main:main 2>&1 | sed "s/${TOKEN}/<redacted>/g"
echo "PUSH_DONE"
