#!/usr/bin/env bash
# Build the instrumented app in a temporary home. No actual Windows program runs.
set -euo pipefail
ulimit -c 0
cd -- "$(dirname -- "$0")/.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_CACHE_HOME="$work/cache"
export XDG_DATA_HOME="$work/data" XDG_STATE_HOME="$work/state" XDG_RUNTIME_DIR="$work/runtime"
mkdir -p "$HOME" "$XDG_RUNTIME_DIR" "$XDG_DATA_HOME" "$work/app"/{bin,samples}
chmod 700 "$XDG_RUNTIME_DIR"
unset MIRRORS_CLIENT_TEST MIRRORS_FIXTURE MIRRORS_CATALOG MIRRORS_LIVE DBUS_SESSION_BUS_ADDRESS
cmake -S . -B "$work/build" -G Ninja -DMIRRORS_TEST=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build "$work/build"
cp "$work/build/mirrors" worker.py clients.py sandbox.py installed.py friend.py mirrors.svg "$work/app/bin/"
mkdir -p "$work/app/runners/GE-Proton10-1"
ln -s /usr/bin/true "$work/app/runners/GE-Proton10-1/proton"
cp -R themes "$work/app/"
cp -R themes/Drift "$work/app/themes/Bad"
mv "$work/app/themes/Bad/back.wav" "$work/escape.wav"
ln -s "$work/escape.wav" "$work/app/themes/Bad/back.wav"
export QT_FORCE_STDERR_LOGGING=1 SDL_AUDIO_DRIVER=dummy MIRRORS_TV_TEST=1
QT_QPA_PLATFORM=offscreen MIRRORS_QA=1 timeout 60s "$work/app/bin/mirrors"
test -s "$work/app/library.png"
test -s "$work/app/settings.png"
test -s "$work/app/rail.png"
test -s "$work/app/grid.png"
if [[ -n ${MIRRORS_SHOTS:-} ]]; then cp "$work/app/"{library,library-en,library-ru,library-ja,rail,grid}.png "$MIRRORS_SHOTS/"; fi
test -s "$work/app/library.json"
echo "PASS library smoke"
# Independent tests run together. Every one must pass.
suite=(worker clients sandbox installed update plugin game_text packs online_translation languages packages friend)
declare -A running
for name in "${suite[@]}"; do
    python3 -IB "tests/$name.py" > "$work/$name.log" 2>&1 &
    running[$name]=$!
done
failed=0
for name in "${suite[@]}"; do
    wait "${running[$name]}" || { echo "FAIL $name"; cat "$work/$name.log"; failed=1; }
    grep '^PASS' "$work/$name.log" || true
done
(( failed == 0 ))
python3 -I tests/profiles.py "$work/build/mirrors"
python3 -I tests/sources.py "$work/build/mirrors"
python3 -I tests/steam_ui.py "$work/build/mirrors"
python3 -I tests/install_ui.py "$work/build/mirrors"
python3 -I tests/sandbox_ui.py "$work/build/mirrors"
