#!/usr/bin/env bash
# rust-anything-lab — the whole loop in one command (mini `rust-anything gate`),
# C++ edition.
#
#   record -> build -> test -> diff
#
# Everything is self-contained in this folder; GullyScoreRN is only ever READ.
set -euo pipefail
cd "$(dirname "$0")"

echo "== record: run the original TS engines on curated + fuzz cases =="
bun record/record.mjs

echo
echo "== build: C++ engine + tests + checker =="
bash cpp/build_host.sh

echo
echo "== test: engine unit tests + app state tests =="
./cpp/build/gs_tests
./cpp/build/state_tests

echo
echo "== diff: replay every recorded case against the C++ port =="
./cpp/build/gs_check cases.jsonl

echo
echo "GATE PASS — recorded behavior proven identical, C++ port clean"
