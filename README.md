<div align="center">
  <img src="mirrors.svg" width="72" alt="">
  <h1>Mirrors</h1>
  <p>Windows oyunlarını ve uygulamalarını Linux’ta kendi Proton ortamlarında çalıştır.</p>
  <p><strong>CachyOS · KDE Plasma 6 · x86-64</strong></p>
  <p><a href="https://github.com/Niyaziutku/Mirrors/releases/latest">Son sürüm</a> · <a href="#kurulum">Kurulum</a> · <a href="docs/guide.tr.md">Kullanıcı kılavuzu</a> · <a href="docs/english.md">English</a> · <a href="LICENSE">MIT</a></p>
</div>

Dolphin’de bir `.exe` dosyasına çift tıkla. Mirrors ilk açılışta o dosya için ayrı bir **prefix** oluşturur. Bu, uygulamanın sanal C: sürücüsünü ve Windows kayıt defterini tutan klasördür. Aynı dosyayı tekrar açtığında aynı ortama dönersin. Steam istemcisini açman gerekmez.

![Örnek Mirrors kütüphanesi. Outpost ve Mod aynı kartı paylaşıyor.](docs/library.png)

*Örnek kütüphanede altı uygulama beş prefix kullanıyor. Outpost ve Mod aynı kartta.*

## main dalındaki yenilikler
- [17 sistem için Linux adaptörleri](docs/linux-systems.md) ve kumanda profilleri. PS4 bağlantısı deneysel. PS5 desteği yok.

