// One selected local game session. Pairing data travels over stdin/stdout, never argv or the library.
QPointer<QDialog> friendWindow;
void playTogether() {
    if (friendWindow) { friendWindow->show(); friendWindow->raise(); return; }
    auto d = new QDialog(this);
    friendWindow=d;
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(t("Arkadaşla Oyna","Play with a friend"));
    d->setMinimumWidth(520);
    auto l=vbox(d);
    l->addWidget(label(t("Oyun profili   ·   LAN   ·   TLS 1.3","Game profile   ·   LAN   ·   TLS 1.3"),"h3"));
    auto game=new QComboBox;
    game->setObjectName("gameProfile");
    game->addItem(t("Oyun seç…","Select game…"),"");
    game->addItem("Minecraft Java   ·   TCP","java");
    game->addItem(t("Luanti   ·   UDP   ·   Deneysel","Luanti   ·   UDP   ·   Experimental"),"luanti");
    l->addWidget(game);
    auto info=label(t("Yalnızca güvendiğin arkadaşınla özel kanaldan paylaş. Katılan kişi önce eşleşme kodunu gönderir. Ev sahibi kendi LAN adresini ve oyunda gösterilen portu girer. Davet 10 dakika, tek bağlantı en fazla 2 saat geçerlidir. Bu pencereyi kapatmak oturumu bitirir.",
                      "Use a trusted private channel. The guest sends a pairing code first. The host enters their LAN address and the port shown by the game. Invite expires in 10 minutes. One connection, up to 2 hours. Close this window to end the session."),"muted");
    info->setWordWrap(true);
    l->addWidget(info);
    auto role=new QComboBox;
    role->addItems({t("Katıl","Join"),t("Dünyamı paylaş","Host my world")});
    l->addWidget(role);
    auto ip=new QLineEdit;
    ip->setPlaceholderText(t("Kendi LAN IPv4 adresin","Your LAN IPv4 address"));
    auto port=new QLineEdit;
    port->setPlaceholderText(t("Seçilen oyunun yerel portu","Selected game’s local port"));
    port->setValidator(new QIntValidator(1024,65535,port));
    for (auto f:{ip,port}) {
        l->addWidget(f);
        f->hide();
        connect(role,&QComboBox::currentIndexChanged,f,[f](int i){f->setVisible(i==1);});
    }
    auto input=new QLineEdit;
    input->setMaxLength(4096);
    input->setPlaceholderText(t("Arkadaşından gelen kod","Code from your friend"));
    l->addWidget(input);
    auto status=label(t("İki kişi de aynı oyunu seçmeli.","Both players must select the same game."),"muted");

    status->setWordWrap(true);
    l->addWidget(status);
    auto output=new QLineEdit;
    output->setReadOnly(true);
    l->addWidget(output);
    auto copy=button(t("Kodu kopyala","Copy code"),[output]{ output->selectAll(); output->copy(); });
    auto start=button(t("Oturumu başlat","Start session"),[]{},"primary");
    start->setEnabled(false);
    connect(game,&QComboBox::currentIndexChanged,start,[start](int i){start->setEnabled(i>0);});
    auto join=button(t("Daveti kabul et","Accept invitation"),[]{});
    join->hide();
    auto row=line();
    row->addWidget(copy);
    row->addWidget(start);
    row->addWidget(join);
    row->addWidget(button(t("Kapat","Close"),[d]{d->close();}));
    l->addLayout(row);
    connect(start,&QPushButton::clicked,d,[=,this]{
        bool host=role->currentIndex()==1;
        if (host && (!port->hasAcceptableInput() || ip->text().isEmpty() || input->text().isEmpty())) {
            status->setText(t("Adres, oyun portu ve eşleşme kodu gerekli.","Enter address, game port and pairing code."));
            return;
        }
        auto proc=worker(7900000);
        auto config=J{{"profile",game->currentData().toString()},{"role",host?"host":"guest"},{"ip",ip->text().trimmed()},
                      {"game",port->text().toInt()},{"peer",input->text().trimmed()}};
        game->setEnabled(false);
        role->setEnabled(false);
        start->hide();
        ip->setEnabled(false);
        port->setEnabled(false);
        input->clear();
        input->setEnabled(!host);
        connect(d,&QDialog::finished,proc,[this,proc]{cancelWorker(proc);});
        connect(proc,&QProcess::started,d,[proc,config]{
            proc->write(QJsonDocument(config).toJson(QJsonDocument::Compact)+"\n");
        });
        connect(join,&QPushButton::clicked,proc,[=]{
            auto code=input->text().trimmed();
            if (!code.startsWith("mirrors1.")) return;
            proc->write(QJsonDocument(QJsonArray{code}).toJson(QJsonDocument::Compact).mid(1).chopped(1)+"\n");
            join->hide();
            input->clear();
            input->setEnabled(false);
        });
        connect(proc,&QProcess::readyReadStandardOutput,d,[=]{
            while (proc->canReadLine()) {
                auto msg=QJsonDocument::fromJson(proc->readLine()).object();
                if(msg.contains("pair") || msg.contains("invite")) {
                    output->setText(msg[host?"invite":"pair"].toString());
                    join->setVisible(!host);
                    status->setText(host ? t("Daveti arkadaşına gönder.","Send this invitation to your friend.")
                                         : t("Kodu gönder. Gelen daveti üst alana yapıştır.","Share your code. Paste the invitation above."));
                } else if(msg.contains("connect")) {
                    output->setText(msg["connect"].toString());
                    status->setText(game->currentData()=="luanti"
                        ? t("Luanti’de adres ve portu ayrı gir. LAN keşfi yok.","Enter address and port separately in Luanti. No LAN discovery.")
                        : t("Oyunda Doğrudan Bağlan alanına bu adresi gir.","Enter this address in Direct Connection."));
                } else if(msg.contains("active")) {
                    status->setText(t("Oyun bağlantısı etkin.","Game session active."));
                    output->clear();
                } else if (msg.contains("error")) proc->setProperty("failed",true);
            }
        });
        connect(proc,&QProcess::finished,d,[=](int rc){
            join->hide();
            output->clear();
            status->setText(rc || proc->property("failed").toBool()
                ? t("Bağlanamadı. Kodu, süreyi, LAN erişimini ve python-cryptography paketini kontrol et.",
                    "Connection failed. Check code, expiry, LAN access and python-cryptography.")
                : t("Oturum bitti.","Session ended."));
        });
        proc->setStandardErrorFile(QProcess::nullDevice());
        proc->start("/usr/bin/python3",{"-IB",root+"/bin/friend.py"});
    });
    d->show();
}
