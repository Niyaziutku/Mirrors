// Mirrors bridge. One code links a friend to one game port. The code travels over stdin, never argv.
QPointer<QDialog> friendWindow;
void playTogether() {
    if (friendWindow) { friendWindow->show(); friendWindow->raise(); return; }
    auto d = new QDialog(this);
    friendWindow=d;
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(t("Arkadaşla Oyna","Play with a friend"));
    d->setMinimumWidth(500);
    auto l=vbox(d,24);
    l->addWidget(label(t("Arkadaşla Oyna","Play with a friend"),"h2"));
    auto pages=new QStackedWidget;
    l->addWidget(pages);
    auto page=[=]{
        auto w=new QWidget;
        pages->addWidget(w);
        return vbox(w,0);
    };
    auto text=[](Str s,Str name={}){
        auto w=label(s,"muted");
        w->setWordWrap(true);
        w->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if(!name.isEmpty()) w->setObjectName(name);
        return w;
    };

    // Choose a side
    auto home=page();
    auto hostBtn=button(t("Oyunu ben açıyorum","I am hosting"),[=]{pages->setCurrentIndex(1);},"primary");
    hostBtn->setObjectName("bridgeHost");
    auto joinBtn=button(t("Arkadaşıma katılıyorum","I am joining a friend"),[=]{pages->setCurrentIndex(2);});
    joinBtn->setObjectName("bridgeJoin");
    for(auto b:{hostBtn,joinBtn}) { b->setMinimumHeight(44); home->addWidget(b); }

    // Host
    auto host=page();
    host->addWidget(text(t("Oyunda dünyanı ağa aç, sonra listeden oyunu seç.","Open your world to LAN in the game, then pick the game here.")));
    auto game=new QComboBox;
    game->setObjectName("bridgeGame");
    game->setEditable(true);
    game->setInsertPolicy(QComboBox::NoInsert);
    game->lineEdit()->setPlaceholderText(t("Oyun portu, örneğin 25565","Game port, for example 25565"));
    auto scan=[=,this]{
        auto p=worker(8000);
        connect(d,&QDialog::finished,p,[this,p]{cancelWorker(p);});
        connect(p,&QProcess::finished,d,[=]{
            auto typed=game->currentIndex()<0?game->currentText():Str();
            game->clear();
            for(const auto &v:QJsonDocument::fromJson(p->readAllStandardOutput()).array()) {
                auto o=v.toObject();
                game->addItem(o["name"].toString()+" · "+Str::number(o["port"].toInt()),o["port"].toInt());
            }
            if(!typed.isEmpty() || !game->count()) { game->setCurrentIndex(-1); game->setEditText(typed); }
        });
        p->setStandardErrorFile(QProcess::nullDevice());
        p->start("/usr/bin/python3",{"-IB",root+"/bin/friend.py","ports"});
    };
    auto pick=line();
    pick->addWidget(game,1);
    auto rescan=button(t("Yenile","Refresh"),scan);
    pick->addWidget(rescan);
    host->addLayout(pick);
    auto invite=button(t("Davet kodu oluştur","Create invite code"),[]{},"primary");
    invite->setObjectName("bridgeInvite");
    host->addWidget(invite);
    auto code=new QLineEdit;
    code->setObjectName("bridgeCode");
    code->setReadOnly(true);
    auto copyCode=button(t("Kopyala","Copy"),[code]{QApplication::clipboard()->setText(code->text());});
    auto codeBox=new QWidget;
    auto codeRow=new QHBoxLayout(codeBox);
    codeRow->setContentsMargins(0,0,0,0);
    codeRow->addWidget(code,1);
    codeRow->addWidget(copyCode);
    codeBox->hide();
    host->addWidget(codeBox);
    auto hostStatus=text("","bridgeHostStatus");
    host->addWidget(hostStatus);
    auto wall=button(t("Güvenlik duvarında izin ver","Allow in firewall"),[]{});
    wall->hide();
    host->addWidget(wall);

    // Join
    auto join=page();
    auto input=new QLineEdit;
    input->setObjectName("bridgeInput");
    input->setMaxLength(1100);
    input->setPlaceholderText(t("Arkadaşının gönderdiği kodu yapıştır","Paste the code from your friend"));
    join->addWidget(input);
    auto connectBtn=button(t("Bağlan","Connect"),[]{},"primary");
    connectBtn->setObjectName("bridgeConnect");
    join->addWidget(connectBtn);
    auto address=label("","h2");
    address->setObjectName("bridgeAddress");
    address->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto addressBox=new QWidget;
    auto addressRow=new QHBoxLayout(addressBox);
    addressRow->setContentsMargins(0,0,0,0);
    addressRow->addWidget(address,1);
    addressRow->addWidget(button(t("Kopyala","Copy"),[address]{QApplication::clipboard()->setText(address->text());}));
    addressBox->hide();
    join->addWidget(addressBox);
    auto joinStatus=text("","bridgeJoinStatus");
    join->addWidget(joinStatus);
    // The stack does not follow wrapped text, so keep room for three lines.
    for(auto w:{hostStatus,joinStatus}) { w->setMinimumHeight(62); w->setAlignment(Qt::AlignTop); }

    auto foot=line();
    auto back=button(t("Geri","Back"),[]{},"bare");
    back->hide();
    foot->addWidget(back);
    foot->addStretch();
    auto close=button(t("Kapat","Close"),[d]{d->close();});
    foot->addWidget(close);
    l->addLayout(foot);

    auto session=std::make_shared<QPointer<QProcess>>();
    auto reset=[=]{
        codeBox->hide();
        addressBox->hide();
        wall->hide();
        for(QWidget *w:QList<QWidget*>{game,rescan,input}) w->setEnabled(true);
        invite->show();
        connectBtn->show();
        close->setText(t("Kapat","Close"));
    };
    connect(back,&QPushButton::clicked,d,[=,this]{
        if(*session) cancelWorker(*session);
        *session=nullptr;
        reset();
        hostStatus->clear();
        joinStatus->clear();
        pages->setCurrentIndex(0);
    });
    connect(pages,&QStackedWidget::currentChanged,d,[=](int i){
        back->setVisible(i>0);
        if(i==1) scan();
        if(i==2) {
            auto clip=QApplication::clipboard()->text().trimmed();
            if(input->text().isEmpty() && clip.startsWith("mirrors2.") && clip.size()<1100) input->setText(clip);
            input->setFocus();
        }
    });
    auto run=[=,this](J config,QLabel *status,std::function<void(J)> message){
        auto proc=worker(43200000);
        *session=proc;
        close->setText(t("Köprüyü kapat","Close bridge"));
        connect(d,&QDialog::finished,proc,[this,proc]{cancelWorker(proc);});
        connect(proc,&QProcess::started,d,[proc,config]{
            proc->write(QJsonDocument(config).toJson(QJsonDocument::Compact)+"\n");
        });
        connect(proc,&QProcess::readyReadStandardOutput,d,[=]{
            while(*session==proc && proc->canReadLine()) {
                auto msg=QJsonDocument::fromJson(proc->readLine()).object();
                if(msg.contains("error")) proc->setProperty("reason",msg["error"].toString());
                else message(msg);
            }
        });
        auto ended=[=]{
            if(*session!=proc) return;
            *session=nullptr;
            reset();
            auto reason=proc->property("reason").toString();
            status->setText(reason=="code" ? t("Kod eksik veya hatalı. Yeniden kopyala.","The code is incomplete or wrong. Copy it again.")
                : config["role"]=="host" ? t("Köprü açılamadı. Ağ bağlantını kontrol et.","Could not open the bridge. Check your network.")
                : proc->property("joined").toBool() ? t("Arkadaşının köprüsü kapandı.","Your friend closed the bridge.")
                : t("Arkadaşına ulaşılamadı. Köprüsü açık mı, güvenlik duvarında izin vermiş mi?",
                    "Could not reach your friend. Is their bridge open and allowed in the firewall?"));
        };
        connect(proc,&QProcess::finished,d,ended);
        connect(proc,&QProcess::errorOccurred,d,[=](auto e){if(e==QProcess::FailedToStart) ended();});
        proc->setStandardErrorFile(QProcess::nullDevice());
        proc->start("/usr/bin/python3",{"-IB",root+"/bin/friend.py"});
    };
    connect(invite,&QPushButton::clicked,d,[=,this]{
        bool ok=false;
        int port=game->currentIndex()>=0 && game->currentText()==game->itemText(game->currentIndex())
            ? game->currentData().toInt() : game->currentText().trimmed().toInt(&ok);
        if(port<1024 || port>65535) {
            hostStatus->setText(t("Listeden oyunu seç veya oyunun gösterdiği portu yaz.","Pick the game or type the port it shows."));
            return;
        }
        invite->hide();
        game->setEnabled(false);
        rescan->setEnabled(false);
        hostStatus->setText(t("Köprü açılıyor…","Opening bridge…"));
        J config{{"role","host"},{"port",port}};
#ifdef MIRRORS_TEST
        config["local"]=qEnvironmentVariableIsSet("MIRRORS_QA");
#endif
        run(config,hostStatus,[=,this](J msg){
            if(msg.contains("invite")) {
                code->setText(msg["invite"].toString());
                code->setCursorPosition(0);
                codeBox->show();
                hostStatus->setText(msg["internet"].toBool()
                    ? t("Kodu arkadaşına gönder. İnternetten veya aynı ağdan katılabilir. Bu pencere açık kalsın.",
                        "Send the code to your friend. They can join over the internet or your network. Keep this window open.")
                    : t("Kodu arkadaşına gönder. Şu an yalnızca aynı ağdan veya ortak VPN’den katılabilir. İnternet için modeminde UPnP’yi aç.",
                        "Send the code to your friend. They can only join from the same network or a shared VPN. Enable UPnP on your router for the internet."));
                wall->setVisible(msg["firewall"]=="ufw" && settings["bridgePort"].toInt()!=msg["port"].toInt());
                wall->setProperty("port",msg["port"].toInt());
            } else if(msg.contains("players")) {
                auto n=msg["players"].toInt();
                hostStatus->setText(n ? t("%1 arkadaş bağlı","%1 connected").arg(n) : t("Arkadaşın bekleniyor…","Waiting for your friend…"));
                if(n) wall->hide();
            } else if(msg.contains("closed"))
                hostStatus->setText(t("Oyun bu portta yanıt vermiyor. Dünyan hâlâ açık mı?","The game does not answer on this port. Is your world still open?"));
        });
    });
    connect(wall,&QPushButton::clicked,d,[=,this]{
        int port=wall->property("port").toInt();
        if(!confirm(wall->text(),t("Mirrors köprüsü için %1/tcp portuna gelen bağlantılara kalıcı olarak izin verilecek. Yalnızca davet kodu olanlar oyuna ulaşabilir.",
              "Incoming connections to port %1/tcp will be allowed permanently for the Mirrors bridge. Only people with an invite code can reach the game.").arg(port),
              t("İzin ver","Allow"))) return;
        auto p=worker(180000);
        wall->setEnabled(false);
        connect(p,&QProcess::finished,d,[=,this](int rc,QProcess::ExitStatus s){
            wall->setEnabled(true);
            if(rc || s!=QProcess::NormalExit) return;
            wall->hide();
            settings["bridgePort"]=port;
            commit();
        });
        p->start("/usr/bin/pkexec",{"/usr/bin/ufw","allow",Str::number(port)+"/tcp","comment","Mirrors"});
    });
    auto go=[=]{
        auto value=input->text().trimmed();
        if(!value.startsWith("mirrors2.")) {
            joinStatus->setText(value.startsWith("mirrors1.")
                ? t("Bu eski bir kod. Arkadaşın da Mirrors’ı güncellemeli.","This is an old code. Your friend needs to update Mirrors.")
                : t("mirrors2 ile başlayan kodu yapıştır.","Paste the code that starts with mirrors2."));
            return;
        }
        connectBtn->hide();
        input->setEnabled(false);
        joinStatus->setText(t("Bağlanıyor…","Connecting…"));
        run(J{{"role","guest"},{"code",value}},joinStatus,[=](J msg){
            if(msg.contains("connect") || msg.contains("back")) {
                if(*session) (*session)->setProperty("joined",true);
                if(msg.contains("connect")) address->setText(msg["connect"].toString());
                addressBox->show();
                joinStatus->setText(t("Bağlandın. Oyunda bu adrese gir. Bu pencere açık kalsın.","Connected. Join this address in the game. Keep this window open."));
            } else if(msg.contains("lost"))
                joinStatus->setText(t("Bağlantı koptu. Yeniden deneniyor…","Connection lost. Retrying…"));
        });
    };
    connect(connectBtn,&QPushButton::clicked,d,go);
    connect(input,&QLineEdit::returnPressed,d,go);
    d->show();
}
