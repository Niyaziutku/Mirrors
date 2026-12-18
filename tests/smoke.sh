#!/usr/bin/env bash
# Build the instrumented app in a temporary home. No actual Windows program runs.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_CACHE_HOME="$work/cache"
export XDG_DATA_HOME="$work/data" XDG_STATE_HOME="$work/state" XDG_RUNTIME_DIR="$work/runtime"
mkdir -p "$HOME" "$XDG_RUNTIME_DIR" "$work/app"/{bin,samples}
chmod 700 "$XDG_RUNTIME_DIR"
unset MIRRORS_FIXTURE MIRRORS_CATALOG MIRRORS_LIVE DBUS_SESSION_BUS_ADDRESS
cmake -S . -B "$work/build" -G Ninja -DMIRRORS_TEST=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build "$work/build"
cp "$work/build/mirrors" worker.py mirrors.svg "$work/app/bin/"
QT_QPA_PLATFORM=offscreen MIRRORS_QA=1 timeout 30s "$work/app/bin/mirrors"
test -s "$work/app/library.png"
test -s "$work/app/settings.png"
test -s "$work/app/library.json"
echo "PASS library smoke"
python3 -I tests/profiles.py "$work/build/mirrors"
