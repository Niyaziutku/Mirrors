#!/usr/bin/env bash
set -euo pipefail
umask 077
cd -- "$(dirname -- "$0")"
make_default=1
if [[ ${1:-} == --no-default ]]; then
  make_default=0
  shift
fi
if [[ $# -gt 1 || ${1:-} == -* ]]; then
  echo 'Usage: bash install.sh [--no-default] [./bin/mirrors]' >&2
  exit 2
fi
if (( EUID == 0 )); then
  echo 'Install Mirrors as your desktop user, without sudo.' >&2
  exit 1
fi
dest="$HOME/.Mirrors"
desktop="${XDG_DATA_HOME:-$HOME/.local/share}/applications/mirrors.desktop"
# The release archive ships a prebuilt binary. A Git checkout has none and compiles.
if [[ $# -eq 0 && -x bin/mirrors ]]; then
  set -- ./bin/mirrors
fi
# What Mirrors itself needs. Sandbox and Remote Play ask for their own packages under Plugins.
packages=(qt6-base qt6-svg qt6-wayland kglobalaccel kglobalacceld kservice sdl3 python umu-launcher proton-cachyos-slr
  libarchive rsync desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs)
if command -v pacman >/dev/null && ! absent=$(pacman -T "${packages[@]}"); then
  mapfile -t absent <<< "$absent"
  echo 'Mirrors needs these packages / Mirrors için gerekli paketler:'
  printf '  %s\n' "${absent[@]}"
  if [[ -t 0 && -t 1 ]]; then
    read -r -p 'Install them now? This also updates your system. / Şimdi kurulsun mu? Sistemini de günceller. [Y/n] ' answer
    if [[ -z $answer || $answer == [YyEe]* ]]; then
      sudo pacman -Syu --needed "${absent[@]}" || { echo 'The packages were not installed. / Paketler kurulmadı.' >&2; exit 1; }
    fi
  fi
fi
if [[ -x "$dest/bin/mirrors" && ! -L "$dest" ]]; then
  echo 'Mirrors is already installed. Updating it and keeping your library, prefixes and runners.'
  exec python3 -I update.py "$@"
fi
if [[ -e "$dest" || -L "$dest" || -e "$desktop" || -L "$desktop" ]]; then
  echo 'Mirrors installation or desktop entry already exists. Nothing was overwritten.' >&2
  exit 1
fi
runner=/usr/share/steam/compatibilitytools.d/proton-cachyos-slr
missing=()
for util in systemd-run umu-run desktop-file-validate xdg-mime bsdtar rsync kbuildsycoca6 python3; do
  command -v "$util" >/dev/null || missing+=("$util")
done
[[ -x "$runner/proton" && -r "$runner/version" ]] || missing+=(proton-cachyos-slr)
if (( ${#missing[@]} )); then
  echo "Missing: ${missing[*]}" >&2
  echo 'Install the packages below, then run this installer again.' >&2
  echo "  sudo pacman -Syu --needed ${packages[*]}" >&2
  exit 1
fi
version=$(awk '{print $2}' "$runner/version" | sed -E 's/^cachyos-([0-9.]+)-([0-9]+)-slr$/CachyOS-\1.\2/')
[[ $version =~ ^CachyOS-[0-9.]+$ ]] || { echo 'Unknown CachyOS Proton version format.' >&2; exit 1; }
if [[ $# -gt 0 ]]; then
  binary=$(realpath "$1")
else
  cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DMIRRORS_TEST=OFF -DMIRRORS_NATIVE_PREVIEW=OFF
  cmake --build build
  binary="$PWD/build/mirrors"
fi
test -x "$binary"
# Neither path existed above, so a failed first installation can be undone completely.
trap 'rm -rf -- "$dest"; rm -f -- "$desktop"; echo "Installation failed. Partial files were removed." >&2' ERR
mkdir -p "$dest"/{bin,src,runners,config,logs,data/umu,cache,prefixes,art,state} "$(dirname "$desktop")"
install -m755 "$binary" "$dest/bin/mirrors"
install -m644 worker.py clients.py sandbox.py installed.py emu_install.py friend.py remote.py plugin.py mirrors.svg "$dest/bin/"
cp -- *.inc online_translation.py godot_text.py translation_state.py game_text.py packed_text.py unity_text.py main.cpp windows.cpp client.h art.h CMakeLists.txt worker.py clients.py sandbox.py installed.py emu_install.py friend.py remote.py plugin.py mirrors.svg install.sh README.md README.tr.md update.py CHANGELOG.md LICENSE "$dest/src/"
cp -R -- themes "$dest/"
cp -R -- themes "$dest/src/"
cp -R -- docs tests "$dest/src/"
cp -a --reflink=auto "$runner" "$dest/runners/$version"
# Reuse the local UMU runtime without sharing its writable state or temporary mounts.
for runtime in steamrt3 steamrt4; do
  rt="$HOME/.local/share/umu/$runtime"
  if [[ -x "$rt/_v2-entry-point" && -e "$rt/.installed.ok" ]]; then
    rsync -a --exclude='/var/' "$rt/" "$dest/data/umu/$runtime/"
  fi
done
mime=application/vnd.microsoft.portable-executable
xdg-mime query default "$mime" > "$dest/config/previous-mime.txt" || true
cat > "$desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=Mirrors
Comment=Launch Windows games in dedicated Proton prefixes
Comment[tr]=Windows oyunlarını ayrı Proton ortamlarında çalıştır
Exec="$dest/bin/mirrors" %F
Icon=$dest/bin/mirrors.svg
Terminal=false
Categories=Game;
MimeType=$mime;
StartupNotify=false
Keywords=Proton;Windows;EXE;UMU;
ENTRY
desktop-file-validate "$desktop"
kbuildsycoca6 --noincremental
trap - ERR
if (( make_default )); then
  xdg-mime default mirrors.desktop "$mime"
  kbuildsycoca6
  echo "Default EXE handler: $(xdg-mime query default "$mime")"
fi
echo "Installed: $dest/bin/mirrors"
