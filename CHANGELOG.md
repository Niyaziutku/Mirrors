# Mirrors

## v1.8.1 · Linux
- Klasör, mod, kayıt veya herhangi bir dosyayı prefixin üstüne bırak ya da **＋ Klasör** ile ekle. Kopyalar veya yer kaplamadan bağlantı kurar, içindeki oyunu bulup listeye ekler. Drop a folder, mod, save or any other file onto a prefix, or use **＋ Folder**. It is copied or linked, and the game inside is added.
- Boş alana bırakılan klasör kendi prefixini alır. A folder dropped on an empty spot gets its own prefix.
- Kurulan oyun kendiliğinden prefixte belirir, kurulum penceresi veya sandbox masaüstü açık kalsa bile. Emin olunamazsa yine sorulur. An installed game appears in its prefix by itself, even while the setup or sandbox desktop stays open. Unclear cases still ask.
- Kurulan oyun kısayolundaki adı alır. Installed games take the name of their shortcut.

## v1.8.0 · Linux
- Remote Play · Oyun birinizde olsun yeter. Arkadaşın görüntüyü ve sesi alır, kendi koluyla oynar. Yalnızca oyunu görür. Remote Play: only one of you needs the game. Your friend sees and hears it and plays with their own controller, and sees nothing else.
- Yavaş internette görüntü geride kalmaz, kalite kendiliğinden ayarlanır. On a slow line the quality adapts instead of the picture falling behind.
- Eklentiler · Sandbox ve Remote Play artık isteğe bağlı. Kurmazsan Mirrors düz bir Proton başlatıcısıdır. Sandbox kullananlarda açık kalır. Sandbox and Remote Play are optional plugins now. Sandbox stays on for those who already use it.
- Kurulum tek komut · Eksik paketleri gösterir ve kurmadan önce sorar. The installer shows missing packages and asks before installing them.

## v1.7.6 · Linux
- Güvenlik düzeltmesi · 1.7.5’te sandbox’ı açık bir prefixteki zararlı program, ikinci açılışta sandbox’tan çıkıp dosyalarına ulaşabiliyordu. Tek kullanımlık sandbox etkilenmiyordu. Security fix: in 1.7.5 a malicious program in a sandboxed prefix could reach your files when started a second time. Throwaway sandboxes were not affected.
- Sandbox artık prefix gibi · Yeni sandbox oluştur, içine birden çok EXE at, tek bir Windows masaüstünde birlikte çalıştır. Sandboxes work like prefixes: add several EXEs and run them together on one Windows desktop.
- Yok et · Sandbox’ı içindeki her şeyle birlikte siler, asıl dosyaların kalır. Destroy deletes a sandbox with everything in it and keeps your original files.

## v1.7.5 · Linux
- Sandbox · Program yalnızca Proton’u, prefixini ve kendi klasörünü görür. Dosyaların, diğer diskler, pencereler ve programlar gizli kalır. Sandbox, where a program sees only Proton, its prefix and its own folder.
- Tek kullanımlık sandbox · Güvenmediğin EXE’yi aç, kapanınca her şeyi silinsin. İstersen bıraktığı dosyaları sakla. Throwaway sandbox for a program you do not trust. Everything is deleted when it closes, and you can keep the files it made.
- Tek prefix için veya Ayarlar’dan tüm Mirrors oyunları için açılır. İnternet ve ses varsayılan olarak kapalı. Available per prefix or for all Mirrors games, with internet and sound off by default.
- Sanal makine değildir, çekirdek veya ekran kartı sürücüsü açığını kullanan zararlıyı durdurmaz. Not a virtual machine, a kernel or driver flaw can still be used to get out.

## v1.7.2 · Linux
- Mirrors artık Steam ayarlarına hiç yazmaz. Seçtiğin prefix ve Proton yalnızca oyunu Mirrors’tan açarken verilir. Mirrors never writes to Steam any more. Your prefix and Proton choice only applies when started from Mirrors.
- Steam prefixleri Mirrors prefixleri gibi listelenir. Oyunu kaldırılmış olanlar en altta ayrı durur. Steam prefixes are listed like those of Mirrors, with leftovers of removed games in their own section.
- Steam’e elle eklenen oyunlar kütüphanede görünür. Games you added to Steam yourself appear in the library.
- Her Steam oyununda Proton seç. Steam oyunu bir Mirrors prefixinde de açılabilir. Choose Proton for every Steam game, or run it in a Mirrors prefix.
- Steam’in kurduğu Proton sürümleri (Experimental, Hotfix ve diğerleri) kopyalanmadan kullanılır. Protons installed by Steam can be used without copying them.
- Linux sürümü kurulu oyunlarda penguen ve Linux filtresi. A penguin and a Linux filter for games installed as their Linux version.

