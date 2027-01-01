#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export MSYS_NO_PATHCONV=1

package="${1:-com.AnotherAxiom.GorillaTag}"
loader="/sdcard/ModData/$package/Modloader"
fail() { echo "Error: $*" >&2; exit 1; }

command -v adb >/dev/null || fail "adb isn't installed or isn't on your PATH."
for f in libhyperviper-menu-scotland2.so libflamingo.so; do
    [ -f "$f" ] || fail "$f is missing. Extract the whole zip first."
done
[ "$(adb get-state 2>/dev/null | tr -d '\r')" = device ] ||
    fail "no Quest found. Connect one, turn on developer mode and allow USB debugging in the headset."
adb shell pm list packages "$package" | tr -d '\r' | grep -Fxq "package:$package" ||
    fail "$package isn't installed on the headset."

adb shell mkdir -p "$loader/libs" "$loader/mods"
adb push libflamingo.so "$loader/libs/libflamingo.so"
adb push libhyperviper-menu-scotland2.so "$loader/mods/libhyperviper-menu-scotland2.so"
adb shell am force-stop "$package"
adb logcat -c
adb shell monkey -p "$package" -c android.intent.category.LAUNCHER 1 >/dev/null
echo "Installed. Showing the mod's log, press Ctrl+C to stop."
adb logcat -s HyperViper:V AndroidRuntime:E DEBUG:V
