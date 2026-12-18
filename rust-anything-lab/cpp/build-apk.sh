#!/usr/bin/env bash
# gscpp — build the Android APK (arm64-v8a) with the NDK's clang++.
#
# 1. cross-compile engine + app + ImGui (Android + EGL + GLES3 backend)
# 2. package assets (fonts) + libgscpp_app.so with aapt2
# 3. zipalign + sign with the lab debug key (same as the Rust APK line)
set -euo pipefail
cd "$(dirname "$0")/.."   # lab root

SDK="$PWD/android-sdk"
BT="$SDK/build-tools/34.0.0"
PLATFORM="$SDK/platforms/android-34/android.jar"
NDK="$SDK/ndk/29.0.14206865"
NDK_CXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android24-clang++"
GLUE="$NDK/sources/android/native_app_glue"

CPP=cpp
OUT="GullyScore-cpp-1.0.0.apk"
NAME="gscpp_app"

echo "== 1/4 cross-compile ($NAME.so, arm64-v8a) =="
# the glue is C, not C++: compile it separately first
"$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android24-clang" \
  -c "$GLUE/android_native_app_glue.c" -I"$GLUE" -o cpp_build_glue.o
"$NDK_CXX" -std=c++17 -O2 -fPIC -shared \
  -u ANativeActivity_onCreate \
  -I"$CPP/engine/src" -I"$CPP/app/src" \
  -I"$CPP/third_party/json/single_include" \
  -I"$CPP/third_party/imgui" -I"$CPP/third_party/imgui/backends" \
  -I"$GLUE" \
  "$CPP/app/src/android_main.cpp" \
  "$CPP/app/src/platform.cpp" \
  "$CPP/app/src/theme.cpp" \
  "$CPP/app/src/ui.cpp" \
  "$CPP/engine/src/wire.cpp" \
  "$CPP/engine/src/scoring.cpp" \
  "$CPP/engine/src/stats.cpp" \
  "$CPP/engine/src/prediction.cpp" \
  "$CPP/third_party/imgui/imgui.cpp" \
  "$CPP/third_party/imgui/imgui_draw.cpp" \
  "$CPP/third_party/imgui/imgui_tables.cpp" \
  "$CPP/third_party/imgui/imgui_widgets.cpp" \
  "$CPP/third_party/imgui/backends/imgui_impl_android.cpp" \
  "$CPP/third_party/imgui/backends/imgui_impl_opengl3.cpp" \
  "cpp_build_glue.o" \
  -o "$CPP/build/lib${NAME}.so" \
  -landroid -lEGL -lGLESv3 -llog
ls -la "$CPP/build/lib${NAME}.so"

echo "== 2/4 package (aapt2) =="
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/res" "$STAGE/assets/fonts"
cp "$CPP/app/fonts/display-bold.ttf" "$CPP/app/fonts/body-regular.ttf" \
   "$CPP/app/fonts/body-bold.ttf" "$CPP/app/fonts/mono-regular.ttf" \
   "$STAGE/assets/fonts/"
# launcher icons: read from the RN app's own res (never modified)
for d in mipmap-mdpi mipmap-hdpi mipmap-xhdpi mipmap-xxhdpi mipmap-xxxhdpi; do
  mkdir -p "$STAGE/res/$d"
  src="../GullyScoreRN/android/app/src/main/res/$d/ic_launcher.webp"
  if [ -f "$src" ]; then cp "$src" "$STAGE/res/$d/ic_launcher.webp"; fi
done
"$BT/aapt2" compile --dir "$STAGE/res" -o "$STAGE/res.zip"
"$BT/aapt2" link \
  -o "$STAGE/base.apk" \
  -I "$PLATFORM" \
  --manifest cpp/AndroidManifest.xml \
  -A "$STAGE/assets" \
  --version-code 3 --version-name 1.0.0 \
  "$STAGE/res.zip"

echo "== 3/4 add the native library =="
mkdir -p "$STAGE/lib/arm64-v8a"
cp "$CPP/build/lib${NAME}.so" "$STAGE/lib/arm64-v8a/lib${NAME}.so"
(cd "$STAGE" && zip -q -r base.apk lib)

echo "== 4/4 zipalign + sign =="
if [ ! -f android/debug.keystore ]; then
  keytool -genkeypair -keystore android/debug.keystore -alias androiddebugkey \
    -storepass android -keypass android -dname "CN=GullyScore CPP Debug,O=Debug,C=US" \
    -keyalg RSA -keysize 2048 -validity 10000 >/dev/null 2>&1
fi
"$BT/zipalign" -f 4 "$STAGE/base.apk" "$STAGE/aligned.apk"
"$BT/apksigner" sign --ks android/debug.keystore --ks-pass pass:android \
  --key-pass pass:android --out "$OUT" "$STAGE/aligned.apk"

"$BT/aapt" dump badging "$OUT" | head -4
"$BT/apksigner" verify "$OUT" && echo "APK_SIGNATURE_OK"
echo "BUILT: $OUT ($(du -h "$OUT" | cut -f1))"
