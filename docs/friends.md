# Play with a friend · Arkadaşla Oyna

[English](../README.md) · [Türkçe](#türkçe)

**Linux main only.** Both computers need the current source build, Python 3.11+ and `python-cryptography`. Use a trusted, private channel to exchange the two codes. A substituted invite could connect you to a different host. Clear your clipboard history afterwards.

| Game | Join method | Verification |
| --- | --- | --- |
| Minecraft Java | Direct Connection to the displayed address and port. One TCP login handshake. | Synthetic Java login and duplex traffic on loopback |
| Luanti (experimental) | Enter the displayed address and port separately. Local UDP datagrams with [MTP headers](https://github.com/luanti-org/luanti/blob/master/src/network/mtp/internal.h) are length-framed over TLS/TCP. | Simulated UDP endpoints on loopback. Latency may increase. No live game test. |
| Bedrock, arbitrary TCP/UDP, emulator netplay, broadcast-only games | No profile or LAN discovery emulation | Unsupported |
| Games requiring official matchmaking or a relay | Use the official service | Unsupported |

1. Both players open **Play with a friend** and select the same profile. The guest chooses **Join → Start session** and sends the pairing code.
2. The host starts the game’s LAN world or local server. It must accept connections on loopback. Choose **Host my world**, enter the host computer’s private IPv4 address and the game port (1024–65535). Paste the guest code. Start the session and send the resulting invite back.
3. The guest pastes the invitation, accepts it and joins using the displayed loopback endpoint. Keep both Mirrors windows open. Close either session window to disconnect.

Pair within 10 minutes. One connection lasts up to two hours. Luanti ends after 90 seconds without traffic in either direction. Mirrors accepts one local game endpoint and forwards to one host-selected loopback port. Peers authenticate with temporary certificates over [TLS 1.3](https://docs.python.org/3/library/ssl.html). The port must belong to the chosen game. Mirrors checks packet headers but cannot identify the process behind a port. Use a trusted guest because the host game sees a local connection.

Only directly reachable private IPv4 addresses and loopback are accepted. The temporary TCP listener must already be reachable. NAT, CGNAT, client isolation and firewalls can prevent pairing. No rendezvous, relay, VPN, file sharing, remote commands, UPnP or firewall changes. Check any independent LAN listener or permissions enabled by the game itself.

## Türkçe

**Yalnız Linux main.** İki bilgisayarda da güncel kaynak derlemesi, Python 3.11+ ve `python-cryptography` gerekir. Kodları kimliğini doğruladığın arkadaşınla özel bir kanaldan paylaş. Değiştirilen davet başka bir kullanıcıya yönlendirebilir. Pano geçmişini temizle.

| Oyun | Katılım | Doğrulama |
| --- | --- | --- |
| Minecraft Java | Doğrudan Bağlan alanına gösterilen adres ve portu gir. Tek TCP oturumu. | Aynı bilgisayarda temsili Java girişi ve çift yönlü trafik |
| Luanti (deneysel) | Adres ve portu ayrı gir. MTP başlıklı yerel UDP paketleri TLS/TCP üzerinden taşınır. | Aynı bilgisayarda sahte UDP uçları. Gecikme artabilir. Gerçek oyun denenmedi. |
| Bedrock, genel TCP/UDP, emülatör netplay, yalnız LAN yayını ile bulunan oyunlar | Profil veya LAN keşif taklidi yok | Desteklenmiyor |
| Resmî eşleştirme veya röle isteyen oyunlar | Oyunun kendi hizmetini kullan | Desteklenmiyor |

1. İki oyuncu da **Arkadaşla Oyna** altında aynı profili seçer. Katılan kişi **Katıl → Oturumu başlat** ile kodunu ev sahibine gönderir.
2. Ev sahibi oyunda LAN dünyası veya yerel sunucu açar. Oyun aynı bilgisayardan 127.0.0.1 üzerinden bağlantı kabul etmelidir. **Dünyamı paylaş** seçer, kendi özel IPv4 adresini, oyun portunu (1024–65535) ve gelen kodu girer. Oturumu başlatıp daveti arkadaşına iletir.
3. Katılan kişi daveti kabul eder ve gösterilen yerel adresi oyunda kullanır. İki pencereyi de açık tut. Oturum pencerelerinden birini kapatmak bağlantıyı bitirir.

Eşleşme 10 dakika, tek bağlantı en fazla iki saat geçerlidir. Luanti’de yönlerden birinde 90 saniye trafik olmazsa bağlantı sonlanır. Geçici sertifikalarla karşılıklı TLS 1.3 doğrulaması yapılır. Yalnız seçili oyun portunu gir. Mirrors paket başlıklarını kontrol eder, portu hangi işlemin kullandığını doğrulayamaz. Oyun bağlantıyı yerel gördüğünden yalnız güvendiğin kişileri davet et.

Doğrudan erişilebilir özel IPv4 adresleri ve aynı bilgisayar desteklenir. Geçici TCP portuna erişim gerekir. NAT, CGNAT, cihaz yalıtımı veya güvenlik duvarı bağlantıyı engelleyebilir. Aracı servis, röle, VPN, dosya paylaşımı, uzaktan komut, UPnP veya güvenlik duvarı değişikliği yoktur. Oyunun kendi LAN erişimini ve izinlerini ayrıca kontrol et.
