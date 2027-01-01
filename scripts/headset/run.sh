#!/system/bin/sh
game=com.AnotherAxiom.GorillaTag
lib=libhyperviper-menu.so
here=$(cd "$(dirname "$0")" && pwd)
work=/data/local/tmp/hyperviper-menu
home=/data/data/$game
fail() { echo "STOP: $*"; exit 1; }

[ "$(id -u)" = 0 ] || fail "this needs root"
for f in frida-inject load.js $lib; do
    [ -f "$here/$f" ] || fail "$f is missing, extract the whole zip"
done
old=libprivate-platforms-standalone.so
loaded() { for p in $(pidof $game); do grep -qE "${1:-$lib|$old}" "/proc/$p/maps" && return 0; done; return 1; }

if loaded "$lib" && [ "$1" != restart ] && cmp -s "$here/$lib" "$work/$lib"; then
    echo "This menu is already loaded. Hold Y in the game to open it. Mod log:"
    logcat -d --pid="$(pidof $game)" -s HyperViper
    exit 0
fi
if loaded || [ "$1" = restart ]; then
    echo "Stopping the current menu (this closes the game)..."
    am force-stop $game
    n=0
    while pidof $game >/dev/null; do
        n=$((n + 1)); [ $n -le 10 ] || fail "couldn't close the game. Close it yourself, then run this again"
        sleep 1
    done
fi
if ! pidof $game >/dev/null; then
    echo "Opening Gorilla Tag..."
    monkey -p $game -c android.intent.category.LAUNCHER 1 >/dev/null 2>&1
    n=0
    until pidof $game >/dev/null; do
        n=$((n + 1)); [ $n -le 30 ] || fail "the game didn't open"
        sleep 1
    done
    echo "Waiting 30 seconds for the game to load..."
    sleep 30
fi
pid=$(pidof $game) || fail "the game closed while loading"
case "$pid" in *" "*) fail "found more than one Gorilla Tag process: $pid" ;; esac

rm -rf /data/local/tmp/private-platforms "$here/$old"
mkdir -p $work && rm -f $work/$lib && cp "$here/frida-inject" "$here/load.js" "$here/$lib" $work/ || fail "couldn't copy the files"
chmod 755 $work $work/frida-inject $work/$lib
chcon u:object_r:apk_data_file:s0 $work/$lib || echo "Couldn't label the menu's file"
put() {
    owner=$(stat -c %u:%g "$1") && mkdir -p "$1/code_cache/hyperviper-menu" || return 1
    own=$1/code_cache/hyperviper-menu
    rm -f "$own/$lib"
    cp "$here/$lib" "$own/" && chmod 755 "$own" "$own/$lib" && chown -R "$owner" "$own" || return 1
    label=$(stat -c %C "$1" 2>/dev/null)
    case "$label" in u:*) chcon -R "$label" "$own" ;; esac
}
put "/proc/$pid/root$home" 2>/dev/null || put $home || echo "Couldn't use the game's own folder"

echo "Headset: $(getprop ro.product.model), Android $(getprop ro.build.version.release), security $(getenforce 2>/dev/null)"
echo "Loading into Gorilla Tag ($pid)..."
isIn() { grep -q $lib "/proc/$pid/maps"; }
try=1
while :; do
    TMPDIR=/data/local/tmp timeout 60 $work/frida-inject -p "$pid" -s $work/load.js -e
    code=$?
    echo "frida-inject finished with code $code"
    [ -d "/proc/$pid" ] || fail "the game closed or crashed"
    isIn && break
    [ $code != 0 ] && [ $try = 1 ] || break
    try=2
    echo "Trying again in 10 seconds..."
    sleep 10
    [ -d "/proc/$pid" ] || fail "the game closed or crashed"
    isIn && break
done
if ! isIn; then
    echo "What the headset says about it:"
    logcat -d | grep -E "$lib|avc: +denied.*(frida|hyperviper|$game)" | tail -n 8
    [ $code = 0 ] || fail "couldn't get into the game (code $code). Restart the headset, turn root on and try again"
    fail "the headset blocked the menu's file. Send a picture of the Console tab"
fi

echo "Loaded. Waiting 15 seconds for it to start..."
sleep 15
[ -d "/proc/$pid" ] || fail "the game closed or crashed"
echo "Mod log:"
logcat -d --pid="$pid" -s HyperViper
