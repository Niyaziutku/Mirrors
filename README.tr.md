# Mirrors

Linux için Proton oyun başlatıcısı. Bir Windows EXE’si aç, Mirrors ona ayrı bir Proton ortamı kursun, kütüphanene eklesin ve tek tıkla başlatsın. Yerel oyunlar için Steam gerekmez.

**[English](README.md)** · [Kurulum](#kurulum) · [Kılavuz](docs/guide.tr.md) · [Değişiklikler](CHANGELOG.md) · [Son sürüm](https://github.com/Niyaziutku/Mirrors/releases/latest)

![Outpost prefixini paylaşan oyun ve mod yöneticisiyle Mirrors kütüphanesi](docs/library.png)

## Neler yapar

- **Uğraşsız Proton.** GE-Proton, UMU-Proton, CachyOS ve Valve Experimental sürümlerini Ayarlar’dan indir veya Steam’in kurduklarını kullan, her oyun için ayrı sürüm seç. Eski sürümler korunur.
- **Oyun başına ayrı veya ortak prefix.** Bir kartı başka bir prefixe bırakarak oyunu mod yöneticisi ve araçlarıyla birlikte çalıştır.
- **Klasör ve dosya da olur.** Oyun klasörünü, modu veya kayıt dosyasını prefixin üstüne bırak. Mirrors kopyalar ya da bağlantı kurar, içindeki oyunu bulup ekler. Boş alana bırakılan klasör kendi prefixini alır.
- **Kurulum bitince oyun hazır.** Mirrors kurulumun ne kurduğunu anlar ve aynı prefixe ekler, kurulum penceresi açık kalsa bile.
- **Tek kütüphane.** **Yenile** düğmesi Steam, Heroic (Epic, GOG, Amazon) ve Lutris’teki kurulu oyunları, Steam’e elle eklediklerini ve Wine prefixlerindeki programları bulur. Kapaklar kendiliğinden gelir, Linux sürümlerinin yanında penguen çıkar.
- **Steam prefixleri de burada.** Kendi prefixlerin gibi listelenir. Oyunu bir prefixin üstüne bırak veya başka bir Proton seç, Mirrors’tan öyle açılsın. Steam ayarların hiç değişmez. [Nasıl çalışır](docs/guide.tr.md#steam-prefixleri)
- **Sandbox** eklentisi. Güvenmediğin EXE’leri ayrı bir Windows masaüstüne at, birlikte çalıştır, işin bitince hepsini yok et. Dosyalarını göremezler. [Neyi durdurur, neyi durdurmaz](docs/guide.tr.md#sandbox)
- **Emülatörler.** NES’ten Switch’e 17 sistemin oyun klasörleri, kurulu emülatörünle açılır. [Desteklenen sistemler](docs/linux-systems.md)
- **Tam ekran modu.** Klavye veya kumandayla gezinme, temalar ve sesler.
- **Oyun çevirisi.** İsteğe bağlı [Diyalog eklentisiyle](#oyun-çevirisi). İki dili seç, Çevir’e bas.
- **Arkadaşla Oyna.** Doğrudan köprü. Takma adını ve resmini seç, tek kod gönder, lobiyi yönet: at, banla, admin yap. Sunucu ve hesap yok. [Nasıl çalışır](docs/friends.md#türkçe)
- **Remote Play** eklentisi. Oyun birinizde olsun yeter. Diğeriniz görüntüsünü ve sesini alır, koluyla oynar. [Nasıl çalışır](docs/friends.md#remote-play-1)

Arayüz Türkçe, İngilizce, Japonca ve Rusça kullanılabilir.

![Aynı prefixi kullanan iki Steam oyunu](docs/steam-prefix.png)

![Drift temasıyla tam ekran kütüphane](docs/fullscreen.png)

## Kurulum

Mirrors **CachyOS x86-64 ve KDE Plasma 6** için hazırlanır. Ekran kartının Vulkan sürücüleri ve birkaç GB boş alan da gerekir.

Tek komut yeter. Eksik paketleri gösterir ve kurmadan önce sorar.

```bash
curl -fL https://github.com/Niyaziutku/Mirrors/releases/download/v1.8.1/Mirrors-1.8.1-CachyOS-x86_64.tar.gz | tar xz && bash Mirrors-1.8.1-CachyOS-x86_64/install.sh --no-default
```

Uygulama menüsünden Mirrors’ı aç veya `~/.Mirrors/bin/mirrors` çalıştır. EXE’lere çift tıklayınca Mirrors açılsın istersen `--no-default` kısmını çıkar.

### Eklentiler

Mirrors tek başına düz bir Proton başlatıcısıdır. Gerisi sol menüdeki **Eklentiler** bölümünden gelir ve paket kurmadan önce sorar.

| Eklenti | Ne ekler | Paketler |
|---|---|---|
| **Sandbox** | Güvenmediğin EXE’leri açmak | gamescope |
| **Remote Play** | Arkadaşınla tek oyunu birlikte oynamak | gamescope, GStreamer, steam-devices |
| **Diyalog** | Oyun çevirisi | Crow Translate, 27 MB indirme |

![Sandbox ve Remote Play kurulu Eklentiler penceresi](docs/plugins.png)

### Güncelleme

Mirrors’ı ve oyunları kapat, son sürümün kurulum komutunu çalıştır. Program yenilenir, kütüphanen, prefixlerin, Proton sürümlerin ve ayarların korunur. Önceki program ve kütüphane `~/.Mirrors/backup-*` altına yedeklenir. Oyun kayıtları bu yedeğe dahil değildir.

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

1. EXE’yi veya oyun klasörünü pencereye bırak veya Dolphin’de sağ tıklayıp Mirrors ile aç.
2. Prefixi seç ve **Oyna**’ya bas. Kurulum dosyasıysa kurulumu bitir, kurulan oyun aynı prefixte belirir. Mirrors hangi program olduğundan emin değilse sorar.
3. Oyun sorun çıkarırsa **Prefix ayarları** altında başka bir Proton sürümünü veya **Başlatma seçenekleri** içindeki bir şablonu dene.

**F11** tam ekranı açar. **Meta+Alt+M** kütüphaneyi gösterir veya gizler. Bir prefixi gizlemek için sağ tıkla.

![Sürüm kataloğuyla Proton ayarları](docs/proton.png)

## Oyun çevirisi

Yerel bir oyuna sağ tıklayıp **Oyunu çevir** seç. İki dili belirle ve **Çevir**’e bas.

![Dil ve motor seçimiyle çeviri penceresi](docs/translate.png)

Mirrors ilk seferde Diyalog’u (27 MB) indirir, [Crow Translate](https://apps.kde.org/crowtranslate/) yoksa onu da kurar. Bu paket için sistem parolanı sorar. Ayrıca indirilecek dil paketi veya model yoktur.

- **14 dil:** Türkçe, İngilizce, Almanca, Fransızca, İspanyolca, İtalyanca, Portekizce, Felemenkçe, Lehçe, Rusça, Ukraynaca, Japonca, Korece ve Çince.
- **Motorlar:** Bing, Google, Yandex ve Reverso hesap istemez. DeepL için kendi API anahtarın gerekir.
- **Oyunun olduğu gibi kalır.** Mirrors ayrı bir kartla bir kopyayı çevirir. Duraklatabilir, sürdürebilir ve geri alabilirsin.

Çeviri internet ister. Oyun metni herkese açık Mozhi sunucularına ve seçtiğin motora gider. Kopya asıl oyunla aynı prefixi kullandığı için önce kayıtlarını yedekle. Diyalog; Unity, Ren’Py, RPG Maker MV/MZ ve Godot oyunlarındaki desteklenen metinleri okur. Şifreli oyunlar çevrilmez, sonuç oyuna göre değişir. [Biçimler, motorlar ve oyun sözlüğü](docs/guide.tr.md#çeviri)

## Arkadaşla Oyna

![Oyunu açan, admin ve misafirle lobi](docs/lobby.png)

1. Oyunu açan kişi oyunda dünyasını ağa açar. Sonra **Arkadaşla Oyna → Oyunu ben açıyorum** seçer, oyunu listeden işaretler ve kodu gönderir.
2. Arkadaşı **Arkadaşıma katılıyorum** seçer, kodu yapıştırır ve Mirrors’ın gösterdiği adrese oyundan girer.
3. Lobide herkes görünür. Oyunu açan istediğini atar, banlar veya admin yapar. Ban, köprü kapanana kadar sürer.

**Oyun yalnızca birinizde mi var?** Remote Play eklentisiyle **Remote Play · Oyun bende** seç, oyunu işaretle ve kodu gönder. Arkadaşın aynı yoldan katılır, oyun onda ayrı bir pencerede açılır.

Herkeste Mirrors 1.6.1 veya üstü gerekir, Remote Play için 1.8.0. Modemde UPnP yoksa veya internet sağlayıcın ortak adres veriyorsa yalnızca aynı ağda ya da ortak VPN’de çalışır. [Ayrıntılar](docs/friends.md#türkçe)

## Bilmekte fayda var

- Prefix tek başına dosyalarını korumaz, [sandbox](docs/guide.tr.md#sandbox) korur. Sanal makine değildir: Linux çekirdeğindeki veya ekran kartı sürücüsündeki bir açığı kullanan zararlı yine dışarı çıkabilir.
- Oyun, donanım ve hile koruması uyumluluğu Proton’a bağlıdır.
- PS4 emülasyonu deneyseldir. PS5 desteği ve Windows sürümü yoktur.
- Mirrors oyun, BIOS, firmware veya anahtar içermez.

Sorun mu var? [Kurtarma ve günlükler](docs/guide.tr.md#kurtarma) bölümüne bak veya [kayıt aç](https://github.com/Niyaziutku/Mirrors/issues). Günlükleri paylaşmadan önce özel dosya yollarını sil.

[MIT lisansı](LICENSE) · [Ses kaynakları](themes/Drift/CREDITS.md)
