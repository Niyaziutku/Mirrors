# Minecraft Java · LAN

[English](../README.md) · [Türkçe](../README.tr.md)

**main only.** Requires Python 3.11+ and the optional CachyOS package `python-cryptography` on both computers. Only use with someone you trust. Exchange both codes through a private channel that verifies who you are speaking to. A substituted invitation could direct you to a different host. Clear clipboard history afterwards.

1. Guest opens **Play with a friend → Join → Start session**. Send the pairing code to the host.
2. Host opens their world to LAN. In Mirrors choose **Host my world**, the host computer's private IPv4 address, and the port shown in Minecraft. Paste the guest code, start and return the invitation.
3. Guest pastes the invitation, accepts and uses the displayed loopback address in Minecraft **Direct Connection**. Keep both windows open. Closing either ends the active connection.

The helper uses a temporary TCP listener on the specified interface, a local loopback listener on the guest, and [TLS](https://docs.python.org/3/library/ssl.html) with temporary certificates bound to the exchanged codes. Pair within 10 minutes. One Java login connection lasts up to two hours. No relay, public IP, discovery, Bedrock, UDP, router changes or firewall configuration. Direct reachability is required. Mirrors cannot restrict other listeners opened independently by Minecraft. Check your LAN before sharing. Only loopback with a synthetic Java login was tested.

## Türkçe

**Yalnız main.** İki bilgisayarda Python 3.11+ ve CachyOS için isteğe bağlı `python-cryptography` paketi gerekir. Kodları kimliğini doğruladığın arkadaşınla özel bir kanaldan paylaş. Değiştirilen davet farklı bir kullanıcıya yönlendirebilir. Sonrasında pano geçmişini temizle.

1. Katılan kişi **Arkadaşla Oyna → Katıl → Oturumu başlat** ile kodunu ev sahibine gönderir.
2. Ev sahibi Minecraft dünyasını LAN’a açar. Mirrors’ta **Dünyamı paylaş** seçer, kendi yerel IPv4 adresini, oyunun gösterdiği portu ve gelen kodu girer. Oturumu başlatıp daveti arkadaşına iletir.
3. Katılan kişi daveti kabul eder ve gösterilen yerel adresi oyundaki **Doğrudan Bağlan** alanına girer. İki pencere de açık kalmalıdır. Birini kapatmak etkin bağlantıyı bitirir.

Mirrors seçilen arayüzde geçici TCP portu, katılımcıda yalnız yerel dinleyici ve iki koda bağlı geçici TLS sertifikaları kullanır. Eşleşme 10 dakika, tek Java bağlantısı en fazla iki saat sürer. Doğrudan erişim gerekir. Genel IP, röle, otomatik keşif, Bedrock ve UDP desteği yoktur. Güvenlik duvarı ve yönlendirici değişmez. Minecraft’ın kendi LAN erişimi ayrıca açık olabilir. Yalnızca aynı bilgisayarda temsili Java bağlantısıyla denendi.
