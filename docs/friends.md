# Play with a friend · Arkadaşla Oyna

[English](../README.md) · [Türkçe](#türkçe)

**Linux.** Both computers need compatible versions of Mirrors, Python 3.11+ and `python-cryptography`. Use a trusted, private channel to share invitations. A substituted invite could connect you to a different host. Clear your clipboard history afterwards.

| Game | Join method | Verification |
| --- | --- | --- |
| Minecraft Java | Direct Connection to the displayed address and port. One TCP login handshake. | Synthetic Java login and duplex traffic on loopback |
| Luanti (experimental) | Enter the displayed address and port separately. Local UDP datagrams with [MTP headers](https://github.com/luanti-org/luanti/blob/master/src/network/mtp/internal.h) are length-framed over TLS/TCP. | Simulated UDP endpoints on loopback. Latency may increase. No live game test. |
| Bedrock, arbitrary TCP/UDP, emulator netplay, broadcast-only games | No profile or LAN discovery emulation | Unsupported |
| Games requiring official matchmaking or a relay | Use the official service | Unsupported |

### Single invite

1. Open **Play with a friend**, choose the same profile on both computers and keep **Single invite** selected. The host starts a LAN world or game server that accepts local loopback connections.
2. Select **Host my world**. Select a local private IPv4 interface and enter the game’s port (1024–65535). Choose **Create invite** and privately send the copied code to the guest. Anyone holding this code can request a session.
3. The guest selects **Join**, pastes the code and chooses **Request to join**. Compare the six digits on both screens over a trusted voice or chat channel. Only the host clicks **Numbers match · Allow**. If the numbers differ or the request is unexpected, close the window and discard the invitation.
4. The guest enters the displayed loopback address in the game. Keep both windows open. Close either session window to disconnect.

The temporary invitation contains the endpoint, profile, expiry, server certificate and a random one-use ticket. The guest checks the server certificate before sending the ticket and their public certificate. The host accepts one request and must approve it before game forwarding. The helper reuses its temporary TCP port for mutually authenticated TLS. The six digits are for comparison only. Neither player needs to type them.

**Two codes** is still available. The guest chooses **Generate code** and sends the pairing code first. The host enters it along with the address and port and returns the invitation. The guest pastes the invitation and accepts.

Pair within 10 minutes. Each player selects a local 15, 30, 60 or 120 minute limit. The earlier cutoff ends play. The countdown shows your local limit. After disconnecting, create a new invitation in the same window. Local test (127.0.0.1) works on one computer only. Luanti ends after 90 seconds without traffic in either direction. Mirrors accepts one local game endpoint and forwards to one host-selected loopback port. Peers authenticate with temporary certificates over [TLS 1.3](https://docs.python.org/3/library/ssl.html). The port must belong to the chosen game. Mirrors checks packet headers but cannot identify the process behind a port. Use a trusted guest because the host game sees a local connection.

Only directly reachable private IPv4 addresses and loopback are accepted. The temporary TCP listener must already be reachable. NAT, CGNAT, client isolation and firewalls can prevent pairing. No rendezvous, relay, VPN, file sharing, remote commands, UPnP or firewall changes. Check any independent LAN listener or permissions enabled by the game itself.

## Türkçe

**Linux.** İki bilgisayarda da uyumlu Mirrors sürümleri, Python 3.11+ ve `python-cryptography` gerekir. Kodları kimliğini doğruladığın arkadaşınla özel bir kanaldan paylaş. Değiştirilen davet başka bir kullanıcıya yönlendirebilir. Pano geçmişini temizle.

| Oyun | Katılım | Doğrulama |
| --- | --- | --- |
| Minecraft Java | Doğrudan Bağlan alanına gösterilen adres ve portu gir. Tek TCP oturumu. | Aynı bilgisayarda temsili Java girişi ve çift yönlü trafik |
| Luanti (deneysel) | Adres ve portu ayrı gir. MTP başlıklı yerel UDP paketleri TLS/TCP üzerinden taşınır. | Aynı bilgisayarda sahte UDP uçları. Gecikme artabilir. Gerçek oyun denenmedi. |
| Bedrock, genel TCP/UDP, emülatör netplay, yalnız LAN yayını ile bulunan oyunlar | Profil veya LAN keşif taklidi yok | Desteklenmiyor |
| Resmî eşleştirme veya röle isteyen oyunlar | Oyunun kendi hizmetini kullan | Desteklenmiyor |

### Tek davet

1. İki oyuncu da **Arkadaşla Oyna** bölümünde aynı oyun profilini ve **Tek davet** yöntemini seçer. Ev sahibi yerel bağlantı kabul eden LAN dünyasını veya oyun sunucusunu başlatır.
2. Ev sahibi **Dünyamı paylaş** seçer, listeden kendi özel IPv4 adresini seçer ve yalnızca oyun portunu (1024–65535) girer. **Davet oluştur** ile alınan kodu özel kanaldan arkadaşına gönderir. Kodu alan herkes katılım isteği gönderebilir.
3. Katılan kişi **Katıl** seçer, daveti yapıştırır ve **Katılma isteği gönder** düğmesine basar. Güvendiğiniz bir sesli görüşmede veya sohbette iki ekrandaki altı haneyi karşılaştırın. Yalnız ev sahibi **Sayılar aynı · İzin ver** düğmesine basar. Sayılar farklıysa veya beklenmedik bir istek gelirse pencereyi kapatın ve daveti kullanmayın.
4. Katılan kişi oyuna ekrandaki yerel adresi girer. İki pencereyi de açık tutun. Oturum pencerelerinden birini kapatmak bağlantıyı bitirir.

Davet geçici adres, profil, süre, sunucu sertifikası ve tek kullanımlık rastgele erişim bilgisi içerir. Konuk, bu bilgiyi ve açık sertifikasını göndermeden önce sunucu sertifikasını doğrular. Ev sahibi tek istek alır. Oyun trafiği onaydan sonra aynı geçici TCP portunda karşılıklı TLS doğrulamasıyla başlar. Altı hane yalnızca karşılaştırılır.

**İki kod** hâlâ kullanılabilir. Katılan kişi **Kod oluştur** ile önce kendi eşleşme kodunu gönderir. Ev sahibi kodu, adresi ve portu girerek daveti oluşturur. Katılan kişi daveti yapıştırıp kabul eder.

Eşleşme 10 dakika geçerlidir. İki oyuncu da kendi oturum sınırını 15, 30, 60 veya 120 dakika olarak seçer. İlk dolan süre bağlantıyı bitirir. Geri sayım yerel sınırını gösterir. Bağlantı bitince aynı pencereden yeni davet oluşturabilirsin. Yerel test (127.0.0.1) yalnız aynı bilgisayarda çalışır. Luanti’de yönlerden birinde 90 saniye trafik olmazsa bağlantı sonlanır. Geçici sertifikalarla karşılıklı TLS 1.3 doğrulaması yapılır. Yalnız seçili oyun portunu gir. Mirrors paket başlıklarını kontrol eder, portu hangi işlemin kullandığını doğrulayamaz. Oyun bağlantıyı yerel gördüğünden yalnız güvendiğin kişileri davet et.

Doğrudan erişilebilir özel IPv4 adresleri ve aynı bilgisayar desteklenir. Geçici TCP portuna erişim gerekir. NAT, CGNAT, cihaz yalıtımı veya güvenlik duvarı bağlantıyı engelleyebilir. Aracı servis, röle, VPN, dosya paylaşımı, uzaktan komut, UPnP veya güvenlik duvarı değişikliği yoktur. Oyunun kendi LAN erişimini ve izinlerini ayrıca kontrol et.
