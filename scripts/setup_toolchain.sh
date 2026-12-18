#!/usr/bin/env bash
# Sets up Android SDK + Gradle under /home/z/my-project/.toolchain (excluded from deliverable zip)
set -x
T=/home/z/my-project/.toolchain
mkdir -p "$T/dl" "$T/sdk" "$T/gradle-home" "$T/fonts"
cd "$T/dl" || exit 1

# --- downloads in parallel ---
curl -sL -o gradle.zip https://services.gradle.org/distributions/gradle-8.11.1-bin.zip &
P1=$!
curl -sL -o cmdtools.zip https://dl.google.com/android/repository/commandlinetools-linux-13114758_latest.zip &
P2=$!
# Fraunces variable (display serif, OFL) + Instrument Sans variable (UI sans, OFL)
curl -sL -o "$T/fonts/Fraunces.ttf" "https://raw.githubusercontent.com/google/fonts/main/ofl/fraunces/Fraunces%5BSOFT%2CWONK%2Copsz%2Cwght%5D.ttf" &
P3=$!
curl -sL -o "$T/fonts/InstrumentSans.ttf" "https://raw.githubusercontent.com/google/fonts/main/ofl/instrumentsans/InstrumentSans%5Bwdth%2Cwght%5D.ttf" &
P4=$!
curl -sL -o "$T/fonts/FrauncesItalic.ttf" "https://raw.githubusercontent.com/google/fonts/main/ofl/fraunces/Fraunces-Italic%5BSOFT%2CWONK%2Copsz%2Cwght%5D.ttf" &
P5=$!
wait $P1 $P2 $P3 $P4 $P5

ls -la "$T/dl" "$T/fonts"

# --- gradle ---
unzip -q -o gradle.zip -d "$T/"

# --- cmdline tools (try build 13114758, fall back to 11076708) ---
if ! unzip -q -o cmdtools.zip -d "$T/sdk/ct-tmp" 2>/dev/null; then
  curl -sL -o cmdtools.zip https://dl.google.com/android/repository/commandlinetools-linux-11076708_latest.zip
  unzip -q -o cmdtools.zip -d "$T/sdk/ct-tmp"
fi
mkdir -p "$T/sdk/cmdline-tools"
rm -rf "$T/sdk/cmdline-tools/latest"
mv "$T/sdk/ct-tmp/cmdline-tools" "$T/sdk/cmdline-tools/latest"
rm -rf "$T/sdk/ct-tmp"

export ANDROID_HOME="$T/sdk"
export ANDROID_SDK_ROOT="$T/sdk"
yes | "$T/sdk/cmdline-tools/latest/bin/sdkmanager" --sdkdir="$T/sdk" --licenses > "$T/licenses.log" 2>&1 || true

"$T/sdk/cmdline-tools/latest/bin/sdkmanager" --sdkdir="$T/sdk" "platform-tools" "platforms;android-35" "build-tools;35.0.0" > "$T/sdkinstall.log" 2>&1
echo "=== SDK contents ==="
ls "$T/sdk"
ls "$T/sdk/platforms" "$T/sdk/build-tools" 2>/dev/null
file "$T/fonts"/*.ttf
echo "=== TOOLCHAIN OK ==="
