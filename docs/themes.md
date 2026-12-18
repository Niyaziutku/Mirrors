# Theme format 1 · Tema biçimi 1

Copy a whole folder such as `~/.Mirrors/themes/Drift` to `~/.Mirrors/themes/MyTheme`. Edit its [manifest.json](../themes/Drift/manifest.json). Leave fullscreen and re-enter with F11, press F2, choose a theme with Left/Right, then Apply and return. Esc cancels the preview. Reset theme chooses a silent built-in fallback.

Kendi teman için `~/.Mirrors/themes/Drift` klasörünü aynı yerde yeni bir adla kopyala. `manifest.json` içindeki alanları düzenle. Tam ekranı yeniden aç, F2 ile önizle, **Uygula ve dön** ile kaydet. Esc değişiklikleri iptal eder. Varsayılan tema sessizdir.

| Field / Alan | Value / Değer |
| --- | --- |
| version | 1 |
| name, icon | Display name up to 30 characters, short Unicode symbol / Görünen ad ve kısa simge |
| layout | rail (yatay) or grid (ızgara) |
| background, horizon | Two gradient colors as #RRGGBB / İki renkli arka plan |
| text, card, accent | #RRGGBB for text, card base and focus / Yazı, kart ve vurgu |
| radius | 0–40 |
| move, accept, back | Optional local .wav filenames / İsteğe bağlı yerel ses dosyaları |

Use ASCII letters, digits, underscores or hyphens in folder and file stems. Put WAVs beside the manifest. Maximum size is 192 KiB per sound and 8 KiB for the manifest. Use little-endian 22050 Hz mono PCM16 WAV with a standard 16-byte fmt chunk. Unplayable audio stays silent. No script fields, URLs, symlinks, shared hardlinks or path components. Keep readable color contrast.

Hazır paketlerde kullanılan seslerin [kaynakları ve CC BY 3.0 lisansı](../themes/Drift/CREDITS.md) her pakette bulunur. Keep attribution when sharing these sounds.

**Mods → Local package** previews a directory. **Install and apply** stages only validated manifest and WAV data in ~/.Mirrors/themes and activates the package atomically. Invalid packages leave the active theme in place. **Restore default** goes back to the built-in appearance.

**Mods → Yerel paket** ile klasörü önizle. **Kur ve Uygula** yalnız doğrulanan manifest ve WAV verilerini ~/.Mirrors/themes içine atomik olarak kurar. Geçersiz pakette önceki tema korunur. **Varsayılana dön** yerleşik görünüme döner.