## v1.7.1 · Linux
- Kurulum bitince Mirrors kurulan oyunu bulup önerir, en olası EXE işaretli gelir. Kısayollara, kurulu program kaydına ve C: dışındaki klasörlere de bakar. After a setup, Mirrors finds the installed game and suggests it with the most likely EXE ticked, also outside C:.
- Aynı kurulum yeniden açılırsa tekrar sorar. Bir şey bulunamazsa bunu söyler. A repeated setup asks again, and an empty result is reported.
- Sağ tık → Kurulu programları bul, atlanan veya önceden kurulmuş oyunları gösterir. Right-click → Find installed programs lists skipped or older installations.

## v1.7.0 · Linux
- Steam oyununu başka bir Steam oyununun üstüne bırak, onun prefixinde açılsın. Aynı prefixi kullananlar birlikte listelenir, tek tıkla geri alınır. Drop a Steam game onto another to run it in that prefix. Games sharing a prefix are listed together.
- Kütüphanede Yenile düğmesi · Steam, Epic, GOG, Amazon, Lutris ve Wine prefixlerindeki programlar. Refresh button in the library for Steam, Epic, GOG, Amazon, Lutris and programs in Wine prefixes.
- Steam oyunları gerçek kapaklarıyla görünür, seçince altında işlemleri açılır. Steam games show their real covers and actions.
- Kapak arama düzeldi · Dosya adını temizler, gerekirse klasör adını dener ve varsayılan olarak açıktır. Oyun adı Steam mağazasına gönderilir, Ayarlar’dan kapatılabilir. Cover search cleans file names, tries the folder name and is on by default. It sends the title to the Steam store and can be turned off.
- Başlatma seçenekleri artık Steam’deki gibi tek satır. Hatalar yazarken açıklanır, WINEDLLOVERRIDES ve PROTON_* kabul edilir. Launch options are one line as in Steam, with errors explained while typing.
- Boş kaydedilen seçenekler artık prefix ayarlarını engellemez. Saving empty options no longer blocks the prefix settings.
- Oturum kapatılırken Mirrors beklemeden kapanır. Mirrors no longer delays logging out.

## v1.6.1 · Linux
- Arkadaşla Oyna’da lobi · Takma ad, profil resmi, kimlerin içeride olduğu, At, Banla ve Admin yap. Play with a friend has a lobby with nicknames, pictures, kick, ban and admins.
- Ban köprü kapanana kadar sürer, kod işe yaramaz. A ban lasts until the bridge closes, even with the code.
- Mirrors kapanır veya çökerse köprü ve modemdeki port hemen kapanır, oyun kapanırsa iki dakika sonra. The bridge and router port close with Mirrors, after a crash, and two minutes after the game closes.
- Güvenlik duvarı izni pencereden kaldırılabilir. Firewall permission can be removed in the window.
- Steam’deki Linux oyunları port listesinde görünür. Liste boşsa ne yapılacağı yazar. Native Steam games appear in the port list, and an empty list explains what to do.
- Yalnızca aynı ağda çalışan kodlar için doğru hata mesajı. Clear message for codes that only work on the same network.
- Kaynaklardan bir kez yüklenen Steam ve Heroic oyunları kendiliğinden güncellenir. Steam and Heroic titles refresh by themselves once loaded.
- Ayarları kaydetmek çeviri izni ve seçimlerini silmez. Saving settings keeps translation choices.
- Eski davet kodları çalışmaz, herkes güncellemeli. Older invite codes do not work. Everyone needs this version.

