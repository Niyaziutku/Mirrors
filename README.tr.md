# Mirrors

**[English](README.md)** · [Linux sürümü v1.5.2](https://github.com/Niyaziutku/Mirrors/releases/tag/v1.5.2) · [Kurulum ve güncelleme](#kurulum) · [Kılavuz](docs/guide.tr.md) · [Değişiklikler](CHANGELOG.md)

**CachyOS x86-64 ve KDE Plasma 6** üzerinde güvendiğin Windows oyunlarını Proton ile çalıştır. Her EXE için ayrı bir Windows ortamı açabilir veya oyunu ve mod yöneticisini aynı ortamda çalıştırabilirsin. Yerel EXE için Steam gerekmez.

![Linux üzerinde Outpost prefixini paylaşan oyun ve mod yöneticisi](docs/library.png)

**v1.5.2** · [Hazır Linux paketini indir](https://github.com/Niyaziutku/Mirrors/releases/download/v1.5.2/Mirrors-1.5.2-CachyOS-x86_64.tar.gz). [Gereksinimleri](docs/guide.tr.md#gereksinimler) kur, arşivi doğrula ve aç. İlk kurulum için açılan klasörde `bash install.sh --no-default ./bin/mirrors` çalıştır.

## Kurulum

[CachyOS bağımlılıklarını](docs/guide.tr.md#gereksinimler) kur. **main dalından ilk kurulum** için

```bash
git clone --branch main https://github.com/Niyaziutku/Mirrors.git
cd Mirrors
bash install.sh --no-default
~/.Mirrors/bin/mirrors
```

**Zaten kuruluysa** Mirrors’ı ve oyunları kapat. main kaynak dizininde aşağıdaki komutları çalıştır. İlk kez v1.0.0’dan güncelliyorsan önce yukarıdan sadece clone ve cd satırlarını kullan.

```bash
git pull --ff-only origin main
python3 -I update.py
```

Komut yerelde derler, önceki bin dizinini ve kütüphaneyi `~/.Mirrors/backup-*` altına yedekler. Prefixler, Proton sürümleri ve dosya ilişkilendirmeleri korunur. Oyun kayıtlarını ayrıca yedekle. [Sürüm kurulumu ve geri dönüş](docs/guide.tr.md#kurtarma)

## Kullanım

1. EXE’yi Mirrors ile aç veya kütüphaneye bırak. Prefixi açıp **Oyna** düğmesine bas. Ortak prefix için kartuşu diğer başlığa bırak.
2. **Prefix ayarları → Başlatma seçenekleri** altında varsayılanları belirle. EXE’ye özel ayarlar önceliklidir. **Ayarlar → Proton** ile sürüm indir. Durdur, seçili prefixteki Mirrors oturumlarını kapatır.
3. **F11** ile tam ekrana geç. **Mods** ile tema seç. **Kaynaklar** Steam, GOG ve Epic’e, **Emülatörler** ise [yerel oyunlara](docs/linux-systems.md) erişir.

Prefix başlığına sağ tıkla → **Prefixi gizle**. İçindeki oyunlar sol menüdeki **Gizli** sekmesinde kalır. Geri almak için **Kütüphanede göster** seç. Çöp’e sağ tıklayıp **Çöpü boşalt** ile hepsini tek onayda silebilirsin. **Klasör yok** satırında **Kaydı kaldır** yalnızca listeyi temizler.

Mirrors sistem dilini izler. **Ayarlar → Genel → Dil** bölümünden Türkçe, İngilizce, Japonca veya Rusça seçebilirsin.

**Eklentiler → Diyalog → İndir / Güncelle** ile Diyalog 1.4'ü al. Yerel EXE kartına sağ tıkla → **Ayarlar → Çeviri → Oyunu çevir**. Çevrimdışı modda **Oyun sözlüğü** ile replikleri düzelt veya onay vererek Google Cloud Translation, DeepL ya da Crow kullan. Çevrilen kopya aynı prefixte ayrı kart olur. [Sağlayıcılar, kayıtlar, geri alma ve oyun motorları](docs/guide.tr.md#çeviri)

**Arkadaşla Oyna** ile aynı özel ağda Minecraft Java veya deneysel Luanti profilini seç. Tek davet gönder ve sayıları karşılaştırarak katılımı onayla. [Oyun desteği ve kurulum](docs/friends.md#türkçe)

Başlatma sorunları için [kılavuza bak](docs/guide.tr.md#kurtarma). Prefix güvenlik yalıtımı sağlamaz. Donanım, oyun ve hile koruması uyumluluğu değişir. PS4 deneyseldir. PS5 desteği ve yerel Windows sürümü yoktur.

[MIT](LICENSE) · [Ses kaynakları](themes/Drift/CREDITS.md)
