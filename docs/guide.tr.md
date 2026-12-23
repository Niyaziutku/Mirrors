# Mirrors kullanıcı kılavuzu

[Türkçe giriş](../README.tr.md) · [English](english.md)

## Gereksinimler

CachyOS x86-64, Plasma 6, systemd kullanıcı oturumu, multilib, GPU için Vulkan ve gerekirse 32 bit sürücüler gerekir. Komut sistemi de günceller. İşlem özetini kontrol et.

```bash
sudo pacman -Syu --needed base-devel git cmake ninja qt6-base qt6-svg qt6-wayland \
  kglobalaccel kglobalacceld kservice sdl3 python umu-launcher proton-cachyos-slr \
  libarchive rsync desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
```

[main dalını kur veya güncelle](../README.tr.md#kurulum). `--no-default` EXE tercihini korur. İlk açılış UMU indirmesi gerektirebilir. Kurucu birkaç GB boş alan ve sistemde CachyOS Proton ister. Mevcut kurulumu ezmez.

CachyOS ve KDE Plasma 6 için bağımsız Proton kütüphanesi. C++20, Qt 6, KDE GlobalAccel ve SDL 3 kullanır. Kısa ömürlü Python yardımcısı kapak bulma ve Proton indirme işlerini yapar.

## Kullanım

- Dolphin'de güvendiğin bir Windows EXE dosyasını Mirrors ile aç. Normal çift tıklama ilk çalıştırmada dosya adından ve benzersiz bir kimlikten prefix oluşturur. Aynı dosya yolu sonraki sefer aynı ortama döner. Aynı isimde farklı dosyalar ayrıdır.
- **Ekle** veya pencereye sürükleme dosyayı çalıştırmadan ekler. Karttaki üçgen başlatır. Kartın gövdesine tıklayınca altındaki araçlar açılır. Sağ tık menüsü de kullanılabilir.
- **Kurulum** için setup.exe dosyasını aç, oyunu o prefixin C: sürücüsüne kur. Çıkınca bulunan yeni EXE dosyalarını seç. Bulunmayanlar için karttan **+ EXE**'yi kullan. Kurulum dosyası da listede kalabilir.
- **Paylaşım** için kartuşu başka bir prefix başlığına bırak. Grup içindeki seçili EXE taşınır. Dışarıdaki EXE yerinde kalır. Prefix içindeki bir uygulamanın kendine ait klasörü varsa aynı göreli konuma taşınır. Çakışma varsa işlem reddedilir. Kayıt defteri, farklı dizinlerdeki kayıtlar ve ek bileşenler otomatik birleştirilmez. Gerekirse hedef prefixte yeniden kur. Eski prefixi kontrol etmeden kalıcı silme.
- Aynı prefixin altından bir program seçip başlat, sonra diğerini seçip başlat. Durdur düğmesi o prefixteki tüm açık programları durdurur. Oyun süresi işlem başlatma ve kapanma arasındaki yaklaşık süredir. Başlatıcı ve yükleme süreleri dahil olabilir.
- **Kaldır** her zaman kütüphane kaydını kaldırır. Dosya kutusu seçilirse uygun oyun klasörü veya belirtilen EXE masaüstü çöpüne taşınır. Harici klasör seçeneğinde gösterilen yolu dikkatle kontrol et. Bazı sistem ve paylaşılan dizinler korunur. Prefix kutusu kalıcı silme için ayrıca onay ister. Bu işlem içindeki kayıtları da siler. Başka kayıt varsa prefix silinemez.
- Kullanılmayan prefixler **Çöp** altında durur. Dosyaları diskte yer kaplamaya devam eder. Geri yükledikten sonra + EXE ile tekrar bağlayabilirsin. Boş prefixte EXE çalıştırana kadar Windows dosyaları oluşmaz.
- **Ayarlar → Proton** menüsünden sürüm listesini yenileyip indirme yapabilirsin. İndirilen sürümü seçip kaydetmek yeni prefixlerin varsayılanını değiştirir. Eski prefixler için ayrı olarak **Prefix ayarları** kullan. Sürüm değişikliği öncesi önemli kayıtlarını yedekle.
- **Düzenle** ile adı, EXE konumunu, kapağı ve oyun kısayolunu değiştir. Otomatik kapak araması varsayılan olarak kapalıdır. Etkinleştirildiğinde oyun adı Steam mağazasına gönderilir. Oturum açılmaz. Tam eşleşme yoksa yerel görsel seçilebilir.
- Meta+Alt+M, Mirrors çalıştığı sürece kütüphaneyi gösterir veya gizler. Pencereyi gizlemek oyunu durdurmaz. X veya tepsi menüsünden çıkış, açık oturumlar varsa kapatma onayı ister. Oyunu önceden kaydet. Kumandada yön tuşları veya sol çubuk, A başlatma, B geri, X grupta geçiş ve Start ayarları açar.

### Filtreler ve Çöp

Kütüphanede birden fazla kaynak varsa yalnızca görünen kaynaklar ve **Tümü** listelenir. Tek kaynağın varsa filtre gizlenir. Masaüstünde ve tam ekranda PgUp/PgDn veya kumandanın omuz tuşları aynı listeyi kullanır.

Sol menüde **Çöp** simgesine sağ tıkla → **Çöpü boşalt**. Onay, arama sonuçları dışında kalanlar dahil tüm Mirrors çöpünü kapsar. Prefixler ve içlerindeki kayıtlar kalıcı olarak silinir. Kullanımdaki veya bağlı kartı bulunan prefixler atlanır. Sistem çöpü etkilenmez.

**Klasör yok** yazan satırda **Kaydı kaldır** yalnızca kütüphane kaydını kaldırır. Toplu temizlik onayı eksik klasörleri ayrı sayar. Bir klasör onay sırasında geri gelirse korunur. **Klasöre erişilemiyor** görünen yollar güvenle doğrulanamadığından atlanır. Listeden kaldırma silinen oyun kayıtlarını geri getirmez.

### Gizli prefixler

Prefix başlığına veya bir karta sağ tıklayıp **Prefixi gizle** seç. Aynı seçenek **Prefix ayarları** içinde de var. Paylaşılan prefixin tüm kartları, çevrilmiş kopyalar dahil, ana listeden, aramadan ve tam ekrandan çıkar. Sol menüdeki **Gizli** sekmesinde arayabilir, başlatabilir ve **Kütüphanede göster** ile geri getirebilirsin. Oyunlar, kayıtlar, süreler ve kısayollar korunur. Dosyalar taşınmaz. Bu seçenek erişimi kilitlemez. EXE veya kısayol hâlâ çalışır.

## Proton seçenekleri

**Ayarlar → Proton** sekmesindeki üst liste kurulu sürümleri gösterir. Yeni prefixler için varsayılanı oradan seç. Katalogda Tümü, Valve, UMU, GE ve CachyOS filtreleri var. **Listeyi yenile** ile yeni sürümleri görebilirsin. Eski sürümlerin üzerine yazılmaz. İndirme veya kopyalamadan sonra Kaydet ile yeni varsayılanı onayla. Mevcut bir kartın sürümünü **Prefix ayarları** içinden değiştir.

- **Valve Stable, Hotfix ve Experimental** yerel Steam kütüphanelerinde bulunursa kopyalanabilir. Steam kurulumu değişmez. Kopya oluşturulduktan sonra kaynak klasörüne ihtiyaç kalmaz. Valve Proton 9.0 sonradan Steam'e kurulursa o da kopyalanabilir.
- **Valve Experimental · Çevrimiçi** seçeneği Steam istemcisini açmadan indirme ve güncelleme yapar. SteamCMD, bubblewrap ile geçici bir ev dizininde anonim çalışır. Steam hesabı veya şifresi gerekmez. Başlangıç paketi SHA-256 ile, araç dosyaları SteamCMD ile doğrulanır. Bu seçenek için bwrap gerekir.
- **UMU-Proton 9.0-4e**, 10 ve 11 serileri Open Wine Components paketleridir. 9.0-4e topluluk derlemesidir. İndirilen paketlerde yayımlanan SHA-256 veya SHA-512 özeti kontrol edilir.
- Hotfix belirli oyunlardaki sorunları hedefler. Genel kullanımda CachyOS veya Stable ile başlayabilirsin.

## Dosyalar ve gizlilik

Çalışma alanı ~/.Mirrors içindedir. bin uygulamayı, runners bağımsız Proton kopyalarını, data/umu çalışma ortamını, prefixes oyun ortamlarını, logs her uygulamanın son günlüğünü, art kapakları ve library.json kütüphane kayıtlarını tutar. KDE menü girdisi, dosya ilişkilendirmesi ve global kısayollar masaüstünün standart konumlarındadır. Pacman üzerinden CachyOS paket bilgisi okunur. Sistem paketleri değiştirilmez. Oyun exe dosyaları ve çalışma dizinleri uygulamaların normal dosya erişimine açıktır. Ayrı prefix bir güvenlik sınırı sağlamaz.

## Başlatma seçenekleri

**Sağ tık → Başlatma seçenekleri** veya **Düzenle → Başlatma seçenekleri** seç. Ortak prefixte önce istediğin EXE’yi seç. **Uygula** formu doldurur, **Kaydet** seçili EXE’yi günceller. İsteğe bağlı ad alanını doldurursan aynı ayarları başka kartlarda seçebilirsin. Aynı adlı şablonun üstüne yazmak onay ister. Daha önce uygulanan kopyalar değişmez.

- Varsayılan tüm ek seçenekleri temizler. Oyun DXVK’de FPS gösterir. Eski oyun WineD3D/OpenGL kullanır. Uygulama DXVK üzerinden 30 FPS sınırı ister. DXVK kullanmayan programlarda gösterge ve sınır etkisizdir.
- **Prefix ayarları → Başlatma seçenekleri** ile iki pencereyi de kaydet. Özel ayarı olmayan EXE’ler bağlı oldukları prefixin güncel ayarlarını kullanır. EXE’ye özel ayarlar tüm varsayılanların yerini alır. **Prefix ayarlarını kullan** ile geri dön. Önceden kaydedilmiş dolu profiller bağımsız kalır. Şablonlar bağımlılık kurmaz, Windows dosyalarını klonlamaz ve Proton sürümünü değiştirmez.
- Satır başına bir argüman yaz. Örneğin ilk satıra `-profile`, ikinciye `Player One` yaz. Boş satırlar atlanır. Tırnak, `%command%`, `$HOME` ve kabuk karakterleri olduğu gibi aktarılır. Çalışma dizinini boş bırakırsan EXE’nin klasörü kullanılır. Şablonda mutlak bir dizin varsa başka oyuna uyguladıktan sonra kontrol et.
- Ortamda her satıra tek bir `AD=değer` yaz. İzinli adlar `GAME_*`, `APP_*` (büyük harf, rakam ve alt çizgi), `DXVK_HUD`, `DXVK_FRAME_RATE`, `DXVK_LOG_LEVEL`, `DXVK_STATE_CACHE`, `VKD3D_DEBUG`, `WINEDEBUG`, `SDL_AUDIODRIVER`, `SDL_VIDEODRIVER`, `LANG`, `LC_ALL`, `TZ`, `MESA_VK_WSI_PRESENT_MODE` ve `vblank_mode`. Örneğin `DXVK_HUD=fps`. Değerler library.json içinde düz metindir. Parola veya anahtar girme.
- **Proton ve araçlar** WineD3D, FSync kapatma ve Proton günlüğü seçeneklerini sunar. Destek Proton sürümüne bağlıdır. Gamescope, GameMode ve MangoHud sırasıyla `/usr/bin/gamescope --`, `/usr/bin/gamemoderun` ve `/usr/bin/mangohud` ile UMU’yu sarar. Eksik seçili araç veya geçersiz dizin başlatmayı durdurur. Araç algılama yalnızca çalıştırılabilir dosyayı doğrular. Steam ayarları değişmez.

## Tam ekran

**F11** veya üstteki tam ekran simgesiyle aç. Kumandada Back ile gir. D-pad veya sol çubuk ile gez. A / Enter oyunu açar. B / Esc masaüstüne döner. Start / F2 ile görünüm menüsüne gir, yukarı ve aşağıyla satır değiştir, sağ ve solla önizle. Ses düzeyini, sessiz modu ve açılış tercihini ayarla. **Uygula ve dön** kaydeder. [Tema hazırlama](themes.md)

[Windows x64 önizlemesinin kapsamı ve kullanımı](windows.md)

## Mağazalar

**Kaynaklar → Yerel oyunları yenile** ile Steam’in yerel kurulu oyun manifestlerini ve Heroic’in GOG ve Epic kurulum listelerini tara. Kaynak listesi ve tam ekran kütüphane bu kayıtları kullanır. Çevrimiçi hesap eşitlemesi yoktur. Her yenileme görünür istemci kayıtlarını yeniler. Bağlı olmayan diskleri tekrar bağlayıp listeyi yenile. Başlatma Steam veya Heroic’e devredilir. Giriş gerekiyorsa ilgili istemciyi aç. Yerel ve Flatpak standart konumları desteklenir. Bulunan runner klasörleri adaydır. Oyun başına etkin sürüm doğrulanamadığında bilinmiyor olarak gösterilir. Bu kayıtlar için prefix yönetimi ve durdurma istemciye aittir.

## Emülatörler

**Emülatörler → Ekle** altında GBA için mGBA, Switch için uyumlu bir Ryujinx seç. Yalnızca güvendiğin, yerel ve çalıştırılabilir dosyayı kullan. Oyun klasörünü seçip **Tara ve kaydet** düğmesine bas. Her platformun son seçilen klasörünün üst düzeyi taranır. Sembolik bağlantılar, alt klasörler ve arşivler atlanır. Listeyi yenilemek için tekrar tara. Oyunları Kaynaklar veya tam ekrandan aç.

GBA için .gba, Switch için .xci ve .nsp uzantıları tanınır. Yalnızca tek oyun yolunu argüman olarak kabul eden sürümler hedeflenir. Gerçek oyun uyumluluğu doğrulanmadı. Keys ve firmware alanları isteğe bağlı yerel dosya varlığı kontrolüdür. İçerik okunmaz. Bu yollar Mirrors’a kaydedilmez, emülatöre iletilmez ve kurulum yapılmaz. Kurulumu ve oyun içi tuş eşlemelerini emülatörün kendi arayüzünden doğrula.

## Gezinme tuşları

**Kaynaklar → Tuşlar** içinde klavyeyi, tüm kumandaları veya bağlı kumanda modelini seç. Tüm kartlara ya da seçili karta özgü yedi işlemi değiştirebilirsin. Klavyede değiştirici olmadan tek tuş gir. Kumandada listeden seç veya **Yakala** ile düğmeye bas. Sol/sağ çubuk ve %10–95 ölü bölge ayarlanabilir. Aynı eşleme iki işlemde kullanılamaz. **Varsayılanlar → Kaydet** seçili profili sıfırlar. F11 her zaman masaüstüne dönüş için ayrılmıştır. Model kimliği aynı olan kumandalar aynı profili paylaşır. Bu ayarlar yalnızca Mirrors tam ekran gezinmesini değiştirir. Oyun içi kontrolleri emülatörde ayarla.

Windows x64 için çapraz derlenen EXE geçici Wine/Xvfb oturumunda açılış testini geçti. Gerçek Windows, MSVC ve ZIP doğrulaması bekliyor.

[Linux sistemleri, klasör biçimleri ve kumanda ayarları](linux-systems.md)

## Kurtarma

[v1.5.2](https://github.com/Niyaziutku/Mirrors/releases/tag/v1.5.2) için hazır CachyOS arşivini SHA256SUMS ile doğrula. Açılan klasörde ilk kurulum için `bash install.sh --no-default ./bin/mirrors` çalıştır. Mevcut kurulumda [update.py](../README.tr.md#kurulum) bin dizinini yeniler ve eksik hazır temaları ekler. Eski src kopyası korunur. Yeni derlemeler için Git dizinini kullan. Kilit varsa Mirrors’ı kapat. Geri dönüşte Mirrors kapalıyken güncel kütüphaneyi ayrıca yedekle, bin dizinini kenara al, aynı yedekten bin ve library.json dosyalarını geri kopyala. Yedekten sonraki değişiklikleri elle kontrol et.

Başlatma hatasında prefix ayarlarını, EXE yolunu, çalışma dizinini, seçili araçları ve `~/.Mirrors/logs` altındaki son günlüğü kontrol et. EXE ilişkisi yoksa Dolphin’de **Birlikte Aç** kullan. Durdur yalnız o prefixteki Mirrors oturumlarını hedefler. Çıkmadan önce oyunu kaydet. İstemci oyunlarını Steam veya Heroic’ten durdur.

Proton yenilemesi GitHub, yerel Steam ve pacman verilerini kullanır. Aynı isimli yeni paket ayrı sürüm olarak saklanır. Eski derleme kaydı yoksa durum bilinmiyor olarak görünür. İşlemi iptal edebilir veya ayarları kapatabilirsin. Geri dönmek için eski sürümü seç. Yerel Valve karşılaştırması sürüm, manifest, başlatıcı ve wineserver dosyalarını kapsar. SteamCMD, Experimental sürümünü istek üzerine denetler. Ağ ve paket verilerinin güncelliği sonuçları etkiler.

Arama harf büyüklüğü, noktalama ve boşluk farklarını yok sayar. Elle kapak ararken çakışan Steam kimliklerinden birini seç. Otomatik arama çakışmaları atlar. Kaynak filtrelerini PgUp/PgDn veya kumanda omuz tuşlarıyla değiştir. **Mods → Kur ve Uygula** iki görünümü de yeniler.

## Çeviri

1. Mirrors 1.4 veya daha eski bir sürüm kullanıyorsan önce uygulamayı yukarıdaki adımlarla bir kez güncelle. Oyunları kapat. Sol menüde **Eklentiler → Diyalog → İndir** ilk kurulumda yaklaşık 932 MB indirir ve Mirrors yeniden başlar. 2,5 GB boş alan ayır.
2. Sonraki uyumlu sürümler için **Eklentiler** açıldığında GitHub denetlenir. **Güncelle** yalnızca sen basınca indirir. Diyalog 1.1–1.3 üzerinden 1.4.0’a geçiş yaklaşık 57 KB tutar. 1.0'dan geçiş ayrıca yaklaşık 30 MB gerektirir. Mirrors boyutu ve SHA-256 değerini doğrular, yeni eklentiyi sınar ve başarılı olursa etkinleştirir. Kurulu modeller tekrar indirilmez.
3. Yerel EXE kartına sağ tıkla → **Ayarlar → Çeviri → Oyunu çevir**. Türkçe, İngilizce, Japonca ve Rusça arasından seçim yap. Çevrimdışı modda İngilizce dışındaki iki dil için İngilizce ara dildir. Hızlı ve Kaliteli aynı çevrimdışı modelleri kullanır. Kısa yanıtlarda önceki replikten yararlanılır. Özellikle İngilizceden Türkçeye bazı uzatmalar düzeltilir. Örneğin “Yessss!” → “Evet!”. Sahne sırasının bozuk olduğu oyunlarda bağlam hataları olabilir.
4. **Kopyayı çevir** için oyuna özel bir klasör, tam kopya ve değişen dosyaların yedeği kadar alan gerekir. **Duraklat ve kapat** işleminden veya yeniden başlatmadan sonra aynı kartta **Devam et** seç. Dosyalar tekrar taranır. Tamamlanan bloklar yerel önbellekten okunur, son yarım blok tekrarlanabilir. Bekleyen işi kaldırmak için **İlerlemeyi sil** seçeneğini onayla.
5. Biten kopya `~/.Mirrors/games/translation-*` altında ayrı klasörde kalır. Yeni kart özgün oyunla aynı prefixi kullanır. Oyun yalnızca sen başlatınca açılır. Çeviri özgün oyun dosyalarına dokunmaz. Oynarken kayıtlar, kayıt defteri ve ayarlar ortak olabilir. Önce kayıtlarını yedekle. Eski kartların prefixi değişmez. Oyun kapalıyken yeni kartta **Çeviriyi geri al** değişen dosyaları geri yükler ve çevirinin eklediği dosyaları kaldırır. Sonradan değiştirilmiş hedef dosyalar varsa işlem durur. Kopya ve ilgisiz kayıtlar kalır. Eski yedeksiz çevirilerde geri alma yoktur.

Yarım işler `~/.Mirrors/state/diyalog/pending`, kopya başına yedekler `~/.Mirrors/state/diyalog/undo` altında tutulur. Eklenti klasörlerini ve yedekleri sakla.

### Oyun sözlüğü

Mirrors 1.5 ve Diyalog 1.4 ile kaynak ve hedef dili seç, **Diyalog · Çevrimdışı → Oyun sözlüğü** bölümünü aç. Her satıra `New Game = Yeni macera` gibi bir karşılık yazıp kaydet. Aynı EXE ve dil çiftinde tam eşleşen metinler için model yerine bu karşılık kullanılır. Büyük harf ve noktalama önemlidir. Etiket, değişken ve komut ekleme. Silmek için satırı kaldırıp yeniden kaydet. Düzenleme sonraki çeviride veya devam ederken uygulanır. Biten kopyalar değişmez. Listeler bilgisayarda `~/.Mirrors/state/diyalog/phrases` altında saklanır. Dosya başına sınır 64 KiB.

### Çeviri hizmetleri

Mirrors 1.4 ve Diyalog 1.3 gerekir. **Diyalog · Çevrimdışı** varsayılandır. Hızlı mod son iki, Kalite son üç repliğe kadar bağlam kullanabilir. İngilizce → Türkçe deyim, argo ve kısa yanıtlarda doğrudan karşılıklar eklendi. Argo sansürlenmez. Model ve hizmet çıktıları yine hatalı veya yumuşatılmış olabilir.

- [Google Cloud Translation Basic](https://cloud.google.com/translate/docs/reference/rest/v2/translate) için [API erişimini aç](https://cloud.google.com/translate/docs/setup). [DeepL](https://developers.deepl.com/docs/getting-started/auth) için anahtarına göre Free veya Pro seç. Kişisel API anahtarını her çalıştırmada gir. Mirrors anahtarı kaydetmez. DeepL önceki üç replikten en fazla 480 karakter bağlam da alabilir.
- [Crow Translate](https://apps.kde.org/crowtranslate/) için **Kurulum ve erişim** sayfasından Linux paketini edin. `/usr/bin/crow` ve çalışan bir Mozhi hizmeti gerekir. Crow 4.1 ile yerel test yapıldı. Google, DeepL veya Bing seçimi Crow üzerinden Mozhi'ye gider. Mozhi isteğinin adresinde metin bulunabilir. Sunucu kayıtlarını göz önünde bulundur.
- Çevrimiçi çalıştırmada ve devam ederken gönderimi ayrıca onayla. Yalnızca paylaşma hakkın olan metinleri kullan. Dosyalar yüklenmez. Hizmet ücretli olabilir. Varsayılan 25.000 karakter sınırı bu çalıştırmada gönderilen metin ve bağlam içindir, fatura sınırı değildir. Sınırda işlem durur. Aynı karttan **Devam et** seç. Sağlayıcıyı değiştirmek için bekleyen ilerlemeyi sil. Bağlantı kesilince başka hizmete otomatik geçiş yapılmaz.

### Oyun motorları

| Motor | Desteklenen biçimler |
|---|---|
| Godot | project.godot ile açık .tscn ve .tres metin alanları, kaynak ve hedef sütunları olan CSV'de boş hedefler. EXE ile aynı adlı ayrı, şifresiz Godot 4 PCK (v2–4) içinde de bu metinler okunur. Dosya başına 16 MiB. Gömülü paketler ve ikili .scn, .res, .translation kapsam dışı. |
| Unity | Açık dil JSON dosyaları ve Key/Id ile iki dil sütunlu CSV. Standart Mono ve IL2CPP oyunlarında tanınan diyalog ve UI alanları. .assets, level ve .bundle dosyalarında okunabilir şema ve desteklenen nesne gerekir. Dosya başına üst sınır 512 MiB. |
| Ren’Py | Basit .rpy diyalogları ve seçenekler. .rpyc ve standart .rpa içinde okunabilen RPC2 konuşmaları ve basit menüler için kopyaya yerel metin filtresi eklenir. 8.3.7 ile sınandı. Özel betikler ve ekranlar kapsam dışı. |
| RPG Maker MV/MZ | Açık data JSON veya ZIP biçimli package.nw içindeki terimler, seçenekler ve olay metinleri. EXE içine gömülü paketler desteklenmez. |

Sadece güvendiğin oyunları kullan. Şifreli içerik açılmaz. Bağlantılı dosya içeren klasörler reddedilir. Motorun algılanması tüm metinlerin çevrileceğini garanti etmez. Yazı tipi, çeviri kalitesi ve oyun içi görünüm oyuna göre değişir. P2P ve çeviri ayrı çalışır.

`~/.Mirrors/plugins/diyalog-1.0` çalışma ortamını ve [Argos modellerini](https://github.com/argosopentech/argos-translate/issues/533), `diyalog-1.1` ise yeni biçimleri içerir. Unity desteği [UnityPy](https://github.com/K0lb3/UnityPy) ve [TypeTreeGeneratorAPI](https://pypi.org/project/TypeTreeGeneratorAPI/0.0.10/) kullanır. Ren’Py filtresi [motorun diyalog işlevine](https://www.renpy.org/doc/html/config.html#var-config.say_menu_text_filters) bağlıdır.

[Arkadaşla Oyna ve ağ sınırları](friends.md)