## v1.6.0 · Linux
- Diyalog 2 · Oyunu sağ tıklayıp çevir. Bing, Google, Yandex, Reverso ve kendi anahtarınla DeepL, 14 dil. Eksikse Diyalog (27 MB) ve Crow Translate kendiliğinden kurulur. Translate a game from its right-click menu with five engines and 14 languages. Missing parts install themselves.
- Çevrimdışı modeller kaldırıldı. Güncelleme Diyalog 1.x dosyalarını siler, çevrilmiş kopyalar kalır. Offline models are gone. The update deletes Diyalog 1.x and keeps translated copies.
- Bölünmüş cümleler birlikte çevrilir, değişkenler ve renk kodları korunur. Wrapped sentences are translated as one, variables and colour codes are preserved.
- Arkadaşla Oyna baştan yazıldı · Tek kod, TCP ve UDP, birden çok arkadaş, sunucusuz köprü. Eski kodlar çalışmaz. Play with a friend is now a direct bridge with one code for any single-port game. Older codes do not work.

## v1.5.3 · Linux
- Tek kurulum komutu. Kurucu hazır programı kullanır, mevcut kurulumu günceller, eksik paketleri listeler ve yarım kalan ilk kurulumu temizler. One install command that also updates, lists missing packages and removes a failed first installation.
- Çökmeden kalan kilit güncellemeyi engellemez. A lock left by a crash no longer blocks updates.
- Tam ekrana geçmek masaüstü temasını değiştirmez. Entering fullscreen no longer changes the desktop theme.
- Çevrilmiş kopya kaldırılırken dosyaları da çöpe taşınabilir. Removing a translated copy can also move its files to the trash.
- Proton kataloğu kurulumla gelen CachyOS sürümünü tanır. Yavaş bağlantıda indirme süresi 3 saate çıktı. The catalog recognizes the CachyOS build from the installer. Slow downloads may take up to 3 hours.
- Kısa oturumlar oyun süresine doğru eklenir. Short sessions count toward playtime.
- Adı eksik GOG oyunları klasör adıyla görünür. GOG games without a title use their folder name.
- Açılır listeler, onay kutuları ve sayı alanları temaya uyar. Themed lists, check boxes and number fields.
- Diyalog 1.4.1 · Uzatılmış kısa yanıtlar ve etiketlerin yanındaki satır sonları düzeltildi. Fixed stretched short replies and line breaks beside tags.

## v1.5.2 · Linux
- Çöp’te klasörü eksik kayıtlar tek tek veya topluca listeden kaldırılabilir. Trash can now forget missing folders individually or in bulk.
- Bulunmayan klasörler için Aç ve Geri yükle gizlenir. Erişilemeyen klasörler ve bağlantılar korunur. Open and Restore are hidden for missing folders. Unavailable paths and symlinks are skipped.

## v1.5.1 · Linux
- Filtreler yalnızca kütüphanedeki kaynakları gösterir. Source filters follow the visible library and disappear for a single source.
- Çöp’e sağ tıkla → Çöpü boşalt. Right-click Trash → Empty trash. One confirmation covers every eligible prefix and its saves.

## v1.5.0 · Linux
- Gizli sekmesi ve prefix görünürlüğü. Hide and restore shared prefixes across desktop search and fullscreen.
- Diyalog 1.4 · Oyun ve dil çiftine özel çevrimdışı sözlük, daha iyi kısa yanıtlar, menüler ve tuş ipuçları. Per-game offline phrase lists, improved short replies, menus and button prompts.
- Satır sonları ve yer tutucuların yanındaki noktalama düzeltildi. Fixed escaped line breaks and punctuation beside placeholders.
- Yarım kalan eklenti etkinleştirmesinde dosyalar yeniden doğrulanır. Interrupted patch activation can resume after every file is verified.

## v1.4.0 · Linux
- Diyalog 1.3 · Çevrimdışı bağlam, deyimler, argo ve kısa yanıtlar iyileştirildi. Improved offline context, idioms, slang and short replies.
- İsteğe bağlı Google Cloud Translation, DeepL API ve Crow/Mozhi. Optional online providers with per-run consent and character limits.
- Yeni çeviriler ayrı dosyalarla aynı prefixi kullanır. Translated cards share the original prefix. Back up shared saves before playing. Oynamadan önce ortak kayıtları yedekle.
- Arkadaşla Oyna · LAN adres seçimi, geri sayım ve yeniden deneme. Choose a LAN address and a session limit, then retry in the same window.

