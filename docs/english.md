# Mirrors

[Turkish guide](../README.md) · [Download](https://github.com/Niyaziutku/Mirrors/releases/latest) · [MIT](../LICENSE)

Mirrors is a standalone Proton launcher for CachyOS x86-64 and KDE Plasma 6. Open a trusted Windows EXE in Dolphin to give it a dedicated Windows environment (prefix). Open it again to reuse that environment. Different paths get their own cards, even when the filenames match.

![Sample library with a shared prefix for a game and its mod manager](library.png)

**Development branch** · [Changes](../CHANGELOG.md). Use `--branch main` in the clone command for unreleased features. Back up your library before switching versions. The old release drops newer fields when saving.

## Install from source

Use a Plasma 6 session with systemd user services, the CachyOS and multilib repositories, and Vulkan drivers for your GPU including 32-bit support where needed. The first command also updates your system. Review the package transaction before accepting it.

```bash
sudo pacman -Syu --needed base-devel git cmake ninja qt6-base qt6-svg qt6-wayland \
  kglobalaccel kglobalacceld kservice sdl3 python umu-launcher proton-cachyos-slr \
  libarchive rsync desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
git clone --depth 1 --branch v1.0.0 https://github.com/Niyaziutku/Mirrors.git
cd Mirrors
bash install.sh --no-default
~/.Mirrors/bin/mirrors
```

Run the installer as your desktop user. Omit `--no-default` to make Mirrors your default EXE handler. For the prebuilt archive, verify the download against the release SHA256SUMS, extract it and run `bash install.sh --no-default ./bin/mirrors` inside the extracted folder. Build tools are optional for this method.

The installer refuses to overwrite an existing `~/.Mirrors` directory or desktop entry. It copies the local CachyOS Proton build from `/usr/share/steam/compatibilitytools.d/proton-cachyos-slr`. Allow several GB for the copy, UMU runtime and prefixes. The first launch may require internet access. Other distributions may need changes to package names and paths.

## Play

- Drop a game onto the window to add it without launching. Open a setup EXE to run it, install to C: and select the installed application afterwards. Use **+ EXE** if discovery misses it.
- Drag one card onto another to share a prefix. External EXEs stay in place. A dedicated application folder inside a prefix can move, but registry entries and scattered saves do not merge. **Stop** affects every active program in that prefix.
- Open **Settings → Proton** to pick the default for new prefixes. Existing cards have their own prefix settings. Import installed Valve Stable, Hotfix or Experimental copies, fetch Experimental through anonymous SteamCMD, or browse GE-Proton, UMU-Proton and CachyOS builds. Valve Proton 9.0 needs a local copy. UMU-Proton 9.0 is a community build.
- Use **Meta+Alt+M** while Mirrors is running to toggle the library. Game shortcuts, Turkish and English UI, accent colors and SDL 3 controller navigation are available. Automatic Steam cover lookup is off by default and sends the game title when enabled.

## Limits

A prefix does not restrict access to your files. Only run software you trust. Back up saves before switching Proton builds or deleting prefixes. Deleting a prefix permanently removes its contents. Playtime can include launcher time. No cloud backup, built-in app updater or universal anti-cheat compatibility. Physical controller support and a broad range of commercial games have yet to be tested.

Logs live in `~/.Mirrors/logs`. Remove private paths before filing an [issue](https://github.com/Niyaziutku/Mirrors/issues). The previous EXE handler is recorded in `~/.Mirrors/config/previous-mime.txt`.

## Development

Build with a C++20 compiler, CMake 3.22+, Ninja, Qt 6 Widgets/Network/SVG, KF6 GlobalAccel and SDL 3. Python 3.11+ handles network jobs. Run `bash tests/smoke.sh` for an isolated, offscreen library test using empty EXE fixtures. Third-party dependencies retain their own licenses.

## Launch profiles on main

Right-click a card → **Launch options**. Select an EXE first on shared cards. Choose a template and **Apply** to fill the form, then **Save**. Enter an optional name to reuse it on another card. Replacing a named template needs confirmation. Copies already applied remain independent. Empty prefix and Prefix settings can seed newly added EXEs. Templates install no dependencies and clone no files.

Default clears extra options. Game requests a DXVK FPS counter, Legacy game uses WineD3D and Application requests a 30 FPS DXVK cap. DXVK settings only affect DXVK applications. Each nonempty argument line becomes one literal argument, including spaces. No shell, quoting or Steam placeholder expansion. The working directory defaults to the EXE directory. Check any copied absolute path. Enter one NAME=value per line using the [supported names](guide.tr.md#başlatma-seçenekleri-main), e.g. `GAME_MODE=practice`. Do not store secrets in this plaintext file.

**Proton and tools** offers WineD3D, disabling FSync and Proton logs. Checked wrappers run in the order Gamescope → GameMode → MangoHud → UMU. A missing executable under `/usr/bin` or invalid directory blocks launch. Presence does not guarantee driver or session compatibility. Steam settings stay untouched.

## Fullscreen on main

Use F11 or controller Back to enter. Move with arrows, D-pad or left stick. A / Enter launches the selected EXE. B / Esc returns to desktop. Start / F2 opens a live display menu for the theme, sounds and startup mode. Choose Apply and return to save. [Create a theme](themes.md).

[Experimental native Windows x64 UI and CI](windows.md)

## Local clients on main

**Sources → Refresh local games** replaces the local client index using installed Steam manifests and Heroic’s GOG and Epic lists. Native and Flatpak default locations are checked. Reconnect removable drives and refresh to restore missing titles. Launches delegate to [Steam](https://help.steampowered.com/en/faqs/view/0188-6BB7-D467-08E1) or [Heroic’s launch protocol](https://github.com/Heroic-Games-Launcher/HeroicGamesLauncher/blob/main/src/backend/shortcuts/shortcuts/shortcuts.ts). Use the client for login, stopping games and runner management. Runner folders are candidates only. Per-game selection is unknown. No account sync.

## Emulators on main

**Sources → Emulators** selects a trusted local executable and one top-level game folder per platform. **Scan and save** replaces only that platform’s index. No recursion, symlinks, archives or file moves. Start from Sources or fullscreen. The adapter passes a single absolute path to [mGBA Qt](https://manpages.ubuntu.com/manpages/jammy/man6/mgba-qt.6.html) (.gba) or a [Ryujinx build accepting positional launch paths](https://deepwiki.com/alula/Ryujinx/7.2-apphost-and-emulation-loop) (.xci, .nsp). Executable names accepted are mgba, mgba-qt, Ryujinx, Ryujinx.Ava and Ryujinx.AppImage. No actual emulator version or game has been tested. Optional file checks only inspect metadata and do not persist or forward key or firmware paths. Check installation and in-game controls inside the emulator.

## Navigation bindings on main

Open **Sources → Controls**. Select keyboard, all controllers, or the connected SDL controller model. Choose all titles or a single card. Record one unmodified key, pick a button or use Capture. Choose either analog stick or disable it and adjust deadzone from 10 to 95 percent. Duplicate bindings are rejected. Defaults then Save resets the profile. F11 stays reserved. Controllers with the same SDL GUID share settings. These bindings only affect Mirrors fullscreen navigation. For in-game bindings, open the emulator’s input settings.

The Windows x64 cross-build passed its isolated Wine/Xvfb startup smoke test. Native Windows CI and ZIP verification are pending.

[Linux systems, local emulators and controller settings](linux-systems.md)
