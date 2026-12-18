#!/usr/bin/env bash
# gscpp host build (engine + checker + tests). Everything inside cpp/build/.
set -euo pipefail
cd "$(dirname "$0")"   # cpp/

SRC=engine/src
JSONINC=third_party/json/single_include
IMGUIINC=third_party/imgui
BUILD=build
mkdir -p $BUILD

CXXFLAGS="-std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -I$SRC -I$JSONINC"

echo "== engine tests =="
g++ $CXXFLAGS -o $BUILD/gs_tests \
  $SRC/js_helpers.h $SRC/domain.h $SRC/scoring.h \
  $SRC/wire.cpp $SRC/scoring.cpp $SRC/stats.cpp $SRC/prediction.cpp $SRC/tests_main.cpp \
  -lcrypto
$BUILD/gs_tests

echo "== app state tests =="
g++ $CXXFLAGS -o $BUILD/state_tests \
  $SRC/js_helpers.h $SRC/domain.h $SRC/scoring.h $SRC/stats.h $SRC/prediction.h \
  app/src/state.h app/src/state_tests.cpp \
  $SRC/wire.cpp $SRC/scoring.cpp $SRC/stats.cpp $SRC/prediction.cpp \
  -lcrypto
$BUILD/state_tests

echo "== checker =="
g++ $CXXFLAGS -o $BUILD/gs_check \
  $SRC/js_helpers.h $SRC/domain.h $SRC/scoring.h \
  $SRC/wire.cpp $SRC/scoring.cpp $SRC/stats.cpp $SRC/prediction.cpp $SRC/checker_main.cpp \
  -lcrypto

echo "HOST_BUILD_OK"
