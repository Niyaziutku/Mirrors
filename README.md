# Mirrors

A Proton game launcher for Linux. Open a Windows EXE and Mirrors gives it its own Proton environment, keeps it in your library and starts it with one click. Steam is not required for local games.

**[Türkçe](README.tr.md)** · [Install](#install) · [Guide](docs/english.md) · [Changes](CHANGELOG.md) · [Latest release](https://github.com/Niyaziutku/Mirrors/releases/latest)

![Mirrors library with a game and its mod manager sharing the Outpost prefix](docs/library-en.png)

## What it does

- **Proton without the setup.** Download GE-Proton, UMU-Proton, CachyOS or Valve Experimental builds from Settings and choose one per game. Older versions are kept.
- **One prefix per game, or a shared one.** Drop a card onto another prefix to run a game together with its mod manager or tools.
- **One library.** Local EXE files next to your installed Steam, GOG and Epic games. The last two come from Heroic.
- **Emulators.** Folders for 17 systems, from NES to Switch, open in the emulator you have installed. [Supported systems](docs/linux-systems.md)
- **Fullscreen mode** for keyboard or controller, with themes and sounds.
- **Game translation** through the optional [Diyalog plugin](#translate-a-game), offline or with an online service.
- **Play with a friend** over a private network in Minecraft Java, with experimental Luanti support. [How it works](docs/friends.md)

The interface is available in English, Turkish, Japanese and Russian.

![Fullscreen library with the Drift theme](docs/fullscreen.png)

## Install

Mirrors targets **CachyOS x86-64 with KDE Plasma 6**. You also need Vulkan drivers for your GPU and a few GB of free space.

**1. Install the required packages.** This also updates your system.

```bash
sudo pacman -Syu --needed qt6-base qt6-svg qt6-wayland kglobalaccel kglobalacceld \
  kservice sdl3 python umu-launcher proton-cachyos-slr libarchive rsync \
  desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
```

**2. Install Mirrors.**

```bash
curl -fL https://github.com/Niyaziutku/Mirrors/releases/download/v1.5.3/Mirrors-1.5.3-CachyOS-x86_64.tar.gz | tar xz && bash Mirrors-1.5.3-CachyOS-x86_64/install.sh --no-default
```

Open Mirrors from the application menu, or run `~/.Mirrors/bin/mirrors`. Leave out `--no-default` if double-clicking an EXE should open Mirrors.

### Update

Close Mirrors and your games, then run the command from step 2 of the latest release. It replaces the program and keeps your library, prefixes, Proton builds and settings. The previous program and library are saved under `~/.Mirrors/backup-*`. Game saves are not part of that backup.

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

1. Drop an EXE onto the window, or right-click it in Dolphin and open it with Mirrors.
2. Select the prefix and press **Play**. For a setup program, install to C: and pick the installed game when Mirrors lists it.
3. If a game misbehaves, try another Proton build under **Prefix settings**, or a template under **Launch options**.

**F11** opens fullscreen. **Meta+Alt+M** shows or hides the library. Right-click a prefix to hide it.

![Proton settings with the version catalog](docs/proton.png)

## Translate a game

Open **Plugins → Diyalog → Download**. The first download is about 932 MB and includes the offline models for English, Turkish, Japanese and Russian.

Then right-click a local game and choose **Settings → Translation → Translate game**. Mirrors translates a copy and leaves the original game files alone. The copy appears as its own card and can be undone. It shares the prefix with the original, so back up your saves first.

Diyalog reads supported text from Unity, Ren’Py, RPG Maker MV/MZ and Godot games. Encrypted games are excluded and results vary by game. Google Cloud Translation, DeepL and Crow are available as opt-in online services. [Formats, services and phrase lists](docs/english.md#translation)

## Good to know

- A prefix is not a security sandbox. Only run programs you trust.
- Game, hardware and anti-cheat compatibility depends on Proton.
- PS4 emulation is experimental. There is no PS5 support and no Windows release.
- Mirrors does not include games, BIOS files, firmware or keys.

Having trouble? See [recovery and logs](docs/english.md#recovery) or [open an issue](https://github.com/Niyaziutku/Mirrors/issues). Remove private paths from logs before posting them.

[MIT license](LICENSE) · [Sound credits](themes/Drift/CREDITS.md)
