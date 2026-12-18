# Mirrors kullanıcı kılavuzu

[Kurulum ve gereksinimler](../README.md)

CachyOS ve KDE Plasma 6 için bağımsız Proton kütüphanesi. C++20, Qt 6, KDE GlobalAccel ve SDL 3 kullanır. Kısa ömürlü Python yardımcısı kapak bulma ve Proton indirme işlerini yapar.

## Kullanım

- Dolphin'de güvendiğin bir Windows EXE dosyasını Mirrors ile aç. Normal çift tıklama ilk çalıştırmada dosya adından ve benzersiz bir kimlikten prefix oluşturur. Aynı dosya yolu sonraki sefer aynı ortama döner. Aynı isimde farklı dosyalar ayrıdır.
- **Ekle** veya pencereye sürükleme dosyayı çalıştırmadan ekler. Karttaki üçgen başlatır. Kartın gövdesine tıklayınca altındaki araçlar açılır. Sağ tık menüsü de kullanılabilir.
- **Kurulum** için setup.exe dosyasını aç, oyunu o prefixin C: sürücüsüne kur. Çıkınca bulunan yeni EXE dosyalarını seç. Bulunmayanlar için karttan **+ EXE**'yi kullan. Kurulum dosyası da listede kalabilir.
- **Paylaşım** için bir kartı başka bir kartın üstüne bırak. Grup içindeki seçili EXE taşınır. Dışarıdaki EXE yerinde kalır. Prefix içindeki bir uygulamanın kendine ait klasörü varsa aynı göreli konuma taşınır. Çakışma varsa işlem reddedilir. Kayıt defteri, farklı dizinlerdeki kayıtlar ve ek bileşenler otomatik birleştirilmez. Gerekirse hedef prefixte yeniden kur. Eski prefixi kontrol etmeden kalıcı silme.
- Ortak kartta listeden bir program seçip başlat, sonra diğerini seçip başlat. Durdur düğmesi o prefixteki tüm açık programları durdurur. Oyun süresi işlem başlatma ve kapanma arasındaki yaklaşık süredir. Başlatıcı ve yükleme süreleri dahil olabilir.
- **Kaldır** her zaman kütüphane kaydını kaldırır. Dosya kutusu seçilirse uygun oyun klasörü veya belirtilen EXE masaüstü çöpüne taşınır. Harici klasör seçeneğinde gösterilen yolu dikkatle kontrol et. Bazı sistem ve paylaşılan dizinler korunur. Prefix kutusu kalıcı silme için ayrıca onay ister. Bu işlem içindeki kayıtları da siler. Başka kayıt varsa prefix silinemez.
- Kullanılmayan prefixler **Çöp** altında durur. Dosyaları diskte yer kaplamaya devam eder. Geri yükledikten sonra + EXE ile tekrar bağlayabilirsin. Boş prefixte EXE çalıştırana kadar Windows dosyaları oluşmaz.
- **Ayarlar → Proton** menüsünden sürüm listesini yenileyip indirme yapabilirsin. İndirilen sürümü seçip kaydetmek yeni prefixlerin varsayılanını değiştirir. Eski prefixler için ayrı olarak **Prefix ayarları** kullan. Sürüm değişikliği öncesi önemli kayıtlarını yedekle.
- **Düzenle** ile adı, EXE konumunu, kapağı ve oyun kısayolunu değiştir. Otomatik kapak araması varsayılan olarak kapalıdır. Etkinleştirildiğinde oyun adı Steam mağazasına gönderilir. Oturum açılmaz. Tam eşleşme yoksa yerel görsel seçilebilir.
- Meta+Alt+M, Mirrors çalıştığı sürece kütüphaneyi gösterir veya gizler. Pencereyi gizlemek oyunu durdurmaz. X veya tepsi menüsünden çıkış, açık oturumlar varsa kapatma onayı ister. Oyunu önceden kaydet. Kumandada yön tuşları veya sol çubuk, A başlatma, B geri, X grupta geçiş ve Start ayarları açar.

## Proton seçenekleri

**Ayarlar → Proton** sekmesindeki üst liste kurulu sürümleri gösterir. Yeni prefixler için varsayılanı oradan seç. Katalogda Tümü, Valve, UMU, GE ve CachyOS filtreleri var. **Listeyi yenile** ile yeni sürümleri görebilirsin. Eski sürümlerin üzerine yazılmaz. İndirme veya kopyalamadan sonra Kaydet ile yeni varsayılanı onayla. Mevcut bir kartın sürümünü **Prefix ayarları** içinden değiştir.

- **Valve Stable, Hotfix ve Experimental** yerel Steam kütüphanelerinde bulunursa kopyalanabilir. Steam kurulumu değişmez. Kopya oluşturulduktan sonra kaynak klasörüne ihtiyaç kalmaz. Valve Proton 9.0 sonradan Steam'e kurulursa o da kopyalanabilir.
- **Valve Experimental · Çevrimiçi** seçeneği Steam istemcisini açmadan indirme ve güncelleme yapar. SteamCMD, bubblewrap ile geçici bir ev dizininde anonim çalışır. Steam hesabı veya şifresi gerekmez. Başlangıç paketi SHA-256 ile, araç dosyaları SteamCMD ile doğrulanır. Bu seçenek için bwrap gerekir.
- **UMU-Proton 9.0-4e**, 10 ve 11 serileri Open Wine Components paketleridir. 9.0-4e topluluk derlemesidir. İndirilen paketlerde yayımlanan SHA-256 veya SHA-512 özeti kontrol edilir.
- Hotfix belirli oyunlardaki sorunları hedefler. Genel kullanımda CachyOS veya Stable ile başlayabilirsin.

## Dosyalar ve gizlilik

Çalışma alanı ~/.Mirrors içindedir. bin uygulamayı, runners bağımsız Proton kopyalarını, data/umu çalışma ortamını, prefixes oyun ortamlarını, logs her uygulamanın son günlüğünü, art kapakları ve library.json kütüphane kayıtlarını tutar. KDE menü girdisi, dosya ilişkilendirmesi ve global kısayollar masaüstünün standart konumlarındadır. Pacman üzerinden CachyOS paket bilgisi okunur. Sistem paketleri değiştirilmez. Oyun exe dosyaları ve çalışma dizinleri uygulamaların normal dosya erişimine açıktır. Ayrı prefix bir güvenlik sınırı sağlamaz.
