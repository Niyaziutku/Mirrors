# Mirrors

A Proton game launcher for Linux. Open a Windows EXE and Mirrors gives it its own Proton environment, keeps it in your library and starts it with one click. Steam is not required for local games.

**[Türkçe](README.tr.md)** · [Install](#install) · [Guide](docs/english.md) · [Changes](CHANGELOG.md) · [Latest release](https://github.com/Niyaziutku/Mirrors/releases/latest)

![Mirrors library with a game and its mod manager sharing the Outpost prefix](docs/library-en.png)

## What it does

- **Proton without the setup.** Download GE-Proton, UMU-Proton, CachyOS or Valve Experimental builds from Settings, or use the ones Steam installed, and choose one per game. Older versions are kept.
- **One prefix per game, or a shared one.** Drop a card onto another prefix to run a game together with its mod manager or tools.
- **Folders and files too.** Drop a game folder, a mod or a save onto a prefix. Mirrors copies or links it and adds the game it finds inside. Dropped on an empty spot, a folder gets a prefix of its own.
- **Setups end with the game.** Mirrors notices what a setup installed and puts it into the same prefix, even while the setup is still open.
- **One library.** Press **Refresh** to find installed games from Steam, Heroic (Epic, GOG, Amazon) and Lutris, plus programs you added to Steam and programs inside your Wine prefixes. Covers are added automatically, and a penguin marks Linux versions.
- **Steam prefixes too.** They are listed like your own. Drop a game onto a prefix, or pick another Proton, and it starts that way from Mirrors. Your Steam settings are never changed. [How it works](docs/english.md#steam-prefixes)
- **Sandbox** plugin. Drop EXEs you do not trust into a Windows desktop of their own, run them together and destroy it all when you are done. They cannot see your files. [What it does and does not stop](docs/english.md#sandbox)
- **Emulators.** Folders for 17 systems, from NES to Switch, open in the emulator you have installed. [Supported systems](docs/linux-systems.md)
- **Fullscreen mode** for keyboard or controller, with themes and sounds.
- **Game translation** with the optional [Diyalog plugin](#translate-a-game). Pick two languages, press Translate.
- **Play with a friend** through a direct bridge. Pick a nickname and picture, send one code and manage the lobby: kick, ban or make someone admin. No server and no account. [How it works](docs/friends.md)
- **Remote Play** plugin. Only one of you needs the game. The other sees and hears it and plays with a controller. [How it works](docs/friends.md#remote-play)

The interface is available in English, Turkish, Japanese and Russian.

![Two Steam games sharing one prefix](docs/steam-prefix-en.png)

![Fullscreen library with the Drift theme](docs/fullscreen.png)

## Install

Mirrors targets **CachyOS x86-64 with KDE Plasma 6**. You also need Vulkan drivers for your GPU and a few GB of free space.

Run this one command. It lists the packages you are missing and asks before installing them.

```bash
curl -fL https://github.com/Niyaziutku/Mirrors/releases/download/v1.8.1/Mirrors-1.8.1-CachyOS-x86_64.tar.gz | tar xz && bash Mirrors-1.8.1-CachyOS-x86_64/install.sh --no-default
```

Open Mirrors from the application menu, or run `~/.Mirrors/bin/mirrors`. Leave out `--no-default` if double-clicking an EXE should open Mirrors.

### Plugins

Out of the box Mirrors is a plain Proton launcher. **Plugins** in the sidebar adds the rest, and asks before it installs any package.

| Plugin | Adds | Packages |
|---|---|---|
| **Sandbox** | Open EXEs you do not trust | gamescope |
| **Remote Play** | Play one game together with a friend | gamescope, GStreamer, steam-devices |
| **Diyalog** | Translate games | Crow Translate, 27 MB download |

![Plugins with Sandbox and Remote Play installed](docs/plugins-en.png)

### Update

Close Mirrors and your games, then run the install command of the latest release. It replaces the program and keeps your library, prefixes, Proton builds and settings. The previous program and library are saved under `~/.Mirrors/backup-*`. Game saves are not part of that backup.

<details>
<summary>Verify the download or build from source</summary>

To verify, download the archive and `SHA256SUMS` from the [release page](https://github.com/Niyaziutku/Mirrors/releases/latest) into the same folder and run

```bash
sha256sum -c --ignore-missing SHA256SUMS
```

To build, install `base-devel git cmake ninja` as well and run

```bash
git clone https://github.com/Niyaziutku/Mirrors.git
cd Mirrors
bash install.sh --no-default
```

Later, `git pull` and `bash install.sh` in the same folder build and install the update.
</details>

## First game

1. Drop an EXE or a game folder onto the window, or right-click it in Dolphin and open it with Mirrors.
2. Select the prefix and press **Play**. For a setup program, just finish the installation. The installed game appears in the same prefix. If Mirrors is not sure which program it is, it asks.
3. If a game misbehaves, try another Proton build under **Prefix settings**, or a template under **Launch options**.

**F11** opens fullscreen. **Meta+Alt+M** shows or hides the library. Right-click a prefix to hide it.

![Proton settings with the version catalog](docs/proton.png)

## Translate a game

Right-click a local game and choose **Translate game**. Pick the two languages and press **Translate**.

![Translate window with languages and engine](docs/translate-en.png)

The first time, Mirrors downloads Diyalog (27 MB) and installs [Crow Translate](https://apps.kde.org/crowtranslate/) if it is missing. Your system asks for your password for that package. There are no language packs or models to download.

- **14 languages:** English, Turkish, German, French, Spanish, Italian, Portuguese, Dutch, Polish, Russian, Ukrainian, Japanese, Korean and Chinese.
- **Engines:** Bing, Google, Yandex and Reverso work without an account. DeepL needs your own API key.
- **Your game stays as it is.** Mirrors translates a copy with its own card. You can pause, resume and undo.

Translation needs an internet connection, and the game text is sent to public Mozhi servers and the engine you pick. The copy shares its prefix with the original, so back up your saves first. Diyalog reads supported text from Unity, Ren’Py, RPG Maker MV/MZ and Godot games. Encrypted games are excluded and results vary by game. [Formats, engines and phrase lists](docs/english.md#translation)

## Play with a friend

![Lobby with the host, an admin and a guest](docs/lobby-en.png)

1. The host opens the world to LAN in the game, then chooses **Play with a friend → I am hosting**, picks the game and sends the code.
2. The friend chooses **I am joining a friend**, pastes the code and joins the address Mirrors shows.
3. The lobby lists everyone. The host can kick, ban and promote. A ban lasts until the bridge closes.

**Only one of you has the game?** With the Remote Play plugin choose **Remote Play · I have the game**, pick it and send the code. Your friend joins the same way and the game opens in a window.

Everyone needs Mirrors 1.6.1 or newer, for Remote Play 1.8.0. If the router has no UPnP or your provider shares one address between customers, it works only on the same network or a shared VPN. [Details](docs/friends.md)

## Good to know

- A prefix alone does not protect your files, the [sandbox](docs/english.md#sandbox) does. It is not a virtual machine: malware that uses a flaw in the Linux kernel or graphics driver can still get out.
- Game, hardware and anti-cheat compatibility depends on Proton.
- PS4 emulation is experimental. There is no PS5 support and no Windows release.
- Mirrors does not include games, BIOS files, firmware or keys.

Having trouble? See [recovery and logs](docs/english.md#recovery) or [open an issue](https://github.com/Niyaziutku/Mirrors/issues). Remove private paths from logs before posting them.

[MIT license](LICENSE) · [Sound credits](themes/Drift/CREDITS.md)
