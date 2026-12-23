# Mirrors

**[Türkçe](README.tr.md)** · [Linux release v1.5.2](https://github.com/Niyaziutku/Mirrors/releases/tag/v1.5.2) · [Install or update](#quick-start) · [Guide](docs/english.md) · [Changes](CHANGELOG.md)

Run trusted Windows games on **CachyOS x86-64 and KDE Plasma 6** with Proton. Open an EXE to give it a private Windows environment, or share one with a mod manager. Steam is optional for local EXEs.

![Mirrors on Linux with a game and mod manager under the expanded Outpost prefix](docs/library-en.png)

**v1.5.2** · [Download the Linux build](https://github.com/Niyaziutku/Mirrors/releases/download/v1.5.2/Mirrors-1.5.2-CachyOS-x86_64.tar.gz). Install the [dependencies](docs/english.md#install-from-source), verify and extract the archive. For a fresh installation run `bash install.sh --no-default ./bin/mirrors` in the extracted folder.

## Quick start

Install the [CachyOS dependencies](docs/english.md#install-from-source). For **a new installation of main**, run

```bash
git clone --branch main https://github.com/Niyaziutku/Mirrors.git
cd Mirrors
bash install.sh --no-default
~/.Mirrors/bin/mirrors
```

**Already installed?** Close Mirrors and games. In your main checkout run the commands below. For a first update from v1.0.0, use just the clone and cd lines above first.

```bash
git pull --ff-only origin main
python3 -I update.py
```

This builds locally, backs up the old bin directory and library under `~/.Mirrors/backup-*` and leaves prefixes, runners and file associations in place. Keep a separate backup of saves. [Release installation and recovery](docs/english.md#recovery)

## Play

1. Open an EXE with Mirrors or drop it into the library. Expand a prefix and press **Play**. Drop a cartridge onto another header to share that prefix.
2. Choose **Prefix settings → Launch options**. An EXE override takes priority. Use **Settings → Proton** for runner downloads. Stop closes Mirrors sessions in the selected prefix.
3. Press **F11** for fullscreen. Use **Mods** for themes, **Sources** for Steam, GOG and Epic, and **Emulators** for [local games](docs/linux-systems.md).

Right-click a prefix header → **Hide prefix**. Find its games under **Hidden** in the sidebar and choose **Show in library** to bring them back. Use **Trash → Empty trash** to clear it with one confirmation. For a missing folder, **Remove entry** only clears the library record.

Mirrors follows your desktop language. Override it under **Settings → General → Language** with English, Turkish, Japanese or Russian.

Choose **Plugins → Diyalog → Download / Update** to get Diyalog 1.4. Right-click a local EXE → **Settings → Translation → Translate game**. Set exact offline translations in **Game phrase list** or opt in to Google Cloud Translation, DeepL or Crow. The translated copy gets its own card in the same prefix. [Providers, saves, undo and engine support](docs/english.md#translation)

**Play with a friend** uses one private invitation and host approval. It supports direct addressing for Minecraft Java and an experimental Luanti profile on reachable private networks. See the [support matrix and setup](docs/friends.md).

Use the [troubleshooting guide](docs/english.md#recovery) for launch failures. A prefix provides no security sandbox. Hardware, games and anti-cheat compatibility vary. PS4 is experimental. PS5 and native Windows releases are unavailable.

[MIT](LICENSE) · [Sound credits](themes/Drift/CREDITS.md)
