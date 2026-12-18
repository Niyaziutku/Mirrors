# Linux · Yerel oyunlar / Local games

**Kaynaklar → Emülatörler** içinde sistemi, kurulu emülatörü ve klasörü seç. **Tara ve kaydet** ile o sisteme ait listeyi yenile. Kaynaklar’da çift tıkla ya da F11 ile tam ekranda kartı seçip A / Enter kullan. Aynı uzantıyı birden fazla sistem kullanabildiği için her sistemin oyunlarını kendi klasöründe tut. Mirrors sistem seçimini dosya içeriğinden tahmin etmez. Yanlış klasörü seçersen yanlış emülatör açılabilir. Boş veya geçersiz taramada eski liste korunur.

**Sources → Emulators** selects a system, an installed executable and a folder. **Scan and save** replaces only that system’s index. Choose a title in Sources or press Enter on its fullscreen card. Keep separate directories for systems that share extensions. System selection determines the adapter, without inspecting game contents. Empty or invalid scans retain the previous index.

| System | Adapter | Local input |
| --- | --- | --- |
| PS1 | [DuckStation](https://github.com/stenzek/duckstation/wiki/Command-Line-Arguments) · `-batch` | CHD, CUE, PBP |
| PS2 | [PCSX2](https://github.com/PCSX2/pcsx2-net-www/blob/main/docs/advanced/cli.md) · `-batch` | ISO, CHD, CSO |
| PS3 | [RPCS3](https://github.com/RPCS3/rpcs3) | `PS3_GAME/USRDIR/EBOOT.BIN` or `USRDIR/EBOOT.BIN` |
| PS4 · Experimental | [shadPS4 CLI](https://github.com/shadps4-emu/shadPS4/blob/main/src/main.cpp) · `-g` | `eboot.bin` |
| Nintendo DS | [melonDS](https://github.com/melonDS-emu/melonDS) | NDS |
| GameCube | [Dolphin](https://github.com/dolphin-emu/dolphin/blob/master/Source/Core/UICommon/CommandLineParse.cpp) · `-e` | ISO, GCM, RVZ, GCZ |
| Wii | Dolphin · `-e` | ISO, WBFS, RVZ, GCZ |
| GBA | mGBA | GBA |
| Switch | Ryujinx | XCI, NSP |
| NES | RetroArch · nestopia | NES |
| SNES | RetroArch · snes9x | SFC, SMC |
| GB / GBC | RetroArch · gambatte | GB / GBC |
| N64 | RetroArch · mupen64plus_next | N64, V64, Z64 |
| Mega Drive / Master System / Game Gear | RetroArch · genesis_plus_gx | MD, GEN / SMS / GG |

PS3 ve PS4 için oyun klasörünü veya doğrudan üst dizinini seç. Diğer sistemler sadece seçili klasördeki dosyaları tarar. Sembolik bağlantı ve arşivler atlanır. RetroArch için seçilen sisteme ait yerel çekirdek `/usr/lib/libretro/<name>_libretro.so` altında bulunmalı. PS5 için doğrulanmış adaptör yok. Mirrors oyun, BIOS, anahtar, firmware veya emülatör sağlamaz. Testler sahte çalıştırıcılarla yol ve argüman doğrulamasını kapsar. Belirli oyunların veya emülatör sürümlerinin uyumluluğu doğrulanmadı.

For PS3 and PS4, choose the game directory or its immediate parent. Other systems only scan top-level files. Symlinks and archives are skipped. [RetroArch](https://docs.libretro.com/guides/cli-intro/) uses `-L` with a fixed system core at `/usr/lib/libretro/<name>_libretro.so`. No PS5 adapter. No game, BIOS, firmware, keys or emulator is supplied. Tests verify argument delivery with stand-ins, not compatibility with a particular game or emulator version.

## Kumandalar / Controllers

**Kaynaklar → Tuşlar** ekranından bağlı bir SDL modelini ve oyun profilini seç. Kaydettiğin model bağlı olduğunda tercih edilir. Nintendo Switch Pro ve Joy-Con tanındığında varsayılan onay sağdaki A, geri alttaki B’dir. Önceden kaydedilmiş atamalar korunur. **Nintendo A/B** ile elle seçebilirsin. Gezinme hızı yönü basılı tuttuğunda yineleme aralığını değiştirir. Ölü bölge analog çubuğun hareket eşiğidir.

**Sources → Controls** lists SDL-recognized gamepads and supports per-model and per-title bindings. A saved model is preferred when connected. Switch Pro and Joy-Con default to east for confirm and south for back. Saved mappings take precedence. Use Nintendo A/B to apply this arrangement manually. Repeat speed changes held-direction timing. Deadzone controls stick activation.

**Ayarlar → Genel → Wii HIDAPI** isteğe bağlıdır. Değişiklik yeniden başlatmada uygulanır. DolphinBar ile etkinleştirme. Wii hareket, IR ve oyun içi eşlemeyi Dolphin’de ayarla. DualShock, DualSense, Nintendo ve Wii algılama işletim sistemine, eşleştirmeye ve SDL desteğine bağlıdır.

**Settings → General → Wii HIDAPI** is opt-in and requires a restart. Avoid it with DolphinBar. Configure motion, IR and in-game bindings in Dolphin. Detection depends on OS pairing, permissions and SDL. Only virtual controllers were tested.