## v1.3.0 · Linux
- Sol menü ve bağımsız Diyalog güncellemeleri. Sidebar navigation and optional plugin updates that reuse the installed runtime.
- Diyalog 1.2.0 kısa yanıtlarda bağlamı kullanır. Short replies use local dialogue context and normalize common stretched words.
- Duraklat, devam et, ilerlemeyi sil ve yeni kopyalarda çeviriyi geri al. Resume saved blocks after a restart, discard pending jobs or undo a new translation.
- Godot açık metinleri ve uyumlu bağımsız PCK paketleri. Selected Godot text resources in loose files and standalone Godot 4 packs.

## v1.2.0 · Linux
- Sadeleştirilmiş arayüz ve sistem dili seçimi. Shorter UI copy and automatic language selection for Turkish, English, Japanese and Russian.
- Diyalog 1.1 ile Unity, Ren’Py RPC2 ve RPG Maker NW.js paketli metin desteği. Optional format update for recognized Unity dialogue fields, Ren’Py RPC2 scripts and RPG Maker NW.js packages.
- Mevcut modeller yeniden kullanılır. Reuses installed models and cleans up temporary staging on cancellation.

## v1.1.0 · Linux
- Eklentiler’den tek tıkla Diyalog kurulumu, paket doğrulaması ve yeniden başlatma. Optional one-click Diyalog download with digest verification, staged installation and restart.
- Dahili dil modelleri, Unity açık JSON/CSV ve Ren’Py açık diyalog desteği. Bundled offline models, loose Unity JSON/CSV and Ren’Py dialogue support. P2P works without Diyalog.
- Tek davet, iki ekranda sayı karşılaştırması ve ev sahibi onayı. Single-use invitation with number comparison and host approval. Two-code pairing remains available.
- Oyun profili seçimi, Minecraft Java ve deneysel Luanti UDP bağlantısı. Explicit profile selection, Minecraft Java and experimental framed Luanti UDP over TLS.
- Kart ayarlarında çeviri ilerlemesi ve isteğe bağlı başlatma. Live translation progress and opt-in launch in card settings.
- Diyalog eklentisiyle ayrı çevrilmiş kopya ve onaylı başlatma. Optional offline copy translation with launch confirmation.
- Minecraft Java için süreli LAN daveti. Optional paired Minecraft Java LAN session.
- Unicode arama ve kapak seçimi, açılır prefixler ve EXE önceliği. Unicode search, cover disambiguation, collapsible prefixes and EXE overrides.
- Proton güncellemeleri ayrı kurulur. İndirme iptali ve oturumla sınırlı durdurma. Side-by-side runner updates, cancellation and scoped shutdown.
- Kaynak filtreleri, Mods ve emülatör profilleri. Source filters, live themes, per-game settings and optional verified Linux melonDS 1.1 installation.
- Elle güncelleme ve yedek. Opt-in source upgrade with a backup via update.py.
- Linux’ta 17 sistem için adaptörler, SDL cihaz seçimi ve Nintendo düzeni. Linux adapters, per-model controller selection and Nintendo controls. PS4 is experimental.
- Klavye ve SDL gezinme profilleri. Fullscreen keyboard and controller mappings per title and device model.
- GBA ve Switch için yerel klasör desteği. Local folder indexing and single-path emulator launch.
- Steam, GOG ve Epic için salt okunur yerel keşif. Read-only Steam and Heroic discovery and client handoff.
- Windows x64 için ayrı Qt/SDL önizlemesi. Native EXE and client launch preview with a Windows CI workflow. Cross-build smoke passed under Wine. Native build and ZIP verification pending.
- Tam ekran, iki özgün tema, ses ve canlı önizleme. Fullscreen library, two themes, sound and live preview.
- EXE başına düz argümanlar, çalışma dizini, doğrulanan ortam adları, Proton anahtarları ve isteğe bağlı araçlar. Dört hazır şablon ve adlandırılmış kullanıcı profilleri. Eski format 1 kayıtları ek seçenek olmadan açılır.
- Per-EXE literal arguments, working directory, validated environment names, Proton switches and optional tools. Four presets and named snapshots. Existing format 1 entries keep their defaults.

## v1.0.0

[İlk genel sürüm / Initial public release](https://github.com/Niyaziutku/Mirrors/releases/tag/v1.0.0)
