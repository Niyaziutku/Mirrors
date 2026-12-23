# Mirrors

[English overview](../README.md) · [Türkçe](guide.tr.md) · [Download](https://github.com/Niyaziutku/Mirrors/releases/latest) · [MIT](../LICENSE)

Mirrors is a standalone Proton launcher for CachyOS x86-64 and KDE Plasma 6. Open a trusted Windows EXE in Dolphin to give it a dedicated Windows environment (prefix). Open it again to reuse that environment. Different paths get their own cards, even when the filenames match.

![Sample library with a shared prefix for a game and its mod manager](library-en.png)

**Development branch** · [Changes](../CHANGELOG.md). Use `--branch main` in the clone command for unreleased features. Back up your library before switching versions. The original v1.0.0 release drops newer fields when saving.

## Install from source

The example installs **v1.5.2**. For current features see [main installation and update](../README.md#quick-start).

Use a Plasma 6 session with systemd user services, the CachyOS and multilib repositories, and Vulkan drivers for your GPU including 32-bit support where needed. The first command also updates your system. Review the package transaction before accepting it.

```bash
sudo pacman -Syu --needed base-devel git cmake ninja qt6-base qt6-svg qt6-wayland \
  kglobalaccel kglobalacceld kservice sdl3 python umu-launcher proton-cachyos-slr \
  libarchive rsync desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
git clone --depth 1 --branch v1.5.2 https://github.com/Niyaziutku/Mirrors.git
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

### Filters and trash

With multiple sources, the filter shows **All** and only sources represented in the visible library. With a single source the filter disappears. Desktop and fullscreen use the same list for PgUp/PgDn and controller shoulders.

Right-click **Trash** in the sidebar → **Empty trash**. One confirmation covers all of Mirrors trash, including items outside the current search. Prefixes and their saves are permanently deleted. Busy prefixes and those with attached cards are skipped. System trash is unaffected.

**Folder missing** means the folder no longer exists. **Remove entry** removes only the record. Bulk cleanup counts missing folders separately. If a folder returns while you are confirming, Mirrors keeps it. **Folder unavailable** indicates a path that cannot be safely checked. It is skipped. Removing an entry does not recover saves.

### Hidden prefixes

Right-click a header or card and choose **Hide prefix**, or use **Prefix settings**. All cards sharing the prefix, including translated copies, disappear from the main list, search and fullscreen. Use **Hidden** in the sidebar to search, launch or **Show in library**. Files, saves, playtime and shortcuts stay in place. Hiding is a display preference. Direct EXE launches and shortcuts still work.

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

For v1.5.2 use the [release](https://github.com/Niyaziutku/Mirrors/releases/tag/v1.5.2), verify the downloaded archive against SHA256SUMS and install in a new location as described above. For an existing installation use [update.py](../README.md#quick-start). It updates bin and adds missing bundled themes. Continue building from your Git checkout. The original src snapshot stays unchanged. A lock means Mirrors must be closed. For rollback, close Mirrors, save a copy of the current library, move bin aside and copy bin and library.json from the same backup. Changes since the backup need to be reconciled manually.

If a launch fails, check **Prefix settings**, EXE path, working directory, optional wrappers and the latest log under `~/.Mirrors/logs`. Use **Open With** in Dolphin if the association is missing. **Stop** targets Mirrors sessions in that prefix. Save progress before quitting. Control delegated titles in Steam or Heroic.

**Settings → Proton** refreshes the available GitHub builds, Steam copies and local pacman metadata. Updated packages with the same name get a separate revision. A missing build record is shown as unknown. Cancel the operation or close settings to abort. Select the previous runner to roll back. Local Valve detection compares version, manifest, launcher and wineserver. SteamCMD checks Experimental on demand. Metadata and network availability limit results.

Search ignores case, punctuation and spacing. Manual cover lookup lets you disambiguate Steam IDs. Automatic lookup skips ambiguous results. Use PgUp/PgDn or controller shoulders for source filters. **Mods → Install and apply** updates both views. [Theme format](themes.md)

## Translation

1. If you use Mirrors 1.4 or earlier, upgrade the app once as described above. Close games. In the sidebar, **Plugins → Diyalog → Download** fetches about 932 MB on first install and restarts Mirrors. Allow 2.5 GB free.
2. Opening **Plugins** checks GitHub for compatible releases. Choose **Update** to start the download. Diyalog 1.1–1.3 → 1.4.0 needs about 57 KB. Upgrading from 1.0 needs an additional 30 MB. Mirrors checks the size and SHA-256 digest, tests the staged plugin and switches versions on success. Installed models stay in place.
3. Right-click a local EXE → **Settings → Translation → Translate game**. Choose English, Turkish, Japanese or Russian. Offline pairs without English use English as an intermediate language. Fast and Quality use the same offline models. Short answers can draw on the previous line. Some stretched replies are normalized, especially for English to Turkish, e.g. “Yessss!” → “Evet!”. Dialogue stored out of order can still lose context.
4. **Translate copy** needs a dedicated game folder and room for a complete copy plus backups of changed files. After **Pause and close** or a restart, choose **Resume** on the same card. Files are scanned again and completed blocks are reused. The last incomplete block may repeat. Confirm **Discard progress** to delete a pending job.
5. The new card shares the original prefix. Game files remain separate in `~/.Mirrors/games/translation-*`. It launches only on request. Translation leaves the original game files alone. Playing can share saves, registry and settings. Back up saves first. Existing cards stay in their current prefixes. With the game closed, choose **Undo translation** on the new card. This restores changed files and removes translation additions. It stops on conflicting edits and keeps the copy and unrelated saves. Older translations without a backup cannot be undone.

Pending jobs live under `~/.Mirrors/state/diyalog/pending` and per-copy backups under `~/.Mirrors/state/diyalog/undo`. Keep the backups and plugin folders.

### Game phrase list

In Mirrors 1.5 with Diyalog 1.4, select the languages and open **Diyalog · Offline → Game phrase list**. Enter one match per line, e.g. `New Game = Yeni macera`, and save. An exact match for that EXE and language pair overrides the offline model. Match case and punctuation. Use plain text without tags, placeholders or commands. Delete a line and save to remove it. Changes apply to new or resumed jobs. Completed copies stay unchanged. Lists are kept locally in `~/.Mirrors/state/diyalog/phrases`, up to 64 KiB each.

### Translation services

Requires Mirrors 1.4 and Diyalog 1.3. **Diyalog · Offline** is the default. Fast can use up to two preceding lines and Quality up to three. English to Turkish includes direct idioms, slang and short replies without a profanity filter. Models and services can still make mistakes or soften wording.

- Enable [API access](https://cloud.google.com/translate/docs/setup) for [Google Cloud Translation Basic](https://cloud.google.com/translate/docs/reference/rest/v2/translate). For [DeepL](https://developers.deepl.com/docs/getting-started/auth) choose Free or Pro to match the key. Enter your API key for each run. Mirrors does not save it. DeepL may receive up to 480 characters of context from the previous three lines.
- For [Crow Translate](https://apps.kde.org/crowtranslate/) use **Setup and access** to find the Linux package. Requires `/usr/bin/crow` and a working Mozhi instance. Tested locally with Crow 4.1. Crow routes Google, DeepL or Bing requests through Mozhi. Text can appear in the Mozhi request URL and server logs.
- Approve transmission for each online run, including resume. Only use text you may share. Game files are not uploaded. Services may charge fees. The default 25,000-character limit counts outgoing text and context for this run. It is not a billing cap. Choose **Resume** on the same card after reaching the limit. Discard pending progress to change providers. There is no automatic fallback to another service on failure.

### Game engines

| Engine | Supported formats |
|---|---|
| Godot | Selected .tscn and .tres fields and empty target cells in CSV with source and target columns. Requires project.godot or a separate unencrypted Godot 4 PCK (v2–4) matching the EXE stem. Limit 16 MiB per text file. Embedded packs and binary .scn, .res and .translation files are excluded. |
| Unity | Loose language JSON and CSV with Key/Id and both language columns. Recognized dialogue and UI fields in standard Mono and IL2CPP games. .assets, level and .bundle containers require readable type information and supported objects. Limit 512 MiB per file. |
| Ren’Py | Simple .rpy dialogue and choices. For readable RPC2 dialogue and simple menus inside .rpyc or standard .rpa files, the copy gets a local text filter. Tested with 8.3.7. Custom scripts and screens are excluded. |
| RPG Maker MV/MZ | Terms, choices and event text in loose data JSON or ZIP-format package.nw. Packages embedded in executable files are unsupported. |

Use trusted games only. Encrypted content is excluded. Folders with symlinks are rejected. Detection does not guarantee complete translation. Font coverage, translation quality and in-game rendering vary. P2P is independent of translation.

`~/.Mirrors/plugins/diyalog-1.0` provides the runtime and [Argos models](https://github.com/argosopentech/argos-translate/issues/533), while `diyalog-1.1` adds format support. Unity support uses [UnityPy](https://github.com/K0lb3/UnityPy) and [TypeTreeGeneratorAPI](https://pypi.org/project/TypeTreeGeneratorAPI/0.0.10/). The Ren’Py overlay uses the [engine dialogue filter](https://www.renpy.org/doc/html/config.html#var-config.say_menu_text_filters).

[Play with a friend and network limits](friends.md)
