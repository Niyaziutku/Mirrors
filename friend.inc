// Mirrors bridge. One code links friends to one game port. The code travels over stdin, never argv.
QPointer<QDialog> friendWindow;
static constexpr int faceSize=64;
static QPixmap face(Str name, Str picture, int size) {
    // Pictures travel as raw pixels, so no image decoder ever reads data from a stranger.
    auto raw=QByteArray::fromBase64(picture.toLatin1());
    qreal scale=qApp->devicePixelRatio();
    QPixmap px(QSize(size,size)*scale);
    px.setDevicePixelRatio(scale);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    QPainterPath circle;
    circle.addEllipse(QRectF(0,0,size,size));
    p.setClipPath(circle);
    if(raw.size()==faceSize*faceSize*3) {
        QImage image(reinterpret_cast<const uchar *>(raw.constData()),faceSize,faceSize,faceSize*3,QImage::Format_RGB888);
        p.drawImage(QRectF(0,0,size,size),image);
    } else {
        uint seed=0;
        for(auto c:name) seed=seed*31+c.unicode();
        p.fillPath(circle,QColor::fromHsv(int(seed%360),120,150));
        auto f=p.font();
        f.setPixelSize(size*45/100);
        f.setBold(true);
        p.setFont(f);
        p.setPen(Qt::white);
        auto first=name.isEmpty() ? Str("?") : name.left(name.at(0).isHighSurrogate()?2:1).toUpper();
        p.drawText(QRectF(0,0,size,size),Qt::AlignCenter,first);
    }
    return px;
}
static Str readFace(Str path) {
    QImageReader reader(path);
    auto size=reader.size();
    if(!size.isValid() || size.width()>18000 || size.height()>18000) return {};
    reader.setAutoTransform(true);
    auto image=reader.read();
    if(image.isNull()) return {};
    int side=qMin(image.width(),image.height());
    image=image.copy((image.width()-side)/2,(image.height()-side)/2,side,side)
        .scaled(faceSize,faceSize,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    QImage flat(faceSize,faceSize,QImage::Format_RGB888);
    flat.fill(QColor("#202835"));
    QPainter p(&flat);
    p.drawImage(0,0,image);
    p.end();
    QByteArray raw;
    for(int y=0;y<faceSize;y++) raw.append(reinterpret_cast<const char *>(flat.constScanLine(y)),faceSize*3);
    return raw.toBase64();
}
void playTogether() {
    if (friendWindow) { friendWindow->show(); friendWindow->raise(); return; }
    auto d = new QDialog(this);
    friendWindow=d;
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(t("Arkadaşla Oyna","Play with a friend"));
    d->setMinimumWidth(580);
    auto l=vbox(d,24);
    auto fit=[d]{
        QTimer::singleShot(0,d,[d]{
            auto box=d->layout();
            box->activate();
            int width=qMax(d->width(),580);
            d->resize(width,box->hasHeightForWidth()?box->totalHeightForWidth(width):box->totalSizeHint().height());
        });
    };
    // "part" names a widget for tests. The object name stays free for its style.
    auto part=[](auto w,const char *name){w->setProperty("part",name); return w;};
    auto top=line();
    top->addWidget(label(t("Arkadaşla Oyna","Play with a friend"),"h2"));
    top->addStretch();
    auto meFace=new QLabel;
    auto meName=label("");
    auto edit=button(t("Değiştir","Change"),[]{},"bare");
    auto meBox=new QWidget;
    auto meRow=new QHBoxLayout(meBox);
    meRow->setContentsMargins(0,0,0,0);
    for(QWidget *w:QList<QWidget*>{meFace,meName,edit}) meRow->addWidget(w);
    top->addWidget(meBox);
    l->addLayout(top);
    auto pages=std::make_shared<QList<QWidget*>>();
    auto page=[=]{
        auto w=new QWidget;
        w->hide();
        l->addWidget(w);
        pages->append(w);
        return vbox(w,0);
    };
    auto text=[](Str s){
        auto w=label(s,"muted");
        w->setWordWrap(true);
        w->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return w;
    };

    // Who are you
    auto who=page();
    who->addWidget(text(t("Arkadaşların seni nasıl görsün?","How should your friends see you?")));
    auto picture=std::make_shared<Str>();
    auto big=new QLabel;
    auto nick=part(new QLineEdit,"nick");
    nick->setMaxLength(24);
    nick->setPlaceholderText(t("Takma adın","Your nickname"));
    auto drop=button(t("Resmi kaldır","Remove picture"),[]{},"bare");
    auto paint=[=]{
        big->setPixmap(face(nick->text().trimmed(),*picture,84));
        drop->setVisible(!picture->isEmpty());
    };
    connect(nick,&QLineEdit::textChanged,d,paint);
    connect(drop,&QPushButton::clicked,d,[=]{picture->clear(); paint();});
    auto choose=button(t("Resim seç","Choose picture"),[=,this]{
        auto file=QFileDialog::getOpenFileName(d,t("Resim seç","Choose picture"),
            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
            t("Resimler","Images")+" (*.png *.jpg *.jpeg *.webp *.bmp *.gif)");
        if(file.isEmpty()) return;
        auto data=readFace(file);
        if(data.isEmpty()) { error(t("Bu resim açılamadı.","Could not open this picture.")); return; }
        *picture=data;
        paint();
    });
    auto whoRow=line();
    whoRow->setSpacing(18);
    whoRow->addWidget(big);
    auto whoSide=new QVBoxLayout;
    whoSide->addWidget(nick);
    auto whoButtons=line();
    whoButtons->addWidget(choose);
    whoButtons->addWidget(drop);
    whoButtons->addStretch();
    whoSide->addLayout(whoButtons);
    whoRow->addLayout(whoSide,1);
    who->addLayout(whoRow);
    auto keep=part(button(t("Devam","Continue"),[]{},"primary"),"keep");
    who->addWidget(keep);

    // Choose a side
    auto home=page();
    auto hostBtn=part(button(t("Oyunu ben açıyorum","I am hosting"),[]{},"primary"),"host");
    auto joinBtn=part(button(t("Arkadaşıma katılıyorum","I am joining a friend"),[]{}),"join");
    auto shareBtn=part(button(t("Remote Play · Oyun bende","Remote Play · I have the game"),[]{}),"share");
    for(auto b:{hostBtn,joinBtn,shareBtn}) { b->setMinimumHeight(44); home->addWidget(b); }
    shareBtn->setVisible(feature("remote"));
    auto unwall=button(t("Güvenlik duvarı iznini kaldır","Remove firewall permission"),[]{},"bare");
    home->addWidget(unwall,0,Qt::AlignLeft);

    // Host
    auto host=page();
    host->addWidget(text(t("Oyunda dünyanı ağa aç, sonra listeden oyunu seç.","Open your world to LAN in the game, then pick the game here.")));
    auto game=part(new QComboBox,"game");
    game->setEditable(true);
    game->setInsertPolicy(QComboBox::NoInsert);
    game->lineEdit()->setPlaceholderText(t("Oyun portu, örneğin 25565","Game port, for example 25565"));
    auto pick=line();
    pick->addWidget(game,1);
    auto rescan=button(t("Yenile","Refresh"),[]{});
    pick->addWidget(rescan);
    host->addLayout(pick);
    auto invite=part(button(t("Davet kodu oluştur","Create invite code"),[]{},"primary"),"invite");
    host->addWidget(invite);
    auto code=part(new QLineEdit,"code");
    code->setReadOnly(true);
    auto codeBox=new QWidget;
    auto codeRow=new QHBoxLayout(codeBox);
    codeRow->setContentsMargins(0,0,0,0);
    codeRow->addWidget(code,1);
    codeRow->addWidget(button(t("Kopyala","Copy"),[code]{QApplication::clipboard()->setText(code->text());}));
    codeBox->hide();
    host->addWidget(codeBox);
    auto wall=button(t("Güvenlik duvarında izin ver","Allow in firewall"),[]{});
    wall->hide();
    host->addWidget(wall);

    // Join
    auto join=page();
    auto input=part(new QLineEdit,"input");
    input->setMaxLength(1100);
    input->setPlaceholderText(t("Arkadaşının gönderdiği kodu yapıştır","Paste the code from your friend"));
    join->addWidget(input);
    auto connectBtn=part(button(t("Bağlan","Connect"),[]{},"primary"),"connect");
    join->addWidget(connectBtn);
    auto address=part(label("","h2"),"address");
    address->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto addressBox=new QWidget;
    auto addressRow=new QHBoxLayout(addressBox);
    addressRow->setContentsMargins(0,0,0,0);
    addressRow->addWidget(address,1);
    addressRow->addWidget(button(t("Kopyala","Copy"),[address]{QApplication::clipboard()->setText(address->text());}));
    addressBox->hide();
    join->addWidget(addressBox);

    auto again=part(button(t("Oyunu yeniden aç","Open the game again"),[]{},"primary"),"again");
    again->hide();
    join->addWidget(again);

    // Remote Play: the game runs here, friends watch it and play with their controllers
    auto share=page();
    share->addWidget(text(t("Oyun yalnızca sende kurulu olsun yeter. Arkadaşın görüntüsünü görür, sesini duyar ve kendi koluyla oynar. Bilgisayarında başka hiçbir şeyi göremez.",
        "Only you need the game. Your friend sees it, hears it and plays with their own controller. They cannot see anything else on your computer.")));
    auto title=part(new QComboBox,"title");
    for(auto &g:games) {
        auto &b=boxes[g.box];
        if(!b.trash && !sandboxed(g.box) && QFileInfo(g.file).isFile()) title->addItem(g.name,g.id);
    }
    title->model()->sort(0);
    title->setCurrentIndex(qMax(0,title->findData(picked(selected))));
    share->addWidget(title);
    auto quality=part(new QComboBox,"quality");
    for(auto [name,height,rate]:{std::tuple{Str("720p · 6 Mbit/s"),720,6000},{Str("1080p · 12 Mbit/s"),1080,12000},{Str("1080p · 20 Mbit/s"),1080,20000}})
        quality->addItem(name+t(" yükleme"," upload"),J{{"height",height},{"bitrate",rate}});
    quality->setCurrentIndex(qBound(0,settings["remoteQuality"].toInt(),2));
    quality->setToolTip(t("Arkadaş başına gereken yükleme hızı","Upload speed needed for each friend"));
    share->addWidget(quality);
    auto begin=part(button(t("Oyunu aç ve kod oluştur","Open the game and create a code"),[]{},"primary"),"begin");
    share->addWidget(begin);
    auto shareCode=new QVBoxLayout;
    share->addLayout(shareCode);

    auto status=part(text({}),"status");
    status->hide();
    l->addWidget(status);
    auto say=[=](Str s){status->setText(s); status->setVisible(!s.isEmpty()); fit();};

    // Lobby
    auto lobby=part(new QScrollArea,"lobby");
    lobby->setWidgetResizable(true);
    lobby->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lobby->hide();
    l->addWidget(lobby);
    l->addStretch();

    auto foot=line();
    auto back=button(t("Geri","Back"),[]{},"bare");
    foot->addWidget(back);
    foot->addStretch();
    auto close=button(t("Kapat","Close"),[d]{d->close();});
    foot->addWidget(close);
    l->addLayout(foot);

    auto session=std::make_shared<QPointer<QProcess>>();
    auto known=std::make_shared<QMap<int,Str>>();
    auto show=[=,this](int i){
        for(int n=0;n<pages->size();n++) pages->at(n)->setVisible(n==i);
        auto me=settings["profile"].toObject();
        meFace->setPixmap(face(me["name"].toString(),me["picture"].toString(),28));
        meName->setText(me["name"].toString());
        meBox->setVisible(i>0);
        unwall->setVisible(settings["bridgePort"].toInt()>0);
        // Both ways of hosting show the same invitation.
        auto place=i==4 ? shareCode : host;
        place->addWidget(codeBox);
        place->addWidget(wall);
        back->setVisible(i>1 || (i==0 && !me["name"].toString().isEmpty()));
        say({});
    };
    auto profilePage=[=,this]{
        auto me=settings["profile"].toObject();
        *picture=me["picture"].toString();
        nick->setText(me["name"].toString());
        paint();
        show(0);
        nick->setFocus();
    };
    connect(edit,&QPushButton::clicked,d,profilePage);
    auto saveMe=[=,this]{
        auto name=nick->text().simplified();
        if(name.isEmpty()) { say(t("Bir takma ad yaz.","Enter a nickname.")); return; }
        auto me=settings["profile"].toObject();
        me["name"]=name;
        me["picture"]=*picture;
        // A random value so a host can recognize the same person during one session.
        if(me["id"].toString().isEmpty()) me["id"]=QUuid::createUuid().toString(QUuid::Id128);
        settings["profile"]=me;
        save();
        show(1);
    };
    connect(keep,&QPushButton::clicked,d,saveMe);
    connect(nick,&QLineEdit::returnPressed,d,saveMe);

    auto reset=[=]{
        codeBox->hide();
        addressBox->hide();
        wall->hide();
        lobby->hide();
        again->hide();
        known->clear();
        for(QWidget *w:QList<QWidget*>{game,rescan,input,title,quality}) w->setEnabled(true);
        invite->show();
        begin->show();
        connectBtn->show();
        edit->show();
        close->setText(t("Kapat","Close"));
        fit();
    };
    connect(back,&QPushButton::clicked,d,[=,this]{
        if(*session) cancelWorker(*session);
        *session=nullptr;
        reset();
        show(1);
    });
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
            if(!game->count() && !*session)
                say(t("Açık oyun bulunamadı. Dünyanı ağa açıp Yenile’ye bas veya portu yaz. Oyun yalnızca Steam daveti sunuyorsa Steam’den davet et, köprü gerekmez.",
                      "No open game found. Open your world to LAN and press Refresh, or type the port. If the game only offers Steam invites, invite through Steam. It needs no bridge."));
            else if(!*session) say({});
        });
        p->setStandardErrorFile(QProcess::nullDevice());
        p->start("/usr/bin/python3",{"-IB",root+"/bin/friend.py","ports"});
    };
    connect(rescan,&QPushButton::clicked,d,scan);
    connect(hostBtn,&QPushButton::clicked,d,[=]{show(2); scan();});
    connect(shareBtn,&QPushButton::clicked,d,[=]{
        show(4);
        begin->setEnabled(title->count());
        if(!title->count()) say(t("Önce kütüphaneye bir oyun ekle.","Add a game to the library first."));
    });
    connect(joinBtn,&QPushButton::clicked,d,[=]{
        show(3);
        auto clip=QApplication::clipboard()->text().trimmed();
        if(input->text().isEmpty() && (clip.startsWith("mirrors3.") || clip.startsWith("mirrorsplay3.")) && clip.size()<1100) input->setText(clip);
        input->setFocus();
    });

    auto order=[=](Str what,int n){
        if(*session) (*session)->write(QJsonDocument(J{{"do",what},{"n",n}}).toJson(QJsonDocument::Compact)+"\n");
    };
    // A very wide nickname must not push the buttons out of the window.
    auto plate=[](Str name){
        auto w=label(name);
        w->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        return w;
    };
    auto fill=[=](J msg){
        auto body=new QWidget;
        body->setObjectName("page");
        auto rows=vbox(body,0);
        rows->setSpacing(8);
        auto people=msg["people"].toArray();
        int me=msg["me"].toInt();
        Str mine;
        for(const auto &v:people) if(v.toObject()["n"].toInt()==me) mine=v.toObject()["role"].toString();
        rows->addWidget(label(t("Lobi · %1 kişi","Lobby · %1 people").arg(people.size()),"muted"));
        QMap<int,Str> now;
        for(const auto &v:people) {
            auto o=v.toObject();
            int n=o["n"].toInt();
            auto name=o["name"].toString(), role=o["role"].toString();
            now[n]=name;
            auto row=line();
            auto icon=new QLabel;
            icon->setPixmap(face(name,o["picture"].toString(),36));
            row->addWidget(icon);
            auto names=new QVBoxLayout;
            names->setSpacing(0);
            names->addWidget(plate(name));
            QStringList tags;
            if(role=="host") tags<<t("Oyunu açan","Host");
            if(role=="admin") tags<<t("Admin","Admin");
            if(n==me) tags<<t("Sen","You");
            if(!tags.isEmpty()) names->addWidget(label(tags.join(" · "),"muted"));
            row->addLayout(names,1);
            auto act=[&](Str title,const char *what,Str style){
                auto b=button(title,[order,what,n]{order(what,n);},style);
                b->setProperty("part",Str("%1-%2").arg(what).arg(n));
                row->addWidget(b);
            };
            if(n!=me && role!="host") {
                if(mine=="host") act(role=="admin"?t("Adminliği al","Remove admin"):t("Admin yap","Make admin"),role=="admin"?"guest":"admin","bare");
                if(mine=="host" || (mine=="admin" && role=="guest")) {
                    act(t("At","Kick"),"kick","");
                    act(t("Banla","Ban"),"ban","danger");
                }
            }
            rows->addLayout(row);
        }
        auto banned=msg["banned"].toArray();
        if(!banned.isEmpty()) rows->addWidget(label(t("Banlananlar · Köprü kapanana kadar giremez","Banned · Cannot return until the bridge closes"),"muted"));
        for(const auto &v:banned) {
            auto o=v.toObject();
            int n=o["n"].toInt();
            auto row=line();
            row->addWidget(plate(o["name"].toString()),1);
            auto b=button(t("Banı kaldır","Unban"),[order,n]{order("unban",n);},"bare");
            b->setProperty("part",Str("unban-%1").arg(n));
            row->addWidget(b);
            rows->addLayout(row);
        }
        rows->addStretch();
        // The pressed button lives in the old list, so Qt removes that list later.
        if(auto old=lobby->takeWidget()) { old->hide(); old->deleteLater(); }
        lobby->setWidget(body);
        body->show();
        lobby->setFixedHeight(qMin(rows->totalSizeHint().height()+4,330));
        lobby->show();
        QStringList came,left;
        for(auto it=now.cbegin();it!=now.cend();++it) if(!known->contains(it.key()) && it.key()!=me) came<<it.value();
        for(auto it=known->cbegin();it!=known->cend();++it) if(!now.contains(it.key())) left<<it.value();
        bool first=known->isEmpty();
        *known=now;
        if(!first && !came.isEmpty()) say(t("%1 katıldı.","%1 joined.").arg(came.join(", ")));
        else if(!first && !left.isEmpty()) say(t("%1 ayrıldı.","%1 left.").arg(left.join(", ")));
        else fit();
    };
    auto run=[=,this](J config,std::function<void(J)> message){
        auto me=settings["profile"].toObject();
        for(auto key:{"id","name","picture"}) config[key]=me[key].toString();
        auto proc=worker(43200000);
        proc->setProperty("grace",12000); // time to take the port off the router
        *session=proc;
        edit->hide();
        close->setText(t("Köprüyü kapat","Close bridge"));
        connect(d,&QDialog::finished,proc,[this,proc]{cancelWorker(proc);});
        connect(proc,&QProcess::started,d,[proc,config]{
            proc->write(QJsonDocument(config).toJson(QJsonDocument::Compact)+"\n");
        });
        connect(proc,&QProcess::readyReadStandardOutput,d,[=]{
            while(*session==proc && proc->canReadLine()) {
                auto msg=QJsonDocument::fromJson(proc->readLine()).object();
                if(msg.contains("error")) proc->setProperty("reason",msg["error"].toString());
                else if(msg.contains("out")) proc->setProperty("reason",msg["out"].toString());
                else if(msg.contains("people")) fill(msg);
                else message(msg);
            }
        });
        auto ended=[=]{
            if(*session!=proc) return;
            *session=nullptr;
            reset();
            auto reason=proc->property("reason").toString();
            say(reason=="code" ? t("Kod eksik veya hatalı. Yeniden kopyala.","The code is incomplete or wrong. Copy it again.")
                : reason=="game" ? t("Oyun kapandığı için köprü de kapandı.","The game closed, so the bridge closed too.")
                : reason=="kicked" ? t("Lobiden atıldın.","You were removed from the lobby.")
                : reason=="banned" ? t("Banlandın. Bu köprü kapanana kadar giremezsin.","You are banned. You cannot return until this bridge closes.")
                : reason=="full" ? t("Lobi dolu.","The lobby is full.")
                : reason=="closed" ? t("Arkadaşının köprüsü kapandı.","Your friend closed the bridge.")
                : reason=="lost" ? t("Arkadaşınla bağlantı koptu.","Lost the connection to your friend.")
                : reason=="local" ? t("Bu kod yalnızca aynı ağda veya ortak VPN’de çalışır. İnternetten oynamak için arkadaşın modeminde UPnP’yi açsın ya da oyunu sen aç.",
                                      "This code only works on the same network or a shared VPN. To play over the internet, your friend can enable UPnP on their router, or you can host.")
                : config["role"]=="host" ? t("Köprü açılamadı. Ağ bağlantını kontrol et.","Could not open the bridge. Check your network.")
                : t("Arkadaşına ulaşılamadı. Köprüsü açık mı, güvenlik duvarında izin vermiş mi?",
                    "Could not reach your friend. Is their bridge open and allowed in the firewall?"));
        };
        connect(proc,&QProcess::finished,d,ended);
        connect(proc,&QProcess::errorOccurred,d,[=](auto e){if(e==QProcess::FailedToStart) ended();});
        proc->setStandardErrorFile(QProcess::nullDevice());
        proc->start("/usr/bin/python3",{"-IB",root+"/bin/friend.py"});
    };
    auto invited=[=,this](J msg,Str extra){
        code->setText(msg["invite"].toString());
        code->setCursorPosition(0);
        codeBox->show();
        auto info=msg["internet"].toBool()
            ? t("Kodu arkadaşına gönder. İnternetten veya aynı ağdan katılabilir. Bu pencere açık kalsın.",
                "Send the code to your friend. They can join over the internet or your network. Keep this window open.")
            : t("Kodu arkadaşına gönder. Şu an yalnızca aynı ağdan veya ortak VPN’den katılabilir. İnternet için modeminde UPnP’yi aç.",
                "Send the code to your friend. They can only join from the same network or a shared VPN. Enable UPnP on your router for the internet.");
        info+=extra;
        status->setProperty("info",info);
        say(info);
        wall->setVisible(msg["firewall"]=="ufw" && settings["bridgePort"].toInt()!=msg["port"].toInt());
        wall->setProperty("port",msg["port"].toInt());
    };
    connect(begin,&QPushButton::clicked,d,[=,this]{
        auto id=title->currentData().toString();
        if(!games.contains(id) || busy(games[id].box)) { say(t("Bu oyun açık. Önce kapat, sonra buradan başlat.","This game is running. Close it, then start it from here.")); return; }
        auto want=quality->currentData().toJsonObject();
        settings["remoteQuality"]=quality->currentIndex();
        QTcpServer free;
        if(!free.listen(QHostAddress::LocalHost)) return;
        int port=free.serverPort();
        free.close();
        auto size=screen() ? QSizeF(screen()->size()) : QSizeF(1920,1080);
        int height=want["height"].toInt(), width=qBound(640,qRound(height*size.width()/size.height()),3840) & ~1;
        launch(id,{},J{{"width",width},{"height",height},{"bitrate",want["bitrate"]},{"port",port}});
        if(!jobs.contains(id)) return;
        begin->hide();
        title->setEnabled(false);
        quality->setEnabled(false);
        say(t("Oyun açılıyor…","Opening the game…"));
        J config{{"role","host"},{"port",port},{"play",true}};
#ifdef MIRRORS_TEST
        config["local"]=qEnvironmentVariableIsSet("MIRRORS_QA");
#endif
        run(config,[=,this](J msg){
            if(msg.contains("invite")) invited(msg,"\n"+t("Oyun arkadaşının kolunu ikinci kol olarak görür.","The game sees your friend’s controller as another controller."));
        });
        // remote.py writes its trouble into the game's log.
        auto look=new QTimer(*session);
        auto told=std::make_shared<Str>();
        connect(look,&QTimer::timeout,d,[=,this]{
            QFile log(root+"/logs/"+id+".log");
            if(!log.open(QIODevice::ReadOnly)) return;
            if(log.size()>1<<18) log.seek(log.size()-(1<<18));
            static const QRegularExpression why(R"(^Mirrors: remote (\w+))",QRegularExpression::MultilineOption);
            auto kind=why.match(Str::fromUtf8(log.readAll())).captured(1);
            if(kind.isEmpty() || kind==*told) return;
            *told=kind;
            if(kind=="pads") say(t("Arkadaşının kolu bağlanamadı, yalnızca izleyebilir. steam-devices paketini kurduysan oturumu kapatıp aç.",
                "Your friend’s controller could not be connected, they can only watch. If steam-devices is installed, log out and in again."));
            else say(kind=="encoder" ? t("Ekran kartın veya paketler görüntüyü sıkıştıramıyor. Eklentiler’den Remote Play’i yeniden kur.","Your graphics card or packages cannot encode video. Install Remote Play again under Plugins.")
                : t("Oyunun görüntüsü alınamadı. Oyunu kapatıp yeniden dene.","Could not capture the game. Close it and try again."));
        });
        look->start(1000);
    });
    connect(invite,&QPushButton::clicked,d,[=,this]{
        bool ok=false;
        int port=game->currentIndex()>=0 && game->currentText()==game->itemText(game->currentIndex())
            ? game->currentData().toInt() : game->currentText().trimmed().toInt(&ok);
        if(port<1024 || port>65535) {
            say(t("Listeden oyunu seç veya oyunun gösterdiği portu yaz.","Pick the game or type the port it shows."));
            return;
        }
        invite->hide();
        game->setEnabled(false);
        rescan->setEnabled(false);
        say(t("Köprü açılıyor…","Opening bridge…"));
        J config{{"role","host"},{"port",port}};
#ifdef MIRRORS_TEST
        config["local"]=qEnvironmentVariableIsSet("MIRRORS_QA");
#endif
        run(config,[=,this](J msg){
            if(msg.contains("invite")) invited(msg,{});
            else if(msg.contains("game"))
                say(msg["game"].toBool() ? status->property("info").toString()
                    : t("Oyun bu portta açık değil. Açılmazsa köprü birazdan kapanır.","The game is not open on this port. The bridge closes soon unless it opens."));
        });
    });
    connect(wall,&QPushButton::clicked,d,[=,this]{
        int port=wall->property("port").toInt();
        if(!confirm(wall->text(),t("Mirrors köprüsü için %1/tcp portuna gelen bağlantılara izin verilecek. İzni bu pencereden kaldırabilirsin. Yalnızca davet kodu olanlar oyuna ulaşabilir.",
              "Incoming connections to port %1/tcp will be allowed for the Mirrors bridge. You can remove this in the same window. Only people with an invite code can reach the game.").arg(port),
              t("İzin ver","Allow"))) return;
        auto p=worker(180000);
        wall->setEnabled(false);
        connect(p,&QProcess::finished,d,[=,this](int rc,QProcess::ExitStatus s){
            wall->setEnabled(true);
            if(rc || s!=QProcess::NormalExit) return;
            wall->hide();
            settings["bridgePort"]=port;
            save();
            fit();
        });
        p->start("/usr/bin/pkexec",{"/usr/bin/ufw","allow",Str::number(port)+"/tcp","comment","Mirrors"});
    });
    connect(unwall,&QPushButton::clicked,d,[=,this]{
        int port=settings["bridgePort"].toInt();
        auto p=worker(180000);
        unwall->setEnabled(false);
        connect(p,&QProcess::finished,d,[=,this](int rc,QProcess::ExitStatus s){
            unwall->setEnabled(true);
            if(rc || s!=QProcess::NormalExit) return;
            settings.remove("bridgePort");
            save();
            unwall->hide();
            say(t("%1/tcp izni kaldırıldı.","Removed the permission for %1/tcp.").arg(port));
        });
        p->start("/usr/bin/pkexec",{"/usr/bin/ufw","delete","allow",Str::number(port)+"/tcp"});
    });
    // The guest's window with the game. It ends with the session or when the friend closes it.
    auto screenOf=std::make_shared<QPointer<QProcess>>();
    auto lost=std::make_shared<bool>(false);
    auto watchGame=[=,this]{
        if(!*session || *screenOf) return;
        auto p=worker(43200000);
        *screenOf=p;
        again->hide();
        connect(*session,&QObject::destroyed,p,[this,p]{cancelWorker(p);});
        connect(d,&QDialog::finished,p,[this,p]{cancelWorker(p);});
        connect(p,&QProcess::finished,d,[=]{
            if(*screenOf==p) *screenOf=nullptr;
            if(!*session || *lost || p->property("cancelled").toBool()) return;
            again->show();
            auto trouble=Str::fromUtf8(p->readAllStandardError());
            say(trouble.contains("remote decoder") ? t("Görüntü açılamadı. Eklentiler’den Remote Play’i yeniden kur.","Could not show the video. Install Remote Play again under Plugins.")
                : p->exitCode() ? t("Oyun henüz hazır değil. Birazdan yeniden dene.","The game is not ready yet. Try again in a moment.")
                                : t("Oyun penceresi kapandı.","The game window was closed."));
        });
        say(t("Oyun ayrı pencerede. Kolunu bağla ve oyna. F11 tam ekran, Esc çıkış.","The game is in its own window. Connect your controller and play. F11 is fullscreen, Esc leaves."));
        p->start("/usr/bin/python3",{"-IB",root+"/bin/remote.py","view",address->text().section(':',1)});
    };
    connect(again,&QPushButton::clicked,d,watchGame);
    auto go=[=,this]{
        auto value=input->text().trimmed();
        bool play=value.startsWith("mirrorsplay3.");
        if(play && !feature("remote")) {
            say(t("Bu bir Remote Play kodu. Önce Eklentiler’den Remote Play’i kur.","This is a Remote Play code. Install Remote Play under Plugins first."));
            return;
        }
        if(!play && !value.startsWith("mirrors3.")) {
            say(value.startsWith("mirrors")
                ? t("Bu eski bir kod. Arkadaşın da Mirrors’ı güncellemeli.","This is an old code. Your friend needs to update Mirrors.")
                : t("mirrors3 ile başlayan kodu yapıştır.","Paste the code that starts with mirrors3."));
            return;
        }
        connectBtn->hide();
        input->setEnabled(false);
        say(t("Bağlanıyor…","Connecting…"));
        *lost=false;
        run(J{{"role","guest"},{"code",value}},[=](J msg){
            if(msg.contains("lost") || msg.contains("back")) *lost=msg.contains("lost");
            if(msg.contains("connect") || msg.contains("back")) {
                if(msg.contains("connect")) address->setText(msg["connect"].toString());
                if(play) { watchGame(); return; }
                addressBox->show();
                say(t("Bağlandın. Oyunda bu adrese gir. Bu pencere açık kalsın.","Connected. Join this address in the game. Keep this window open."));
            } else if(msg.contains("lost"))
                say(t("Bağlantı koptu. Yeniden deneniyor…","Connection lost. Retrying…"));
        });
    };
    connect(connectBtn,&QPushButton::clicked,d,go);
    connect(input,&QLineEdit::returnPressed,d,go);
    if(settings["profile"].toObject()["name"].toString().isEmpty()) profilePage();
    else show(1);
    d->show();
}
