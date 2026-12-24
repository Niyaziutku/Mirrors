# Mirrors

Linux için Proton oyun başlatıcısı. Bir Windows EXE’si aç, Mirrors ona ayrı bir Proton ortamı kursun, kütüphanene eklesin ve tek tıkla başlatsın. Yerel oyunlar için Steam gerekmez.

**[English](README.md)** · [Kurulum](#kurulum) · [Kılavuz](docs/guide.tr.md) · [Değişiklikler](CHANGELOG.md) · [Son sürüm](https://github.com/Niyaziutku/Mirrors/releases/latest)

![Outpost prefixini paylaşan oyun ve mod yöneticisiyle Mirrors kütüphanesi](docs/library.png)

## Neler yapar

- **Uğraşsız Proton.** GE-Proton, UMU-Proton, CachyOS ve Valve Experimental sürümlerini Ayarlar’dan indir, her oyun için ayrı sürüm seç. Eski sürümler korunur.
- **Oyun başına ayrı veya ortak prefix.** Bir kartı başka bir prefixe bırakarak oyunu mod yöneticisi ve araçlarıyla birlikte çalıştır.
- **Tek kütüphane.** Yerel EXE’ler ile kurulu Steam, GOG ve Epic oyunların bir arada. Son ikisi Heroic üzerinden gelir.
- **Emülatörler.** NES’ten Switch’e 17 sistemin oyun klasörleri, kurulu emülatörünle açılır. [Desteklenen sistemler](docs/linux-systems.md)
- **Tam ekran modu.** Klavye veya kumandayla gezinme, temalar ve sesler.
- **Oyun çevirisi.** İsteğe bağlı [Diyalog eklentisiyle](#oyun-çevirisi) çevrimdışı ya da çevrim içi.
- **Arkadaşla Oyna.** Özel ağ üzerinden Minecraft Java ve deneysel Luanti desteği. [Nasıl çalışır](docs/friends.md#türkçe)

Arayüz Türkçe, İngilizce, Japonca ve Rusça kullanılabilir.

![Drift temasıyla tam ekran kütüphane](docs/fullscreen.png)

## Kurulum

Mirrors **CachyOS x86-64 ve KDE Plasma 6** için hazırlanır. Ekran kartının Vulkan sürücüleri ve birkaç GB boş alan da gerekir.

**1. Gerekli paketleri kur.** Bu komut sistemini de günceller.

```bash
sudo pacman -Syu --needed qt6-base qt6-svg qt6-wayland kglobalaccel kglobalacceld \
  kservice sdl3 python umu-launcher proton-cachyos-slr libarchive rsync \
  desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
```

**2. Mirrors’ı kur.**

```bash
curl -fL https://github.com/Niyaziutku/Mirrors/releases/download/v1.5.3/Mirrors-1.5.3-CachyOS-x86_64.tar.gz | tar xz && bash Mirrors-1.5.3-CachyOS-x86_64/install.sh --no-default
```

Uygulama menüsünden Mirrors’ı aç veya `~/.Mirrors/bin/mirrors` çalıştır. EXE’lere çift tıklayınca Mirrors açılsın istersen `--no-default` kısmını çıkar.

### Güncelleme

Mirrors’ı ve oyunları kapat, son sürümün 2. adımdaki komutunu çalıştır. Program yenilenir, kütüphanen, prefixlerin, Proton sürümlerin ve ayarların korunur. Önceki program ve kütüphane `~/.Mirrors/backup-*` altına yedeklenir. Oyun kayıtları bu yedeğe dahil değildir.

<details>
<summary>İndirmeyi doğrula veya kaynaktan derle</summary>

Doğrulamak için arşivi ve `SHA256SUMS` dosyasını [sürüm sayfasından](https://github.com/Niyaziutku/Mirrors/releases/latest) aynı klasöre indirip çalıştır.

```bash
sha256sum -c --ignore-missing SHA256SUMS
```

Derlemek için ayrıca `base-devel git cmake ninja` paketlerini kur.

```bash
git clone https://github.com/Niyaziutku/Mirrors.git
cd Mirrors
bash install.sh --no-default
```

Sonraki güncellemelerde aynı klasörde `git pull` ve `bash install.sh` yeterlidir.
</details>

## İlk oyun

1. EXE’yi pencereye bırak veya Dolphin’de sağ tıklayıp Mirrors ile aç.
2. Prefixi seç ve **Oyna**’ya bas. Kurulum dosyasıysa oyunu C: sürücüsüne kur, Mirrors listelediğinde kurulan oyunu seç.
3. Oyun sorun çıkarırsa **Prefix ayarları** altında başka bir Proton sürümünü veya **Başlatma seçenekleri** içindeki bir şablonu dene.

**F11** tam ekranı açar. **Meta+Alt+M** kütüphaneyi gösterir veya gizler. Bir prefixi gizlemek için sağ tıkla.

![Sürüm kataloğuyla Proton ayarları](docs/proton.png)

## Oyun çevirisi

**Eklentiler → Diyalog → İndir** yolunu izle. İlk indirme yaklaşık 932 MB’tır ve İngilizce, Türkçe, Japonca, Rusça çevrimdışı modelleri içerir.

Sonra yerel bir oyuna sağ tıklayıp **Ayarlar → Çeviri → Oyunu çevir** seç. Mirrors oyunun bir kopyasını çevirir, asıl oyun dosyalarına dokunmaz. Kopya ayrı bir kart olur ve geri alınabilir. Asıl oyunla aynı prefixi kullandığı için önce kayıtlarını yedekle.

Diyalog; Unity, Ren’Py, RPG Maker MV/MZ ve Godot oyunlarındaki desteklenen metinleri okur. Şifreli oyunlar çevrilmez, sonuç oyuna göre değişir. İstersen onay vererek Google Cloud Translation, DeepL veya Crow kullanabilirsin. [Biçimler, hizmetler ve oyun sözlüğü](docs/guide.tr.md#çeviri)

## Bilmekte fayda var

- Prefix bir güvenlik yalıtımı değildir. Yalnızca güvendiğin programları çalıştır.
- Oyun, donanım ve hile koruması uyumluluğu Proton’a bağlıdır.
- PS4 emülasyonu deneyseldir. PS5 desteği ve Windows sürümü yoktur.
- Mirrors oyun, BIOS, firmware veya anahtar içermez.

Sorun mu var? [Kurtarma ve günlükler](docs/guide.tr.md#kurtarma) bölümüne bak veya [kayıt aç](https://github.com/Niyaziutku/Mirrors/issues). Günlükleri paylaşmadan önce özel dosya yollarını sil.

[MIT lisansı](LICENSE) · [Ses kaynakları](themes/Drift/CREDITS.md)
