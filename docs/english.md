# Mirrors

[English overview](../README.md) · [Türkçe](guide.tr.md) · [Download](https://github.com/Niyaziutku/Mirrors/releases/latest) · [MIT](../LICENSE)

Mirrors is a standalone Proton launcher for CachyOS x86-64 and KDE Plasma 6. Open a trusted Windows EXE in Dolphin to give it a dedicated Windows environment (prefix). Open it again to reuse that environment. Different paths get their own cards, even when the filenames match.

![Sample library with a shared prefix for a game and its mod manager](library-en.png)

[Changes](../CHANGELOG.md). Back up your library before switching versions. The original v1.0.0 release drops newer fields when saving.

## Install from source

This builds **v1.8.1**. The [prebuilt release](../README.md#install) needs no compiler.

Use a Plasma 6 session with systemd user services, the CachyOS and multilib repositories, and Vulkan drivers for your GPU including 32-bit support where needed. The first command also updates your system. Review the package transaction before accepting it.

```bash
sudo pacman -Syu --needed base-devel git cmake ninja qt6-base qt6-svg qt6-wayland \
  kglobalaccel kglobalacceld kservice sdl3 python umu-launcher proton-cachyos-slr \
  libarchive rsync desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
git clone --depth 1 --branch v1.8.1 https://github.com/Niyaziutku/Mirrors.git
cd Mirrors
bash install.sh --no-default
~/.Mirrors/bin/mirrors
```

Run the installer as your desktop user. Omit `--no-default` to make Mirrors your default EXE handler. For the prebuilt archive, verify the download against the release SHA256SUMS, extract it and run `bash install.sh --no-default` inside the extracted folder. It uses the included program, so build tools are optional.

If Mirrors is already installed, the installer updates it and keeps your library, prefixes and runners. Any other `~/.Mirrors` directory or desktop entry is left untouched and stops the installation. A first installation copies the local CachyOS Proton build from `/usr/share/steam/compatibilitytools.d/proton-cachyos-slr`. Allow several GB for the copy, UMU runtime and prefixes. The first launch may require internet access. Other distributions may need changes to package names and paths.

## Play

- Drop a game onto the window to add it without launching. Open a setup EXE to run it. Mirrors looks at new shortcuts while the setup is open, and at the uninstall list and new files, also outside C:, when it closes. A clear result is added to the prefix by itself, otherwise you choose. If one is missing, right-click the card → **Find installed programs**. Use **Add EXE** if the search misses it.
- Drag one card onto another prefix header to share a prefix. External EXEs stay in place. A dedicated application folder inside a prefix can move, but registry entries and scattered saves do not merge. **Stop** affects every active program in that prefix.
- Drop a folder, mod, save or any other file onto a prefix, or use **＋ Folder** or right-click → **Add files**. Choose where it goes on drive C: (folders go to `C:\Games`, loose files beside the game). Existing files are only overwritten after you agree. **Link instead of copying** uses no space, but the program then works on your original files. It is not offered for sandboxes, because a link leads out of them. Close the prefix first.
- Open **Settings → Proton** to pick the default for new prefixes. Existing cards have their own prefix settings. Import installed Valve Stable, Hotfix or Experimental copies, fetch Experimental through anonymous SteamCMD, or browse GE-Proton, UMU-Proton and CachyOS builds. Valve Proton 9.0 needs a local copy. UMU-Proton 9.0 is a community build.
- Use **Meta+Alt+M** while Mirrors is running to toggle the library. Game shortcuts, accent colors and SDL 3 controller navigation are available. Missing covers are looked up in the Steam store by game title, or by folder name for files such as `Launcher.exe`. Steam games use the picture Steam already keeps on disk. Turn this off in Settings if titles should not be sent.

### Filters and trash

With multiple sources, the filter shows **All** and only sources represented in the visible library. With a single source the filter disappears. Desktop and fullscreen use the same list for PgUp/PgDn and controller shoulders.

Right-click **Trash** in the sidebar → **Empty trash**. One confirmation covers all of Mirrors trash, including items outside the current search. Prefixes and their saves are permanently deleted. Busy prefixes and those with attached cards are skipped. System trash is unaffected.

**Folder missing** means the folder no longer exists. **Remove entry** removes only the record. Bulk cleanup counts missing folders separately. If a folder returns while you are confirming, Mirrors keeps it. **Folder unavailable** indicates a path that cannot be safely checked. It is skipped. Removing an entry does not recover saves.

### Hidden prefixes

Right-click a header or card and choose **Hide prefix**, or use **Prefix settings**. All cards sharing the prefix, including translated copies, disappear from the main list, search and fullscreen. Use **Hidden** in the sidebar to search, launch or **Show in library**. Files, saves, playtime and shortcuts stay in place. Hiding is a display preference. Direct EXE launches and shortcuts still work.

## Limits

A prefix does not restrict access to your files, the [sandbox](#sandbox) does. Back up saves before switching Proton builds or deleting prefixes. Deleting a prefix permanently removes its contents. Playtime can include launcher time. No cloud backup, built-in app updater or universal anti-cheat compatibility. Physical controller support and a broad range of commercial games have yet to be tested.

Logs live in `~/.Mirrors/logs`. Remove private paths before filing an [issue](https://github.com/Niyaziutku/Mirrors/issues). The previous EXE handler is recorded in `~/.Mirrors/config/previous-mime.txt`.

## Development

Build with a C++20 compiler, CMake 3.22+, Ninja, Qt 6 Widgets/Network/SVG, KF6 GlobalAccel and SDL 3. Python 3.11+ handles network jobs. Run `bash tests/smoke.sh` for an isolated, offscreen library test using empty EXE fixtures. Third-party dependencies retain their own licenses.

## Launch profiles

Right-click a card → **Launch options**. Write one line as in Steam: variables, then tools, `%command%` and the game’s arguments. For example `DXVK_HUD=fps gamemoderun %command% -windowed "Player One"`. Without `%command%` the line is read as game arguments. A problem is explained under the line while you type. Picking a template fills the form at once. Enter an optional name to reuse the setup on another card.

Quotes work as in a shell and `$HOME` is expanded, but no shell runs: `;`, `|`, `&` and `$( )` are refused outside quotes. Most variables are accepted, including `WINEDLLOVERRIDES` and `PROTON_*`. Names that Mirrors sets itself, such as `WINEPREFIX`, `PROTONPATH` and `PATH`, are not. Do not store secrets in this plaintext file. The working directory defaults to the EXE directory.

Use **Prefix settings → Launch options** for a prefix default. An EXE without its own options follows it, and an EXE with its own options replaces the whole set. **Use prefix defaults** goes back.

The check boxes switch to WineD3D, disable FSync, write a Proton log or add Gamescope, GameMode and MangoHud. They run in the order Gamescope → tools on your line → GameMode → MangoHud → UMU. Tools that are not installed cannot be ticked. Steam games follow the launch options stored in Steam.

## Steam prefixes

Steam prefixes are listed like the ones of Mirrors, including those of programs you added to Steam yourself. Click one to see its games. To run game A in the prefix of game B, drop A onto B, or select A and choose **Change prefix**. A Mirrors prefix works too. **Choose Proton** offers every Proton in Mirrors and in Steam. **As in Steam** undoes either choice.

- Mirrors never writes to Steam’s files. The choice is kept in Mirrors and only given to the game when you start it there. Started from Steam, the game runs as set in Steam.
- With a choice, Mirrors starts the game itself in the same container Steam uses, opens Steam first if needed, and applies the launch options stored in Steam. Steam Overlay may be missing in this mode, and cloud saves may not sync. Without a choice, the game is started through Steam as before.
- No prefix is moved or deleted. A sees the saves in B’s prefix, and its earlier saves wait in its own. Without another choice, the Proton of the prefix’s own game is used.
- If a game has no prefix yet, choosing a Proton creates it where Steam would, in `compatdata`.
- A penguin marks games whose Linux version is installed, and the **Linux** filter lists them. They use no Proton and no prefix. To change that, choose a Proton under Steam → Properties → Compatibility.
- **Steam prefixes of removed games** at the end lists what Steam left behind. Click one to open its folder. Mirrors does not delete them.
- With Flatpak Steam, prefix and Proton can only be chosen in Steam.
- Versions 1.7.0 and 1.7.1 wrote the shared prefix into Steam’s launch options. If you used that, remove `STEAM_COMPAT_DATA_PATH=…` under **Steam properties**.

## Sandbox

Install it once under **Plugins**. It can be removed only when no prefix uses it, so a program you put in a sandbox never opens without one.

A sandboxed program sees Proton, its prefix and its own folder. Your home folder, other disks, other programs, the desktop and its clipboard do not exist for it. It runs in a window of its own, so it cannot see other windows or your key presses there.

- **Your own sandboxes** · Open **Sandbox** in the sidebar → **New sandbox**, then drop in EXEs. They run side by side on one Windows desktop with a taskbar. Installed programs and saves stay until you press **Destroy**. What a program changes next to its EXE is kept in the sandbox (`mirrors-files` in its folder), the original files do not change. An EXE added while the desktop is open is visible after you close and reopen it.
- **Throwaway** · Right-click a game → **Open in a throwaway sandbox**. Everything it installs or changes is deleted when it closes, and the original files do not change. If it left files in its folder, Mirrors asks whether to keep them. Links are never copied. If Mirrors crashes, the program is stopped too.
- **One prefix** · **Prefix settings → Sandbox**. The game keeps its saves inside its prefix. Turning it off asks first, because the program can see your files from then on.
- **All Mirrors games** · **Settings → Sandbox**. A prefix can still have its own choice.

Internet and sound are off by default. With internet on, the program also reaches your local network and services on this computer, and Linux 6.12 or newer is needed. With sound on, it can also hear the microphone.

Limits:

- It is not a virtual machine. Malware that uses a flaw in the Linux kernel or the graphics driver can get out. Use a separate computer for serious malware.
- Your user name is visible in the folder paths.
- Without gamescope the program can see other windows and key presses. Mirrors warns you. Install it with `sudo pacman -S gamescope`.
- Folders that may hold personal files, such as your home folder or Downloads, are not shared. The program then sees only its EXE, and files it writes next to it are lost.
- Two programs can run at the same time only in a sandbox made on the Sandbox page, not in a sandboxed prefix. Anti-cheat and online games may not work.
- Games of Steam and other clients are not affected, and a Steam game cannot use a sandboxed prefix.
- Valve Proton needs an installed Steam here as well. The others do not.

## Fullscreen

Use F11 or controller Back to enter. Move with arrows, D-pad or left stick. A / Enter launches the selected EXE. B / Esc returns to desktop. Start / F2 opens a live display menu for the theme, sounds and startup mode. Choose Apply and return to save. [Create a theme](themes.md).

[Experimental native Windows x64 UI and CI](windows.md)

## Local clients

**Library → Refresh** or **Sources → Refresh local games** reads the installed games of Steam, Heroic (Epic, GOG, Amazon and games you added yourself) and Lutris. Native and Flatpak default locations are checked. Programs found in `~/.wine`, `~/.local/share/wineprefixes` and `~/Games` prefixes are offered once in a list, and open with Wine in the prefix they are in. Other games start through their own launcher: use it for login, updates and stopping. Reconnect removable drives and refresh to restore missing titles. Bottles is not supported. No account sync.

## Emulators

Choose **Emulators → Add**. See the [Linux adapter table and profile limits](linux-systems.md). Use the emulator for in-game mappings and user-provided keys or firmware. Mirrors only checks optional paths for existence and does not save or forward them.

## Navigation bindings

Open **Sources → Controls**. Select keyboard, all controllers, or the connected SDL controller model. Choose all titles or a single card. Record one unmodified key, pick a button or use Capture. Choose either analog stick or disable it and adjust deadzone from 10 to 95 percent. Duplicate bindings are rejected. Defaults then Save resets the profile. F11 stays reserved. Controllers with the same SDL GUID share settings. These bindings only affect Mirrors fullscreen navigation. For in-game bindings, open the emulator’s input settings.

The Windows x64 cross-build passed its isolated Wine/Xvfb startup smoke test. Native Windows CI and ZIP verification are pending.

[Linux systems, local emulators and controller settings](linux-systems.md)

## Recovery

To update, close Mirrors and run the [install command](../README.md#update) of the latest release. It updates bin and adds missing bundled themes. The src snapshot from the first installation stays unchanged. A lock left by a crash is cleared automatically. If the updater still asks you to close Mirrors, it is running. For rollback, close Mirrors, save a copy of the current library, move bin aside and copy bin and library.json from the same backup. Changes since the backup need to be reconciled manually.

If a launch fails, check **Prefix settings**, EXE path, working directory, optional wrappers and the latest log under `~/.Mirrors/logs`. Use **Open With** in Dolphin if the association is missing. **Stop** targets Mirrors sessions in that prefix. Save progress before quitting. Control delegated titles in Steam or Heroic.

**Settings → Proton** refreshes the available GitHub builds, Steam copies and local pacman metadata. Updated packages with the same name get a separate revision. A runner without a build record is compared with the installed package. If it differs, its state is shown as unknown. Cancel the operation or close settings to abort. Select the previous runner to roll back. Local Valve detection compares version, manifest, launcher and wineserver. SteamCMD checks Experimental on demand. Metadata and network availability limit results.

Search ignores case, punctuation and spacing. Manual cover lookup lets you disambiguate Steam IDs. Automatic lookup skips ambiguous results. Use PgUp/PgDn or controller shoulders for source filters. **Mods → Install and apply** updates both views. [Theme format](themes.md)

## Translation

1. Right-click a local EXE → **Translate game**, or select the card and press **Translate**. Choose the game language, the target language and an engine. Mirrors remembers the choice.
2. Press **Translate**. If they are missing, Mirrors downloads Diyalog (27 MB) and installs the `crow-translate` package after you enter your password. You can also install both in advance under **Plugins**.
3. The first translation asks for permission to send game text to online services.
4. A complete copy is translated, so the game needs its own folder and free space for the copy. After **Pause** or a restart, choose **Resume**. Finished scenes are not sent again. **Start over** deletes the unfinished job.
5. The new card shares the original prefix. Its files are in `~/.Mirrors/games/translation-*`. The original game files are never changed, but saves, registry and settings can be shared. Back up saves first. With the game closed, **Undo translation** on the new card restores its files. It stops if those files were edited afterwards.

Updating to Mirrors 1.6 removes Diyalog 1.x and its offline models. Copies that were translated earlier keep working and can still be undone. Unfinished 1.x jobs cannot be resumed and are removed. Phrase lists stay.

Updates for Diyalog appear under **Plugins**. Mirrors checks the size and SHA-256 digest and tests the new version before switching.

### Engines

| Engine | Needs | Notes |
|---|---|---|
| Bing | Crow Translate | Default. Most natural in our English to Turkish samples |
| Google, Yandex, Reverso | Crow Translate | No account |
| DeepL | Your own [API key](https://developers.deepl.com/docs/getting-started/auth) | Sent directly to DeepL. Mirrors never saves the key. Usage counts toward your DeepL quota |

There is no offline mode. Crow Translate sends text to public [Mozhi](https://codeberg.org/aryak/mozhi) servers, which pass it to the engine. Text can appear in the server’s logs. Only translate text you may share. Game files are not uploaded. If a server does not answer, Diyalog tries another one. Public servers can be slow or limit long games. In that case pause and resume later.

Diyalog joins lines that the game wrapped in the middle of a sentence, protects variables and colour codes, and keeps the original line when a reply damages them. Machine translation still makes mistakes.

### Game phrase list

In the translation window open **Game phrase list**. Enter one match per line, e.g. `New Game = Yeni macera`. An exact match for that EXE and language pair replaces the engine’s translation. Case and punctuation matter. Do not add tags or variables. Changes apply to new and resumed jobs. Lists are kept in `~/.Mirrors/state/diyalog/phrases`, up to 64 KiB each.

### Game engines

| Engine | Supported formats |
|---|---|
| Godot | Selected .tscn and .tres fields and empty target cells in CSV with source and target columns. Requires project.godot or a separate unencrypted Godot 4 PCK (v2–4) matching the EXE stem. Limit 16 MiB per text file. Embedded packs and binary .scn, .res and .translation files are excluded. |
| Unity | Loose language JSON and CSV with Key/Id and both language columns. Recognized dialogue and UI fields in standard Mono and IL2CPP games. .assets, level and .bundle containers require readable type information and supported objects. Limit 512 MiB per file. |
| Ren’Py | Simple .rpy dialogue and choices. For readable RPC2 dialogue and simple menus inside .rpyc or standard .rpa files, the copy gets a local text filter. Tested with 8.3.7. Custom scripts and screens are excluded. |
| RPG Maker MV/MZ | Terms, choices and event text in loose data JSON or ZIP-format package.nw. Packages embedded in executable files are unsupported. |

Use trusted games only. Encrypted content is excluded. Folders with symlinks are rejected. Detection does not guarantee complete translation. Font coverage, translation quality and in-game rendering vary.

Diyalog lives in `~/.Mirrors/plugins/diyalog-2.0.0`. Unity support uses [UnityPy](https://github.com/K0lb3/UnityPy) and [TypeTreeGeneratorAPI](https://pypi.org/project/TypeTreeGeneratorAPI/0.0.10/). The Ren’Py overlay uses the [engine dialogue filter](https://www.renpy.org/doc/html/config.html#var-config.say_menu_text_filters).

[Play with a friend](friends.md)
