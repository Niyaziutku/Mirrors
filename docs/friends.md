# Play with a friend · Arkadaşla Oyna

[English](../README.md) · [Türkçe](#türkçe)

Mirrors opens a direct, encrypted bridge between two computers. There is no server in between, no account and no VPN to set up. It works with games that let a friend join by address and use one port, such as Minecraft Java, Terraria or Luanti.

### Host

The first time, choose a nickname and, if you like, a picture. Without a picture you get a coloured one with your initial. **Change** at the top edits both.

1. Open your world to LAN in the game, or start its server.
2. In Mirrors choose **Play with a friend → I am hosting**. Pick the game from the list, or type the port the game shows.
3. Press **Create invite code**, copy the code and send it privately. Keep the window open.

If Mirrors shows **Allow in firewall**, press it once. It opens one TCP port in `ufw` for the bridge and asks for your password. **Remove firewall permission** on the first page takes it back.

### Join

1. Choose **Play with a friend → I am joining a friend**, paste the code and press **Connect**.
2. In the game, join the address Mirrors shows. Keep the window open.

More than one friend can use the same code. Closing the host window ends the bridge for everyone and makes the code useless. The bridge also ends when Mirrors closes or crashes, and two minutes after the game closes.

### Lobby

Everyone sees who is in, up to 15 guests.

- **Kick** cuts the connection at once. The person can come back with the code.
- **Ban** also keeps them out until the bridge closes, even with the code. The host can press **Unban**.
- **Make admin** lets a guest kick and ban other guests. Admins cannot touch the host or another admin.

These roles belong to the Mirrors lobby. They do not give operator rights inside the game. A ban recognizes the person’s Mirrors profile and internet address. Someone who changes both could return with the code, so close the bridge and send a new code if needed.

### If it does not connect

- Every computer needs Mirrors 1.6.1 or newer. Older codes do not work.
- Over the internet, the host’s router must support UPnP. Mirrors asks it to open a port and closes it again at the end. The host window says whether friends can join over the internet.
- Some providers share one public address between customers (CGNAT). The bridge then works only on the same network or a shared VPN such as Tailscale. The other player can also try hosting.
- Games that need official matchmaking, several ports or LAN discovery alone are not supported.

### Security

Traffic uses TLS 1.3. The code contains the host’s addresses, a certificate fingerprint and a random key, so only someone with the code can reach the game. Share it only with people you trust, because the game sees them as local players. The bridge reaches only the port you picked. It cannot share files or run commands. Your nickname and picture go to the people in the lobby.

Tested with simulated TCP and UDP games on one computer. Real games over the internet depend on your network.

## Türkçe

Mirrors iki bilgisayar arasında doğrudan ve şifreli bir köprü kurar. Arada sunucu yoktur, hesap veya VPN kurulumu gerekmez. Arkadaşının adresle katılabildiği ve tek port kullanan oyunlarda çalışır. Örneğin Minecraft Java, Terraria veya Luanti.

### Oyunu açan

İlk girişte takma adını ve istersen resmini seç. Resim seçmezsen baş harfinle renkli bir resim verilir. İkisini de üstteki **Değiştir** ile değiştirirsin.

1. Oyunda dünyanı ağa aç veya oyunun sunucusunu başlat.
2. Mirrors’ta **Arkadaşla Oyna → Oyunu ben açıyorum** seç. Oyunu listeden işaretle ya da oyunun gösterdiği portu yaz.
3. **Davet kodu oluştur**’a bas, kodu kopyala ve arkadaşına özelden gönder. Pencereyi açık tut.

**Güvenlik duvarında izin ver** düğmesi çıkarsa bir kez bas. `ufw` üzerinde köprü için tek bir TCP portu açar ve parolanı sorar. İlk sayfadaki **Güvenlik duvarı iznini kaldır** bu izni geri alır.

### Katılan

1. **Arkadaşla Oyna → Arkadaşıma katılıyorum** seç, kodu yapıştır ve **Bağlan**’a bas.
2. Oyunda Mirrors’ın gösterdiği adrese gir. Pencereyi açık tut.

Aynı kodu birden fazla arkadaşın kullanabilir. Oyunu açan pencereyi kapatınca köprü herkes için biter ve kod geçersiz olur. Mirrors kapanırsa veya çökerse köprü de kapanır. Oyun kapanırsa iki dakika sonra kapanır.

### Lobi

Herkes lobide kimlerin olduğunu görür. En çok 15 misafir girebilir.

- **At** bağlantıyı hemen keser. Atılan kişi kodla geri gelebilir.
- **Banla** kişiyi köprü kapanana kadar dışarıda tutar, kodu olsa da giremez. Oyunu açan **Banı kaldır** diyebilir.
- **Admin yap** bir misafire diğer misafirleri atma ve banlama yetkisi verir. Adminler oyunu açana ve diğer adminlere dokunamaz.

Bu yetkiler Mirrors lobisi içindir, oyunun içinde yönetici yapmaz. Ban, kişiyi Mirrors profili ve internet adresinden tanır. İkisini de değiştiren biri kodla dönebilir. Öyle olursa köprüyü kapatıp yeni kod gönder.

### Bağlanmıyorsa

- Bütün bilgisayarlarda Mirrors 1.6.1 veya üstü gerekir. Eski kodlar çalışmaz.
- İnternet üzerinden oynamak için oyunu açanın modeminde UPnP açık olmalı. Mirrors modemden geçici bir port ister ve sonunda kapatır. Pencere, internetten katılmanın mümkün olup olmadığını yazar.
- Bazı internet sağlayıcıları tek adresi birçok müşteriye verir (CGNAT). Bu durumda köprü yalnızca aynı ağda veya Tailscale gibi ortak bir VPN’de çalışır. Oyunu diğer kişinin açmasını da deneyebilirsiniz.
- Resmî eşleştirme isteyen, birden çok port kullanan veya yalnızca LAN keşfiyle bulunan oyunlar desteklenmez.

### Güvenlik

Trafik TLS 1.3 ile şifrelenir. Kodda oyunu açanın adresleri, sertifika parmak izi ve rastgele bir anahtar bulunur. Oyuna yalnızca kodu bilenler ulaşabilir. Oyun onları yerel oyuncu gibi gördüğü için kodu yalnızca güvendiğin kişilere ver. Köprü sadece seçtiğin porta ulaşır. Dosya paylaşmaz, komut çalıştırmaz. Takma adın ve resmin lobidekilere gönderilir.

Aynı bilgisayarda temsili TCP ve UDP oyunlarıyla sınandı. İnternet üzerinden gerçek oyunlarda sonuç ağına bağlıdır.
