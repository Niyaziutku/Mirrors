# Mirrors

[English overview](../README.md) · [Türkçe](guide.tr.md) · [Download](https://github.com/Niyaziutku/Mirrors/releases/latest) · [MIT](../LICENSE)

Mirrors is a standalone Proton launcher for CachyOS x86-64 and KDE Plasma 6. Open a trusted Windows EXE in Dolphin to give it a dedicated Windows environment (prefix). Open it again to reuse that environment. Different paths get their own cards, even when the filenames match.

![Sample library with a shared prefix for a game and its mod manager](library-en.png)

**Development branch** · [Changes](../CHANGELOG.md). Use `--branch main` in the clone command for unreleased features. Back up your library before switching versions. The original v1.0.0 release drops newer fields when saving.

## Install from source

The example installs **v1.1.0**. For current features see [main installation and update](../README.md#quick-start).

Use a Plasma 6 session with systemd user services, the CachyOS and multilib repositories, and Vulkan drivers for your GPU including 32-bit support where needed. The first command also updates your system. Review the package transaction before accepting it.

```bash
sudo pacman -Syu --needed base-devel git cmake ninja qt6-base qt6-svg qt6-wayland \
  kglobalaccel kglobalacceld kservice sdl3 python umu-launcher proton-cachyos-slr \
  libarchive rsync desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
git clone --depth 1 --branch v1.1.0 https://github.com/Niyaziutku/Mirrors.git
cd Mirrors
bash install.sh --no-default
~/.Mirrors/bin/mirrors
```

Run the installer as your desktop user. Omit `--no-default` to make Mirrors your default EXE handler. For the prebuilt archive, verify the download against the release SHA256SUMS, extract it and run `bash install.sh --no-default ./bin/mirrors` inside the extracted folder. Build tools are optional for this method.

The installer refuses to overwrite an existing `~/.Mirrors` directory or desktop entry. It copies the local CachyOS Proton build from `/usr/share/steam/compatibilitytools.d/proton-cachyos-slr`. Allow several GB for the copy, UMU runtime and prefixes. The first launch may require internet access. Other distributions may need changes to package names and paths.

## Play

- Drop a game onto the window to add it without launching. Open a setup EXE to run it, install to C: and select the installed application afterwards. Use **+ EXE** if discovery misses it.
- Drag one card onto another prefix header to share a prefix. External EXEs stay in place. A dedicated application folder inside a prefix can move, but registry entries and scattered saves do not merge. **Stop** affects every active program in that prefix.
- Open **Settings → Proton** to pick the default for new prefixes. Existing cards have their own prefix settings. Import installed Valve Stable, Hotfix or Experimental copies, fetch Experimental through anonymous SteamCMD, or browse GE-Proton, UMU-Proton and CachyOS builds. Valve Proton 9.0 needs a local copy. UMU-Proton 9.0 is a community build.
- Use **Meta+Alt+M** while Mirrors is running to toggle the library. Game shortcuts, Turkish and English UI, accent colors and SDL 3 controller navigation are available. Automatic Steam cover lookup is off by default and sends the game title when enabled.

## Limits

A prefix does not restrict access to your files. Only run software you trust. Back up saves before switching Proton builds or deleting prefixes. Deleting a prefix permanently removes its contents. Playtime can include launcher time. No cloud backup, built-in app updater or universal anti-cheat compatibility. Physical controller support and a broad range of commercial games have yet to be tested.

Logs live in `~/.Mirrors/logs`. Remove private paths before filing an [issue](https://github.com/Niyaziutku/Mirrors/issues). The previous EXE handler is recorded in `~/.Mirrors/config/previous-mime.txt`.

## Development

Build with a C++20 compiler, CMake 3.22+, Ninja, Qt 6 Widgets/Network/SVG, KF6 GlobalAccel and SDL 3. Python 3.11+ handles network jobs. Run `bash tests/smoke.sh` for an isolated, offscreen library test using empty EXE fixtures. Third-party dependencies retain their own licenses.

## Launch profiles

Right-click a card → **Launch options**. Select an EXE first on shared cards. Choose a template and **Apply** to fill the form, then **Save**. Enter an optional name to reuse it on another card. Replacing a named template needs confirmation. Copies already applied remain independent. Use **Prefix settings → Launch options** and save both dialogs. Every EXE without a personal override inherits the current prefix settings. An EXE profile replaces the whole set. **Use prefix defaults** restores inheritance. Existing nonempty profiles stay independent. Templates install no dependencies and clone no files.

Default clears extra options. Game requests a DXVK FPS counter, Legacy game uses WineD3D and Application requests a 30 FPS DXVK cap. DXVK settings only affect DXVK applications. Each nonempty argument line becomes one literal argument, including spaces. No shell, quoting or Steam placeholder expansion. The working directory defaults to the EXE directory. Check any copied absolute path. Enter one NAME=value per line using the [supported names](guide.tr.md#başlatma-seçenekleri), e.g. `GAME_MODE=practice`. Do not store secrets in this plaintext file.

**Proton and tools** offers WineD3D, disabling FSync and Proton logs. Checked wrappers run in the order Gamescope → GameMode → MangoHud → UMU. A missing executable under `/usr/bin` or invalid directory blocks launch. Presence does not guarantee driver or session compatibility. Steam settings stay untouched.

## Fullscreen

Use F11 or controller Back to enter. Move with arrows, D-pad or left stick. A / Enter launches the selected EXE. B / Esc returns to desktop. Start / F2 opens a live display menu for the theme, sounds and startup mode. Choose Apply and return to save. [Create a theme](themes.md).

[Experimental native Windows x64 UI and CI](windows.md)

## Local clients

**Sources → Refresh local games** replaces the local client index using installed Steam manifests and Heroic’s GOG and Epic lists. Native and Flatpak default locations are checked. Reconnect removable drives and refresh to restore missing titles. Launches delegate to [Steam](https://help.steampowered.com/en/faqs/view/0188-6BB7-D467-08E1) or [Heroic’s launch protocol](https://github.com/Heroic-Games-Launcher/HeroicGamesLauncher/blob/main/src/backend/shortcuts/shortcuts/shortcuts.ts). Use the client for login, stopping games and runner management. Runner folders are candidates only. Per-game selection is unknown. No account sync.

## Emulators

Choose **Emulators → Add**. See the [Linux adapter table and profile limits](linux-systems.md). Use the emulator for in-game mappings and user-provided keys or firmware. Mirrors only checks optional paths for existence and does not save or forward them.

## Navigation bindings

Open **Sources → Controls**. Select keyboard, all controllers, or the connected SDL controller model. Choose all titles or a single card. Record one unmodified key, pick a button or use Capture. Choose either analog stick or disable it and adjust deadzone from 10 to 95 percent. Duplicate bindings are rejected. Defaults then Save resets the profile. F11 stays reserved. Controllers with the same SDL GUID share settings. These bindings only affect Mirrors fullscreen navigation. For in-game bindings, open the emulator’s input settings.

The Windows x64 cross-build passed its isolated Wine/Xvfb startup smoke test. Native Windows CI and ZIP verification are pending.

[Linux systems, local emulators and controller settings](linux-systems.md)

## Recovery

For v1.1.0 use the [release](https://github.com/Niyaziutku/Mirrors/releases/tag/v1.1.0), verify the downloaded archive against SHA256SUMS and install in a new location as described above. For an existing installation use [update.py](../README.md#quick-start). It updates bin and adds missing bundled themes. Continue building from your Git checkout. The original src snapshot stays unchanged. A lock means Mirrors must be closed. For rollback, close Mirrors, save a copy of the current library, move bin aside and copy bin and library.json from the same backup. Changes since the backup need to be reconciled manually.

If a launch fails, check **Prefix settings**, EXE path, working directory, optional wrappers and the latest log under `~/.Mirrors/logs`. Use **Open With** in Dolphin if the association is missing. **Stop** targets Mirrors sessions in that prefix. Save progress before quitting. Control delegated titles in Steam or Heroic.

**Settings → Proton** refreshes the available GitHub builds, Steam copies and local pacman metadata. Updated packages with the same name get a separate revision. A missing build record is shown as unknown. Cancel the operation or close settings to abort. Select the previous runner to roll back. Local Valve detection compares version, manifest, launcher and wineserver. SteamCMD checks Experimental on demand. Metadata and network availability limit results.

Search ignores case, punctuation and spacing. Manual cover lookup lets you disambiguate Steam IDs. Automatic lookup skips ambiguous results. Use PgUp/PgDn or controller shoulders for source filters. **Mods → Install and apply** updates both views. [Theme format](themes.md)

## Translation

1. Finish any games and downloads. **Plugins → Diyalog → Download** fetches about 903 MB from GitHub. Allow 2.5 GB free. Mirrors checks the size and SHA-256, tests a staged installation and restarts on success. **Play with a friend** works independently.
2. Right-click a stopped local EXE card. Choose **Settings → Translation → Translate game**, then select the source and target languages. **Fast** and **Quality** use the same local CPU models. Quality considers more candidate translations. English, Turkish, Japanese and Russian are included. Pairs without English translate via English.
3. Select **Translate offline** to follow progress. Use a dedicated game folder and allow space for a full copy. Mirrors checks the report and EXE contents. The copy stays under `~/.Mirrors/games/translation-*`. Only **Launch translated copy in a new prefix** starts it. Existing saves and prefix components are not cloned.

| Engine | Loose text support and limits |
|---|---|
| RPG Maker MV/MZ | Open JSON events, choices and terms in a complete game folder |
| Unity | Language tables in localization JSON, flat source language files such as English.json, CSV with Key/Id and both language columns. For a flat file select the source language in the copy. No .assets or .bundle unpacking. |
| Ren’Py visual novels | Simple dialogue and menu choices in loose .rpy scripts under game. Screens, Python blocks, tl and .rpa/.rpyc-only games are excluded. |

Detection does not guarantee editable text. Translation and font coverage vary. Folders containing symlinks are rejected. If installation fails, check free space and connectivity before retrying. The add-on includes its own runtime and [Argos models](https://github.com/argosopentech/argos-translate/issues/533) under `~/.Mirrors/plugins/diyalog-1.0`. No separate Diyalog installation, model downloads or launcher selection are needed. Translation sends no game text over the network.

[Play with a friend and network limits](friends.md)