[Değişiklikler](CHANGELOG.md) · [Başlatma kılavuzu](docs/guide.tr.md#başlatma-seçenekleri-main) · [Tema hazırlama](docs/themes.md)

- **Başlatma seçenekleri** ile her EXE için argüman, çalışma dizini, ortam değişkenleri ve Proton seçeneklerini kaydet. Dört hazır şablonu kullanabilir veya kendi şablonunu oluşturabilirsin. Şablonlar bağımlılık kurmaz.
- **F11** ile tam ekran kütüphaneye gir. **F2** ile Drift ve Pop temalarını önizle, sesi ve açılış modunu ayarla.
- **Kaynaklar** yerel Steam, Heroic GOG ve Epic oyunlarını listeler ve başlatmayı istemciye devreder. Hesap eşitlemesi yoktur.
- **Kaynaklar → Emülatörler** yerel mGBA ve uyumlu Ryujinx sürümlerine oyun yolu iletir. Gerçek oyun doğrulaması henüz yok.
- **Kaynaklar → Tuşlar** tam ekran için kart ve kumanda modeline göre tuş ataması, çubuk seçimi ve ölü bölge ayarı sunar.
- [Windows x64 önizlemesi](docs/windows.md) ayrı bir hedefte yerel EXE ve istemci başlatmayı kapsar. Çapraz derlenen EXE izole Wine açılış testini geçti. Gerçek Windows doğrulaması bekliyor.

Bu özellikler v1.0.0 paketinde yok. Geliştirme sürümü için aşağıdaki kaynak kurulumunda `--branch v1.0.0` yerine `--branch main` kullan. Mevcut kütüphaneyi eski sürümle açmadan önce yedekle. Eski sürüm yeni alanları kaydetmez.

## Kurulum

**v1.0.0** için hedef sistem güncel CachyOS x86-64, KDE Plasma 6 ve çalışan bir systemd kullanıcı oturumudur. CachyOS ve multilib depoları etkin olmalı. Kartına uygun Vulkan sürücülerini ve 32 bit oyunlar için bunların 32 bit karşılıklarını kur. Proton, UMU çalışma ortamı ve prefixler için birkaç GB boş alan ayır.

> [!IMPORTANT]
> Kurucuyu normal kullanıcı olarak çalıştır. Varsayılan kurulum, EXE dosyalarını Mirrors ile açacak şekilde ayarlar. Mevcut tercihini korumak için `bash install.sh --no-default` kullan. Kurucu mevcut `~/.Mirrors` dizinini veya `mirrors.desktop` kaydını görürse durur. Zaten kuruluysa **KDE menüsü → Mirrors** üzerinden açabilirsin.

### CachyOS’ta kaynaktan kur

İlk komut sistemi de günceller. Onaylamadan önce pacman’in işlem özetini incele.

```bash
sudo pacman -Syu --needed base-devel git cmake ninja qt6-base qt6-svg qt6-wayland \
  kglobalaccel kglobalacceld kservice sdl3 python umu-launcher proton-cachyos-slr \
  libarchive rsync desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
git clone --depth 1 --branch v1.0.0 https://github.com/Niyaziutku/Mirrors.git
cd Mirrors
bash install.sh
~/.Mirrors/bin/mirrors
```

### Hazır paketten kur

Aynı bağımlılıkları kur. Bu yöntem için `base-devel`, `git`, `cmake` ve `ninja` atlanabilir. Aşağıdaki komutları boş bir indirme dizininde çalıştır.

```bash
(
  set -e
  url=https://github.com/Niyaziutku/Mirrors/releases/download/v1.0.0
  pkg=Mirrors-1.0.0-CachyOS-x86_64
  curl -fLO "$url/$pkg.tar.gz"
  curl -fLO "$url/SHA256SUMS"
  sha256sum --check --ignore-missing SHA256SUMS
  tar -xzf "$pkg.tar.gz"
  cd "$pkg"
  bash install.sh ./bin/mirrors
)
```

Burada da EXE tercihini korumak için son satırda `bash install.sh --no-default ./bin/mirrors` kullanabilirsin. Arşivde kaynak kodu ve derlenmiş Mirrors bulunur. Kurucu yerel CachyOS Proton’u kopyalar. UMU ilk açılışta eksik çalışma ortamını indirebilir.

## İlk oyunu ekle

1. **Taşınabilir oyun** için EXE’yi pencereye sürükle. **Ekle** de dosyayı çalıştırmadan kaydeder. Oynamak için kartın üçgenine tıkla.
2. **Kurulum dosyası** için `setup.exe` dosyasını Mirrors ile aç. Oyunu prefixin C: sürücüsüne kur. Kurulum bitince çıkan listeden oyun dosyasını seç. Görünmezse karttaki **+ EXE** ile ekle.
3. **Mod yöneticisi** gibi aynı ortama ihtiyaç duyan bir uygulamanın kartını oyunun üzerine bırak. İki uygulamayı sırayla veya birlikte başlatabilirsin. **Durdur** o karttaki tüm açık uygulamaları durdurur.

## Bu sürümde neler var?

| Özellik | Nasıl çalışıyor? |
| --- | --- |
| Kütüphane | Kartlar, arama, sıralama, son oynama ve yaklaşık oyun süresi. Aynı adlı farklı dosya yolları ayrı tutulur. |
| Prefix yönetimi | Boş prefix, sürükleyerek taşıma, paylaşılan kartlar, Winecfg ve prefix başına Proton seçimi. |
| Kaldırma | Kütüphane kaydı, oyun dosyaları ve prefix için ayrı seçenekler. Kullanılmayan prefixler Çöp’ten geri alınabilir. |
| Masaüstü | Türkçe ve İngilizce arayüz, beş vurgu rengi, tepsi simgesi ve oyun kısayolları. Mirrors çalışırken **Meta+Alt+M** pencereyi açıp gizler. |
| Kumanda | SDL 3 ile yön tuşları veya sol çubuk, A ile başlatma, B ile geri dönüş, X ile grup içinde geçiş ve Start ile ayarlar. |
| Kapaklar | Yerel görsel seçimi veya isteğe bağlı Steam mağazası araması. Otomatik arama kapalı gelir. Açarsan oyun adı mağazaya gönderilir. |

## Hangi Proton sürümleri kullanılabilir?

**Ayarlar → Proton → Listeyi yenile** ile kataloğu aç. Bir sürümü indirip varsayılan olarak kaydettiğinde seçim yeni prefixlere uygulanır. Mevcut oyunlar için karttan **Prefix ayarları**’nı aç.

| Sürüm | Kaynak |
| --- | --- |
| CachyOS Proton SLR | Kurucu sistemdeki sürümü kopyalar. Katalog pacman paket bilgilerini kullanır. |
| Valve Stable, Hotfix, Experimental ve kurulu eski sürümler | Yerel Steam kütüphanesinde bulunan uygun sürümleri kopyalar. Valve Proton 9.0 için de yerel kurulum gerekir. |
| Valve Experimental çevrimiçi | SteamCMD aracılığıyla anonim indirme. `bubblewrap` ve SteamCMD’nin 32 bit bağımlılıkları gerekir. |
| GE-Proton ve UMU-Proton | GitHub sürümlerinden doğrulama özeti bulunan paketleri listeler. UMU-Proton 9.0-4e bir topluluk derlemesidir. |

<details>
<summary>Proton kataloğunun ekran görüntüsü</summary>

![Proton ayarları ve sürüm seçimi](docs/proton.png)

</details>

## Sınırlar ve veri güvenliği

- **Yalnızca güvendiğin EXE’leri aç.** Prefix bir güvenlik sınırı sağlamaz. Çalışan uygulamalar kullanıcı dosyalarına erişebilir.
- Taşıma, dışarıdaki EXE’yi yerinde tutar. Prefix içindeki uygun uygulama klasörünü taşıyabilir. Kayıt defterlerini, farklı klasörlerdeki kayıtları veya kurulu bileşenleri otomatik birleştirmez.
- Dosya kaldırmada gösterilen yolu kontrol et. **Prefixi kalıcı silmek oyun kayıtlarını da silebilir.** Bulut yedekleme yok. Sürüm değiştirmeden veya silmeden önce yedek al.
- Süreye açılış ve başlatıcı ekranları dahil olabilir. Her oyunun, DRM sisteminin veya çevrimiçi hile korumasının çalışacağı garanti edilmez.
- Bu ilk sürümde yerinde otomatik Mirrors güncellemesi, Flatpak, AppImage ve AUR paketi yok. Oyun kumandası kodu mevcut. Fiziksel kumanda ve ticari oyunlarla geniş uyumluluk testi yapılmadı.

## Diğer Linux dağıtımları ve geliştirme

| Katman | Gereksinimler |
| --- | --- |
| Derleme | C++20 derleyicisi, CMake 3.22+, Ninja, Qt 6 Widgets/Network/SVG, KDE Frameworks 6 GlobalAccel ve SDL 3 geliştirme dosyaları |
| Çalışma | Qt 6, KF6 GlobalAccel, SDL 3, Python 3.11+, UMU Launcher, systemd kullanıcı oturumu, uygun grafik sürücüleri |
| Kurulum ve masaüstü | Bash, GNU coreutils, awk, sed, rsync, libarchive (`bsdtar`), desktop-file-utils, xdg-utils, KService (`kbuildsycoca6`), Plasma kısayol servisi |
| İsteğe bağlı | Çevrimiçi Experimental için bubblewrap, katalog ve kapaklar için internet |

Kurucu `/usr/share/steam/compatibilitytools.d/proton-cachyos-slr` yolunu bekler. Uygulama `/usr/bin/umu-run`, `/usr/bin/python3` ve systemd araçlarını çağırır. Standart Arch ve diğer dağıtımlarda paket adları, yollar ve Proton kaynağı uyarlama gerektirebilir. Hazır paket CachyOS’ta derlendi.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
bash tests/smoke.sh
```

Testler geçici dizinlerde örnek kayıtlar, sahte istemciler, sanal SDL kumandası ve sanal ses aygıtı kullanır. Gerçek oyun başlatmaz. main dalındaki başlatma seçenekleri için `systemd-run --expand-environment=no` destekleyen bir systemd sürümü gerekir. Normal kullanım için kurucuyu kullan. Uygulama veri kökünü kendi `bin/` klasörünün üst dizininden belirler.

## Dosyalar ve sorun giderme

- `~/.Mirrors/library.json` oyunları, ayarları ve süreleri tutar. `prefixes/` Windows ortamlarını, `runners/` Proton kopyalarını, `data/umu/` çalışma ortamlarını ve `art/` kapakları içerir.
- Bir oyun açılmıyorsa `~/.Mirrors/logs/` altındaki son günlüğü kontrol et. Paylaşmadan önce kullanıcı adını ve kişisel yolları ayıkla.
- Çift tıklama başka bir uygulamayı açıyorsa Dolphin’de **Birlikte Aç → Mirrors** seç. Eski tercihin `~/.Mirrors/config/previous-mime.txt` dosyasına kaydedilir. İstersen KDE dosya ilişkilendirmelerinden geri seçebilirsin.
- Mirrors, sistemdeki Proton kaynaklarını kopyalar. Steam, Lutris, Bottles ve `~/.wine` dizinlerini yönetmez. KDE menü girdisi ve kısayollar masaüstünün standart konumlarında tutulur.

[Detaylı kullanım kılavuzu](docs/guide.tr.md) · [Hata bildir](https://github.com/Niyaziutku/Mirrors/issues)

## Lisans

Temalardaki [sesler CC BY 3.0](themes/Drift/CREDITS.md) kapsamındadır. Mirrors kaynak kodu ve beraberindeki belgeler [MIT lisansı](LICENSE) ile yayımlanır. Lisans ve telif bildirimini koruyarak kullanabilir, değiştirebilir ve dağıtabilirsin. Proton, UMU, SteamCMD, Qt, KDE ve SDL kendi lisanslarına tabidir. Üçüncü taraf oyunlar ve Proton dağıtımları bu arşive dahil değildir.
