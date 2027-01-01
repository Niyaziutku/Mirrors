# Mirrors kullanıcı kılavuzu

[Türkçe giriş](../README.tr.md) · [English](english.md)

## Gereksinimler

CachyOS x86-64, Plasma 6, systemd kullanıcı oturumu, multilib, GPU için Vulkan ve gerekirse 32 bit sürücüler gerekir. Komut sistemi de günceller. İşlem özetini kontrol et.

```bash
sudo pacman -Syu --needed base-devel git cmake ninja qt6-base qt6-svg qt6-wayland \
  kglobalaccel kglobalacceld kservice sdl3 python umu-launcher proton-cachyos-slr \
  libarchive rsync desktop-file-utils xdg-utils xorg-xwayland bubblewrap lib32-gcc-libs
```

[Hazır sürümü kur veya güncelle](../README.tr.md#kurulum). `--no-default` EXE tercihini korur. İlk açılış UMU indirmesi gerektirebilir. Kurucu birkaç GB boş alan ve sistemde CachyOS Proton ister. Mirrors zaten kuruluysa günceller, kütüphaneni ve prefixlerini korur.

CachyOS ve KDE Plasma 6 için bağımsız Proton kütüphanesi. C++20, Qt 6, KDE GlobalAccel ve SDL 3 kullanır. Kısa ömürlü Python yardımcısı kapak bulma ve Proton indirme işlerini yapar.

## Kullanım

- Dolphin'de güvendiğin bir Windows EXE dosyasını Mirrors ile aç. Normal çift tıklama ilk çalıştırmada dosya adından ve benzersiz bir kimlikten prefix oluşturur. Aynı dosya yolu sonraki sefer aynı ortama döner. Aynı isimde farklı dosyalar ayrıdır.
- **Ekle** veya pencereye sürükleme dosyayı çalıştırmadan ekler. Karttaki üçgen başlatır. Kartın gövdesine tıklayınca altındaki araçlar açılır. Sağ tık menüsü de kullanılabilir.
- **Kurulum** için setup.exe dosyasını aç, kurulumu bitir. Mirrors kurulum açıkken yeni kısayollara, kapanınca kurulu program kaydına ve C: dışı dahil yeni dosyalara bakar. Sonuç netse oyunu prefixe kendisi ekler, değilse sana seçtirir. Eksik varsa karta sağ tıkla → **Kurulu programları bul**. Yine bulunmazsa **EXE ekle**’yi kullan. Kurulum dosyası da listede kalabilir.
- **Klasör ve dosya** için klasörü, modu, kaydı veya herhangi bir dosyayı prefixin üstüne bırak ya da **＋ Klasör** ve sağ tık → **Dosya ekle** kullan. C: sürücüsünde nereye gideceğini seç (klasörler `C:\Games`, tek dosyalar oyunun yanı). Var olan dosyaların üzerine yalnızca onay verirsen yazılır. **Kopyalama, bağlantı kur** yer kaplamaz ama program asıl dosyalarını kullanır. Sandbox’tan dışarı çıkış olacağı için orada sunulmaz. Önce prefixi kapat.
- **Paylaşım** için kartuşu başka bir prefix başlığına bırak. Grup içindeki seçili EXE taşınır. Dışarıdaki EXE yerinde kalır. Prefix içindeki bir uygulamanın kendine ait klasörü varsa aynı göreli konuma taşınır. Çakışma varsa işlem reddedilir. Kayıt defteri, farklı dizinlerdeki kayıtlar ve ek bileşenler otomatik birleştirilmez. Gerekirse hedef prefixte yeniden kur. Eski prefixi kontrol etmeden kalıcı silme.
- Aynı prefixin altından bir program seçip başlat, sonra diğerini seçip başlat. Durdur düğmesi o prefixteki tüm açık programları durdurur. Oyun süresi işlem başlatma ve kapanma arasındaki yaklaşık süredir. Başlatıcı ve yükleme süreleri dahil olabilir.
- **Kaldır** her zaman kütüphane kaydını kaldırır. Dosya kutusu seçilirse uygun oyun klasörü veya belirtilen EXE masaüstü çöpüne taşınır. Harici klasör seçeneğinde gösterilen yolu dikkatle kontrol et. Bazı sistem ve paylaşılan dizinler korunur. Prefix kutusu kalıcı silme için ayrıca onay ister. Bu işlem içindeki kayıtları da siler. Başka kayıt varsa prefix silinemez.
- Kullanılmayan prefixler **Çöp** altında durur. Dosyaları diskte yer kaplamaya devam eder. Geri yükledikten sonra + EXE ile tekrar bağlayabilirsin. Boş prefixte EXE çalıştırana kadar Windows dosyaları oluşmaz.
- **Ayarlar → Proton** menüsünden sürüm listesini yenileyip indirme yapabilirsin. İndirilen sürümü seçip kaydetmek yeni prefixlerin varsayılanını değiştirir. Eski prefixler için ayrı olarak **Prefix ayarları** kullan. Sürüm değişikliği öncesi önemli kayıtlarını yedekle.
- **Düzenle** ile adı, EXE konumunu, kapağı ve oyun kısayolunu değiştir. Eksik kapaklar oyun adıyla, `Launcher.exe` gibi dosyalarda klasör adıyla Steam mağazasında aranır. Steam oyunları diskteki hazır görseli kullanır. Adların gönderilmesini istemiyorsan Ayarlar’dan kapat. Oturum açılmaz. Tam eşleşme yoksa yerel görsel seçilebilir.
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

Çalışma alanı ~/.Mirrors içindedir. bin uygulamayı, runners bağımsız Proton kopyalarını, data/umu çalışma ortamını, prefixes oyun ortamlarını, logs her uygulamanın son günlüğünü, art kapakları ve library.json kütüphane kayıtlarını tutar. KDE menü girdisi, dosya ilişkilendirmesi ve global kısayollar masaüstünün standart konumlarındadır. Pacman üzerinden CachyOS paket bilgisi okunur. Sistem paketleri değiştirilmez. Oyun exe dosyaları ve çalışma dizinleri uygulamaların normal dosya erişimine açıktır. Ayrı prefix bir güvenlik sınırı sağlamaz, bunun için [sandbox](#sandbox) var.

## Başlatma seçenekleri

**Sağ tık → Başlatma seçenekleri** seç ve Steam’deki gibi tek satır yaz: önce değişkenler, sonra araçlar, `%command%` ve oyunun argümanları.

```text
DXVK_HUD=fps gamemoderun %command% -windowed "Player One"
```

- `%command%` yoksa satır oyunun argümanı sayılır. Hata varsa yazarken satırın altında açıklanır.
- Hazır ayar seçince form hemen dolar. Ad verirsen aynı ayarı başka kartta da seçebilirsin.
- Tırnaklar kabuktaki gibi çalışır, `$HOME` açılır, ama kabuk çalışmaz. `;`, `|`, `&` ve `$( )` tırnak dışında kabul edilmez.
- `WINEDLLOVERRIDES` ve `PROTON_*` dahil çoğu değişken yazılabilir. `WINEPREFIX`, `PROTONPATH`, `PATH` gibi Mirrors’ın yönettikleri değiştirilemez. Bu düz metin dosyasına gizli bilgi yazma.
- Kutular WineD3D, FSync kapatma, Proton günlüğü, Gamescope, GameMode ve MangoHud ekler. Kurulu olmayan araç işaretlenemez.
- **Prefix ayarları → Başlatma seçenekleri** prefixin varsayılanıdır. Kendi ayarı olmayan EXE’ler onu izler, olanlar tümünün yerine kendininkini kullanır. **Prefix ayarlarını kullan** ile geri dön.
- Steam oyunlarında Steam’de kayıtlı başlatma seçenekleri geçerlidir. **Steam özellikleri** o pencereyi açar.

## Steam prefixleri

Steam prefixleri, Steam’e elle eklediğin programlarınki dahil, Mirrors’ın kendi prefixleri gibi listelenir. Tıklayınca içindeki oyunlar açılır. A oyununu B’nin prefixinde çalıştırmak için A’yı B’nin üstüne bırak veya A’yı seçip **Prefix değiştir** de. Mirrors prefixi de seçebilirsin. **Proton seç**, Mirrors’taki ve Steam’deki tüm Proton sürümlerini gösterir. **Steam’deki gibi** ikisini de geri alır.

- Mirrors Steam’in dosyalarına hiç yazmaz. Seçimin Mirrors’ta durur ve oyuna yalnızca Mirrors’tan açarken verilir. Steam’den açarsan oyun Steam’de ayarlı olduğu gibi çalışır.
- Seçim yaptıysan Mirrors oyunu Steam’in kullandığı kapsayıcıyla kendisi başlatır, gerekirse önce Steam’i açar ve Steam’de kayıtlı başlatma seçeneklerini uygular. Bu yolda Steam arayüzü (overlay) çıkmayabilir, bulut kaydı eşitlenmeyebilir. Seçim yoksa oyun eskisi gibi Steam üzerinden açılır.
- Hiçbir prefix taşınmaz veya silinmez. A, B’nin prefixindeki kayıtları görür, eski kayıtları kendi prefixinde bekler. Başka Proton seçmediysen prefixin asıl oyununun Proton sürümü kullanılır.
- Oyunun henüz prefixi yoksa Proton seçip açınca Steam’in kendi yerinde, `compatdata` içinde oluşur.
- Linux sürümü kurulu oyunların yanında penguen çıkar, **Linux** filtresi onları listeler. Proton ve prefix kullanmazlar. Değiştirmek için Steam → Özellikler → Uyumluluk bölümünden bir Proton seç.
- En alttaki **Oyunu kaldırılmış Steam prefixleri**, Steam’in geride bıraktıklarını gösterir. Tıklayınca klasörü açılır. Mirrors bunları silmez.
- Flatpak Steam’de prefix ve Proton yalnızca Steam’den seçilebilir.
- 1.7.0 ve 1.7.1 ortak prefixi Steam’in başlatma seçeneklerine yazıyordu. Kullandıysan **Steam özellikleri** içinden `STEAM_COMPAT_DATA_PATH=…` bölümünü sil.

## Sandbox

**Eklentiler**’den bir kez kurulur. Kullanan prefix varken kaldırılamaz, böylece sandbox’a koyduğun program onsuz açılmaz.

Sandbox’taki program Proton’u, prefixini ve kendi klasörünü görür. Ev klasörün, diğer diskler, diğer programlar, masaüstün ve pano onun için yoktur. Kendi penceresinde çalışır, bu yüzden diğer pencereleri ve orada bastığın tuşları göremez.

- **Kendi sandbox’ların** · Sol menüden **Sandbox** → **Yeni sandbox**, sonra EXE’leri içine bırak. Görev çubuklu tek bir Windows masaüstünde yan yana çalışırlar. Kurulan programlar ve kayıtlar **Yok et**’e basana kadar kalır. Programın EXE’sinin yanında değiştirdikleri sandbox’ta tutulur (klasöründeki `mirrors-files`), asıl dosyalar değişmez. Masaüstü açıkken eklenen EXE, kapatıp yeniden açınca görünür.
- **Tek kullanımlık** · Oyuna sağ tıkla → **Tek kullanımlık sandbox’ta aç**. Kapanınca kurduğu ve değiştirdiği her şey silinir, asıl dosyalar değişmez. Klasöründe dosya bıraktıysa saklamak isteyip istemediğin sorulur. Bağlantılar (link) kopyalanmaz. Mirrors çökerse program da kapanır.
- **Tek prefix** · **Prefix ayarları → Sandbox**. Oyunun kayıtları prefixinin içinde kalır. Kapatırken onay istenir, çünkü program bundan sonra dosyalarını görebilir.
- **Tüm Mirrors oyunları** · **Ayarlar → Sandbox**. Bir prefix yine de kendi seçimini kullanabilir.

İnternet ve ses varsayılan olarak kapalıdır. İnternet açıkken program yerel ağına ve bu bilgisayardaki servislere de ulaşır, Linux 6.12 veya yenisi gerekir. Ses açıkken mikrofonu da duyabilir.

Sınırlar:

- Sanal makine değildir. Linux çekirdeğindeki veya ekran kartı sürücüsündeki bir açığı kullanan zararlı dışarı çıkabilir. Ciddi zararlılar için ayrı bilgisayar kullan.
- Kullanıcı adın klasör yollarında görünür.
- gamescope yoksa program diğer pencereleri ve bastığın tuşları görebilir. Mirrors uyarır. `sudo pacman -S gamescope` ile kur.
- Ev klasörü veya İndirilenler gibi kişisel dosya içerebilecek klasörler açılmaz. Program o zaman yalnızca EXE’sini görür, yanına yazdığı dosyalar kaybolur.
- İki program aynı anda yalnızca Sandbox sayfasında oluşturduğun sandbox’ta çalışır, sandbox’ı açık bir prefixte çalışmaz. Hile korumalı ve çevrim içi oyunlar çalışmayabilir.
- Steam ve diğer istemcilerin oyunları etkilenmez. Steam oyunu sandbox’lı bir prefixi kullanamaz.
- Valve Proton burada da kurulu bir Steam ister. Diğerleri istemez.

## Tam ekran

**F11** veya üstteki tam ekran simgesiyle aç. Kumandada Back ile gir. D-pad veya sol çubuk ile gez. A / Enter oyunu açar. B / Esc masaüstüne döner. Start / F2 ile görünüm menüsüne gir, yukarı ve aşağıyla satır değiştir, sağ ve solla önizle. Ses düzeyini, sessiz modu ve açılış tercihini ayarla. **Uygula ve dön** kaydeder. [Tema hazırlama](themes.md)

[Windows x64 önizlemesinin kapsamı ve kullanımı](windows.md)

## Mağazalar

**Kütüphane → Yenile** veya **Kaynaklar → Yerel oyunları yenile** Steam, Heroic (Epic, GOG, Amazon ve elle eklediklerin) ve Lutris’teki kurulu oyunları okur. Yerel ve Flatpak standart konumlarına bakılır. `~/.wine`, `~/.local/share/wineprefixes` ve `~/Games` prefixlerindeki programlar bir kez listede sorulur ve bulundukları prefixte Wine ile açılır. Diğer oyunlar kendi istemcisiyle başlar. Giriş, güncelleme ve durdurma için o istemciyi kullan. Bağlı olmayan diskleri takıp yeniden yenile. Bottles desteklenmez. Hesap eşitlemesi yoktur.

## Emülatörler

**Emülatörler → Ekle** altında GBA için mGBA, Switch için uyumlu bir Ryujinx seç. Yalnızca güvendiğin, yerel ve çalıştırılabilir dosyayı kullan. Oyun klasörünü seçip **Tara ve kaydet** düğmesine bas. Her platformun son seçilen klasörünün üst düzeyi taranır. Sembolik bağlantılar, alt klasörler ve arşivler atlanır. Listeyi yenilemek için tekrar tara. Oyunları Kaynaklar veya tam ekrandan aç.

GBA için .gba, Switch için .xci ve .nsp uzantıları tanınır. Yalnızca tek oyun yolunu argüman olarak kabul eden sürümler hedeflenir. Gerçek oyun uyumluluğu doğrulanmadı. Keys ve firmware alanları isteğe bağlı yerel dosya varlığı kontrolüdür. İçerik okunmaz. Bu yollar Mirrors’a kaydedilmez, emülatöre iletilmez ve kurulum yapılmaz. Kurulumu ve oyun içi tuş eşlemelerini emülatörün kendi arayüzünden doğrula.

## Gezinme tuşları

**Kaynaklar → Tuşlar** içinde klavyeyi, tüm kumandaları veya bağlı kumanda modelini seç. Tüm kartlara ya da seçili karta özgü yedi işlemi değiştirebilirsin. Klavyede değiştirici olmadan tek tuş gir. Kumandada listeden seç veya **Yakala** ile düğmeye bas. Sol/sağ çubuk ve %10–95 ölü bölge ayarlanabilir. Aynı eşleme iki işlemde kullanılamaz. **Varsayılanlar → Kaydet** seçili profili sıfırlar. F11 her zaman masaüstüne dönüş için ayrılmıştır. Model kimliği aynı olan kumandalar aynı profili paylaşır. Bu ayarlar yalnızca Mirrors tam ekran gezinmesini değiştirir. Oyun içi kontrolleri emülatörde ayarla.

Windows x64 için çapraz derlenen EXE geçici Wine/Xvfb oturumunda açılış testini geçti. Gerçek Windows, MSVC ve ZIP doğrulaması bekliyor.

[Linux sistemleri, klasör biçimleri ve kumanda ayarları](linux-systems.md)

## Kurtarma

Güncellemek için Mirrors’ı kapatıp son sürümün [kurulum komutunu](../README.tr.md#güncelleme) çalıştır. bin dizini yenilenir ve eksik hazır temalar eklenir. İlk kurulumdaki src kopyası değişmez. Çökmeden kalan kilit kendiliğinden temizlenir. Güncelleyici yine de kapatmanı istiyorsa Mirrors çalışıyordur. Geri dönüşte Mirrors kapalıyken güncel kütüphaneyi ayrıca yedekle, bin dizinini kenara al, aynı yedekten bin ve library.json dosyalarını geri kopyala. Yedekten sonraki değişiklikleri elle kontrol et.

Başlatma hatasında prefix ayarlarını, EXE yolunu, çalışma dizinini, seçili araçları ve `~/.Mirrors/logs` altındaki son günlüğü kontrol et. EXE ilişkisi yoksa Dolphin’de **Birlikte Aç** kullan. Durdur yalnız o prefixteki Mirrors oturumlarını hedefler. Çıkmadan önce oyunu kaydet. İstemci oyunlarını Steam veya Heroic’ten durdur.

Proton yenilemesi GitHub, yerel Steam ve pacman verilerini kullanır. Aynı isimli yeni paket ayrı sürüm olarak saklanır. Derleme kaydı olmayan sürüm kurulu paketle karşılaştırılır. Farklıysa durumu bilinmiyor olarak görünür. İşlemi iptal edebilir veya ayarları kapatabilirsin. Geri dönmek için eski sürümü seç. Yerel Valve karşılaştırması sürüm, manifest, başlatıcı ve wineserver dosyalarını kapsar. SteamCMD, Experimental sürümünü istek üzerine denetler. Ağ ve paket verilerinin güncelliği sonuçları etkiler.

Arama harf büyüklüğü, noktalama ve boşluk farklarını yok sayar. Elle kapak ararken çakışan Steam kimliklerinden birini seç. Otomatik arama çakışmaları atlar. Kaynak filtrelerini PgUp/PgDn veya kumanda omuz tuşlarıyla değiştir. **Mods → Kur ve Uygula** iki görünümü de yeniler.

## Çeviri

1. Yerel EXE kartına sağ tıkla → **Oyunu çevir** ya da kartı seçip **Çevir**’e bas. Oyunun dilini, çevrilecek dili ve motoru seç. Mirrors seçimini hatırlar.
2. **Çevir**’e bas. Eksikse Mirrors Diyalog’u (27 MB) indirir ve parolanı girdikten sonra `crow-translate` paketini kurar. İkisini önceden **Eklentiler** bölümünden de kurabilirsin.
3. İlk çeviride oyun metninin internet hizmetlerine gönderilmesi için izin istenir.
4. Oyunun tam kopyası çevrilir. Oyuna özel bir klasör ve kopya kadar boş alan gerekir. **Duraklat** dedikten veya bilgisayarı yeniden başlattıktan sonra **Devam et** seç. Biten sahneler tekrar gönderilmez. **Baştan başla** yarım kalan işi siler.
5. Yeni kart asıl oyunla aynı prefixi kullanır. Dosyaları `~/.Mirrors/games/translation-*` altındadır. Asıl oyun dosyaları değişmez, ama kayıtlar, kayıt defteri ve ayarlar ortak olabilir. Önce kayıtlarını yedekle. Oyun kapalıyken yeni karttaki **Çeviriyi geri al** dosyaları eski hâline getirir. Dosyalar sonradan değiştirilmişse işlem durur.

Mirrors 1.6’ya güncelleme, Diyalog 1.x’i ve çevrimdışı modellerini siler. Daha önce çevrilmiş kopyalar çalışır ve geri alınabilir. Yarım kalmış 1.x işleri sürdürülemez, bu yüzden silinir. Oyun sözlükleri kalır.

Diyalog güncellemeleri **Eklentiler** bölümünde görünür. Mirrors boyutu ve SHA-256 değerini doğrular, yeni sürümü sınadıktan sonra etkinleştirir.

### Motorlar

| Motor | Gereken | Not |
|---|---|---|
| Bing | Crow Translate | Varsayılan. İngilizce → Türkçe örneklerimizde en doğal sonuç |
| Google, Yandex, Reverso | Crow Translate | Hesap istemez |
| DeepL | Kendi [API anahtarın](https://developers.deepl.com/docs/getting-started/auth) | Doğrudan DeepL’e gider. Mirrors anahtarı kaydetmez. Kullanım DeepL kotandan düşer |

Çevrimdışı çeviri yoktur. Crow Translate metni herkese açık [Mozhi](https://codeberg.org/aryak/mozhi) sunucularına, onlar da motora iletir. Metin sunucu kayıtlarında görünebilir. Yalnızca paylaşabileceğin metinleri çevir. Oyun dosyaları yüklenmez. Bir sunucu yanıt vermezse Diyalog diğerini dener. Herkese açık sunucular yavaşlayabilir veya uzun oyunları sınırlayabilir. Böyle olursa duraklatıp sonra devam et.

Diyalog, oyunun cümle ortasında böldüğü satırları birleştirir, değişkenleri ve renk kodlarını korur. Yanıt bunları bozarsa özgün satırı bırakır. Makine çevirisi yine de hata yapabilir.

### Oyun sözlüğü

Çeviri penceresinde **Oyun sözlüğü**’nü aç. Her satıra `New Game = Yeni macera` gibi tek bir karşılık yaz. O EXE ve dil çiftinde tam eşleşen metinler için motorun çevirisi yerine bu kullanılır. Büyük harf ve noktalama önemlidir. Etiket ve değişken ekleme. Değişiklikler yeni ve sürdürülen işlerde geçerlidir. Listeler `~/.Mirrors/state/diyalog/phrases` altında, dosya başına en çok 64 KiB olarak saklanır.

### Oyun motorları

| Motor | Desteklenen biçimler |
|---|---|
| Godot | project.godot ile açık .tscn ve .tres metin alanları, kaynak ve hedef sütunları olan CSV'de boş hedefler. EXE ile aynı adlı ayrı, şifresiz Godot 4 PCK (v2–4) içinde de bu metinler okunur. Dosya başına 16 MiB. Gömülü paketler ve ikili .scn, .res, .translation kapsam dışı. |
| Unity | Açık dil JSON dosyaları ve Key/Id ile iki dil sütunlu CSV. Standart Mono ve IL2CPP oyunlarında tanınan diyalog ve UI alanları. .assets, level ve .bundle dosyalarında okunabilir şema ve desteklenen nesne gerekir. Dosya başına üst sınır 512 MiB. |
| Ren’Py | Basit .rpy diyalogları ve seçenekler. .rpyc ve standart .rpa içinde okunabilen RPC2 konuşmaları ve basit menüler için kopyaya yerel metin filtresi eklenir. 8.3.7 ile sınandı. Özel betikler ve ekranlar kapsam dışı. |
| RPG Maker MV/MZ | Açık data JSON veya ZIP biçimli package.nw içindeki terimler, seçenekler ve olay metinleri. EXE içine gömülü paketler desteklenmez. |

Sadece güvendiğin oyunları kullan. Şifreli içerik açılmaz. Bağlantılı dosya içeren klasörler reddedilir. Motorun algılanması tüm metinlerin çevrileceğini garanti etmez. Yazı tipi, çeviri kalitesi ve oyun içi görünüm oyuna göre değişir.

Diyalog `~/.Mirrors/plugins/diyalog-2.0.0` klasöründedir. Unity desteği [UnityPy](https://github.com/K0lb3/UnityPy) ve [TypeTreeGeneratorAPI](https://pypi.org/project/TypeTreeGeneratorAPI/0.0.10/) kullanır. Ren’Py filtresi [motorun diyalog işlevine](https://www.renpy.org/doc/html/config.html#var-config.say_menu_text_filters) bağlıdır.

[Arkadaşla Oyna](friends.md)
