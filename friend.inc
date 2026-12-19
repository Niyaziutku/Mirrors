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
    auto method=new QComboBox;
    method->setObjectName("inviteMode");
    method->addItem(t("Tek davet · Ev sahibi onaylar","Single invite · Host approval"),"single");
    method->addItem(t("İki kod · Önceden eşleştir","Two codes · Pair first"),"paired");
    l->addWidget(method);
    auto info=label(t("Yalnız güvendiğin kişiyle özel kanaldan paylaş. Aynı profil ve doğrudan erişim gerekir. Davet 10 dakika, oyun en fazla 2 saat geçerlidir. Pencereyi kapatınca bağlantı kesilir.",
                      "Share privately with a trusted friend. Both need the same profile and direct reachability. Pair within 10 minutes and play up to 2 hours. Close this window to disconnect."),"muted");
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
    auto configure=[=]{
        bool single=method->currentIndex()==0;
        bool host=role->currentIndex()==1;
        start->setEnabled(game->currentIndex()>0);
        input->setVisible(!(single && host));
        input->setEnabled(host || single);
        input->clear();
        start->setText(host ? t("Davet oluştur","Create invite")
                            : single ? t("Katılma isteği gönder","Request to join") : t("Kod oluştur","Generate code"));
        if (single)
            status->setText(host ? t("Kendi LAN adresini ve yalnızca oyun portunu gir.","Enter your LAN address and only the game port.")
                                 : t("Ev sahibinden gelen daveti yapıştır.","Paste the invitation from the host."));
        else
            status->setText(host ? t("Katılımcının eşleşme kodunu gir.","Enter the guest pairing code.")
                                 : t("Önce kodunu ev sahibine gönder.","Send your code to the host first."));
    };
    for(auto field:{role,method,game})
        connect(field,&QComboBox::currentIndexChanged,d,configure);
    configure();
    auto approve=button(t("Sayılar aynı · İzin ver","Numbers match · Allow"),[]{});
    approve->setObjectName("approveGuest");
    approve->setAutoDefault(false);
    approve->hide();
    auto join=button(t("Daveti kabul et","Accept invitation"),[]{});
    join->hide();
    auto row=line();
    row->addWidget(copy);
    row->addWidget(start);
    row->addWidget(join);
    row->addWidget(approve);
    row->addWidget(button(t("Kapat","Close"),[d]{d->close();}));
    l->addLayout(row);
    connect(start,&QPushButton::clicked,d,[=,this]{
        bool host=role->currentIndex()==1;
        bool single=method->currentIndex()==0;
        if (host && (!port->hasAcceptableInput() || ip->text().isEmpty())) {
            status->setText(t("LAN adresini ve oyun portunu kontrol et.","Check your LAN address and game port."));
            return;
        }
        if ((single!=host) && !input->text().trimmed().startsWith("mirrors1.")) {
            status->setText(t("Geçerli bir kod gir.","Enter a valid code."));
            return;
        }
        method->setEnabled(false);
        status->setText(t("Bağlantı hazırlanıyor…","Preparing session…"));
        auto proc=worker(7900000);
        auto config=J{{"mode",method->currentData().toString()},{"profile",game->currentData().toString()},{"role",host?"host":"guest"},{"ip",ip->text().trimmed()},
                      {"game",port->text().toInt()},{"peer",input->text().trimmed()}};
        game->setEnabled(false);
        role->setEnabled(false);
        start->hide();
        ip->setEnabled(false);
        port->setEnabled(false);
        input->clear();
        input->setEnabled(!host && !single);
        connect(approve,&QPushButton::clicked,proc,[=]{
            if (!host || !single || !approve->isVisible()) return;
            proc->write(QJsonDocument(J{{"approve",approve->property("digits").toString()}})
                        .toJson(QJsonDocument::Compact)+"\n");
            approve->hide();
        });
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
                } else if(msg.contains("check")) {
                    auto digits=msg["check"].toString();
                    output->clear();
                    copy->hide();
                    approve->setProperty("digits",digits);
                    approve->setVisible(host);
                    status->setText((host
                        ? t("Arkadaşınla %1 sayısını karşılaştır. Yalnız eşleşirse izin ver.",
                            "Compare %1 with your friend. Allow only if it matches.")
                        : t("Ev sahibiyle %1 sayısını karşılaştır. Eşleşmiyorsa kapat.",
                            "Compare %1 with the host. Close if different.")).arg(digits));
                } else if(msg.contains("approved")) {
                    status->setText(t("Onaylandı. Oyuncu bekleniyor…","Approved. Waiting for player…"));
                } else if(msg.contains("connect")) {
                    copy->show();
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
            approve->hide();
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
