QTimer::singleShot(380, &h, [&h] {
    #include "tests/hidden.inc"
    #include "tests/sources.inc"
    #include "tests/steam-ui.inc"
    #include "tests/install-ui.inc"
    #include "tests/sandbox-ui.inc"
    #include "tests/remote-ui.inc"
    #include "tests/profile-ui.inc"
    auto shot = [&h](Str name) {
        qApp->processEvents();
        h.grab().save(root + "/" + name + ".png");
    };
    if (qEnvironmentVariableIsSet("MIRRORS_CATALOG")) {
        QTimer::singleShot(200, &h, [&h] {
            auto d = h.findChild<QDialog *>();
            if (!d)
                qFatal("Settings");
            d->findChild<QTabWidget *>()->setCurrentIndex(1);
            QTimer::singleShot(5600, d, [d] {
                d->grab().save(root + "/catalog.png");
                for (auto c : d->findChildren<QComboBox *>()) {
                    if (c->property("catalog").isValid()) {
                        QStringList labels;
                        for (int i = 0; i < c->count(); ++i)
                            labels << c->itemText(i);
                        QFile f(root + "/choices.txt");
                        if (f.open(QIODevice::WriteOnly))
                            f.write(labels.join("\n").toUtf8());
                    }
                }
                d->reject();
            });
        });
        h.settingsPanel();
        auto testBox = h.makeBox("Version check");
        QTimer::singleShot(180, &h, [&h] {
            auto d = h.findChild<QDialog *>();
            auto c = d ? d->findChild<QComboBox *>() : nullptr;
            if (!c || c->count()!=h.runners().size()) qFatal("Per-prefix runner count mismatch");
            for (auto name : h.runners()) if(c->findText(name)<0)qFatal("Runner missing");
            QFile out(root+"/box-options.txt");
            if(out.open(QIODevice::WriteOnly))out.write(h.runners().join("\n").toUtf8());
            d->reject();
        });
        h.editBox(testBox);
        if(!h.purge(testBox))qFatal("Test cleanup");
        h.close();
        return;
    }
    if (qEnvironmentVariableIsSet("MIRRORS_LIVE")) {
        auto a = h.add(root + "/samples/Clock.exe", {}, false);
        auto b = h.games.value(a).box;
        auto c = h.add(root + "/samples/Timer.exe", b, false);
        h.launch(a);
        qInfo() << "Started" << a << b;
        QTimer::singleShot(8800, &h, [=, &h] {
            h.launch(c);
            qInfo() << "Second started" << c << "Active" << h.jobs.size();
        });
        QTimer::singleShot(13200, &h, [=, &h] {
            qInfo() << "Both running" << h.jobs.size();
            h.stop(b);
        });
        QTimer::singleShot(19500, &h, [=, &h] {
            qInfo() << "After stop" << h.jobs.size() << h.games[a].seconds << h.games[c].seconds;
            h.close();
        });
        return;
    }
    if (h.games.isEmpty())
        shot("empty");
    for (auto n : {"Neon Drift", "Signal", "Hollow Skies", "Velocity", "Outpost"}) {
        auto path = root + "/samples/" + n + ".exe";
        QFile f(path);
        if (!f.exists()) {
            if (!f.open(QIODevice::WriteOnly))
                qFatal("open");
            f.close();
        }
        auto id = h.add(path, {}, false);
        h.games[id].seconds = 15800 + h.games.size() * 1730;
    }
    auto b = h.selected;
    QFile mod(root + "/samples/Mod.exe");
    if (!mod.open(QIODevice::WriteOnly))
        qFatal("mod");
    mod.close();
    auto id = h.add(mod.fileName(), {}, false);
    auto src = h.games[id].box;
    QMimeData dragged;
    dragged.setData(dragType,id.toUtf8());
    QDragEnterEvent enter(QPointF(4,4), Qt::MoveAction, &dragged, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(h.anchors[b], &enter);
    QDropEvent drop(QPointF(4,4), Qt::MoveAction, &dragged, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(h.anchors[b], &drop);
    if (!drop.isAccepted()) qFatal("Prefix drop");
    QEventLoop loop;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &loop, [&]{
        if(auto box=qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            for(auto btn:box->buttons()) if (box->buttonRole(btn)==QMessageBox::AcceptRole) {
                btn->click();
                return;
            }
        } else if(h.games[id].box==b) loop.quit();
    });
    timer.start(20);
    QTimer::singleShot(2000,&loop,&QEventLoop::quit);
    loop.exec();
    timer.stop();
    if (h.games[id].box!=b || !h.boxes[src].trash || h.games[id].file!=mod.fileName() || !mod.exists())
        qFatal("move failed");
    if (!h.purge(src))
        qFatal("purge failed");
    if (h.purge(b))
        qFatal("shared prefix deleted");
    auto count = h.games.size();
    if (h.add(mod.fileName(), {}, false) != id || h.games.size() != count)
        qFatal("dedup failed");
    {
        Session s{nullptr, b, {}, {}, false};
        s.clock.start();
        s.carry = 2750;
        if (s.credit() != 2 || s.carry < 750 || s.carry > 999) qFatal("Playtime remainder");
        // A translated copy lives outside its prefix. Removing the card can trash that folder only.
        auto folder = root + "/games/translation-0123456789abcd";
        auto record = root + "/state/diyalog/undo/translation-0123456789abcd";
        QDir().mkpath(folder);
        QDir().mkpath(record);
        QFile copy(folder + "/Copy.exe");
        if (!copy.open(QIODevice::WriteOnly)) qFatal("copy");
        copy.close();
        auto extra = h.add(copy.fileName(), b, false);
        if (h.translatedCopy(h.games[extra]) != folder || !h.translatedCopy(h.games[id]).isEmpty())
            qFatal("Translated copy detection");
        QTimer::singleShot(20, &h, [] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto files = d ? d->findChild<QCheckBox *>("trashFiles") : nullptr;
            if (!files || files->isChecked()) qFatal("Copy removal must be opt-in");
            files->setChecked(true);
            d->findChild<QPushButton *>("danger")->click();
        });
        h.removeGame(extra);
        if (h.games.contains(extra) || QFileInfo::exists(folder) || QFileInfo::exists(record) ||
            !QFileInfo::exists(root + "/games") || h.boxes[b].trash) qFatal("Translated copy removal");
        fprintf(stderr, "PASS playtime remainder, translated copy removal\n");
    }
    h.selected = b;
    h.refresh();
    if (h.tiles.size()!=2 || h.anchors.size()!=5) qFatal("Prefix grouping");
    auto header = static_cast<PrefixHeader *>(h.anchors[b].data());
    header->click();
    if (!h.tiles.isEmpty()) qFatal("Collapse prefix");
    static_cast<PrefixHeader *>(h.anchors[b].data())->click();
    if (h.tiles.size()!=2) qFatal("Expand prefix");
    fprintf(stderr, "PASS collapsible prefixes with separate game cartridges\n");
    h.games[id].name = "Mod Studio";
    for (auto &g : h.games) if (g.box == b && g.id != id) h.chosen[b] = g.id;
    h.refresh();
    if(resolveLanguage(-1,QLocale("ja_JP"))!=2 || resolveLanguage(-1,QLocale("ru_RU"))!=3 ||
       resolveLanguage(-1,QLocale("tr_TR"))!=0 || resolveLanguage(-1,QLocale("en_GB"))!=1 ||
       resolveLanguage(-1,QLocale("fr_FR"))!=1 || resolveLanguage(0,QLocale("ja_JP"))!=0)
        qFatal("System locale or user override");
    h.settings["lang"]=0;
    h.build();
    shot("library");
    h.playTogether();
    if (!h.friendWindow || !h.friendWindow->isVisible()) qFatal("Friend dialog");
    {
        // Host and guest through the real widgets and the real bridge on loopback.
        QTcpServer world;
        if (!world.listen(QHostAddress::LocalHost)) qFatal("Fixture world");
        auto wait=[](auto ready,const char *what){
            QElapsedTimer time; time.start();
            while(!ready()) {
                if(time.elapsed()>12000) qFatal("Bridge timeout: %s",what);
                QApplication::processEvents(QEventLoop::AllEvents,20);
            }
        };
        auto host=h.friendWindow.data();
        auto part=[](QWidget *w,Str name)->QWidget * {
            for(auto c:w->findChildren<QWidget *>()) if(c->property("part").toString()==name) return c;
            return nullptr;
        };
        auto press=[&](QWidget *w,Str name){
            auto b=qobject_cast<QPushButton *>(part(w,name));
            if(!b) qFatal("Missing button %s",qPrintable(name));
            b->click();
        };
        auto field=[&](QWidget *w,Str name){return qobject_cast<QLineEdit *>(part(w,name));};
        auto picture=[&](Str name){if(qEnvironmentVariableIsSet("MIRRORS_FRIEND_SHOT")) {
            QEventLoop pause; QTimer::singleShot(80,&pause,&QEventLoop::quit); pause.exec(); (name.startsWith("guest")?h.friendWindow.data():host)->grab().save(root+"/friend-"+name+".png"); }};
        press(host,"keep");
        if(!h.settings["profile"].toObject().isEmpty()) qFatal("Saved an empty nickname");
        field(host,"nick")->setText("  Deniz ");
        QImage photo(300,200,QImage::Format_RGB32);
        photo.fill(QColor("#c0392b"));
        photo.save(root+"/me.png");
        auto raw=Hub::readFace(root+"/me.png");
        if(QByteArray::fromBase64(raw.toLatin1()).size()!=12288 || !Hub::readFace(root+"/none.png").isEmpty()) qFatal("Picture");
        picture("profile");
        press(host,"keep");
        auto me=h.settings["profile"].toObject();
        if(me["name"]!="Deniz" || me["id"].toString().size()!=32) qFatal("Profile");
        me["picture"]=raw;
        h.settings["profile"]=me;
        picture("home");
        press(host,"host");
        auto invite=part(host,"invite");
        auto game=qobject_cast<QComboBox *>(part(host,"game"));
        game->setEditText("80");
        press(host,"invite");
        if (invite->isHidden()) qFatal("Accepted a privileged port");
        wait([&]{return h.workers.isEmpty();},"port scan");
        picture("empty");
        game->setEditText(Str::number(world.serverPort()));
        press(host,"invite");
        auto code=field(host,"code");
        wait([&]{return code->text().startsWith("mirrors3.");},"invite");
        h.friendWindow=nullptr;
        me["name"]="<b>Ali</b>"+Str(13,'W'); me["picture"]=""; me["id"]="another";
        h.settings["profile"]=me;
        h.playTogether();
        auto guest=h.friendWindow.data();
        press(guest,"join");
        auto input=field(guest,"input");
        input->setText("mirrors2.old");
        press(guest,"connect");
        if (part(guest,"connect")->isHidden()) qFatal("Accepted an old code");
        auto enter=[&]{ input->setText(code->text()); press(guest,"connect"); };
        enter();
        auto address=qobject_cast<QLabel *>(part(guest,"address"));
        auto status=[&](QWidget *w){return qobject_cast<QLabel *>(part(w,"status"))->text();};
        wait([&]{return address->text().startsWith("127.0.0.1:");},"guest");
        wait([&]{return part(host,"ban-1") && part(guest,"lobby")->isVisible();},"lobby");
        if(status(host)!="<b>Ali</b>WWWWWWWWWWWWW katıldı.") qFatal("Join notice");
        { QEventLoop pause; QTimer::singleShot(80,&pause,&QEventLoop::quit); pause.exec(); }
        auto ban=part(host,"ban-1");
        if(ban->mapTo(host,QPoint(ban->width(),0)).x()>host->width()-20) qFatal("Ban button outside the window");
        if(part(guest,"kick-0") || part(guest,"ban-0")) qFatal("Guest got host buttons");
        picture("lobby"); picture("guest");
        press(host,"admin-1");
        wait([&]{return part(host,"guest-1");},"admin");
        press(host,"ban-1");
        wait([&]{return part(guest,"connect")->isVisible() && part(host,"unban-1");},"ban");
        if(status(guest).left(9)!="Banlandın" || part(guest,"lobby")->isVisible()) qFatal("Ban notice");
        picture("banned"); picture("guest-banned");
        enter();
        wait([&]{return part(guest,"connect")->isVisible();},"ban repeats");
        press(host,"unban-1");
        wait([&]{return !part(host,"unban-1");},"unban");
        address->clear();
        enter();
        wait([&]{return address->text().startsWith("127.0.0.1:");},"return");
        QTcpSocket player;
        player.connectToHost(QHostAddress::LocalHost,address->text().section(':',1).toUShort());
        player.write("hello");
        QTcpSocket *peer=nullptr;
        wait([&]{return peer || (peer=world.nextPendingConnection());},"player");
        wait([&]{return peer->bytesAvailable()==5;},"game data");
        guest->close();
        host->close();
        wait([&]{return h.workers.isEmpty();},"bridge shutdown");
        if(qEnvironmentVariableIsSet("MIRRORS_FRIEND_SHOT")) for(int language:{0,1}) {
            // Documentation pictures with a sample lobby.
            h.settings["lang"]=language;
            h.build();
            me["name"]="Deniz"; me["id"]="host";
            h.settings["profile"]=me;
            h.friendWindow=nullptr;
            h.playTogether();
            auto w=h.friendWindow.data();
            press(w,"host");
            wait([&]{return h.workers.isEmpty();},"sample scan");
            auto box=qobject_cast<QComboBox *>(part(w,"game"));
            box->clear();
            box->addItem("Minecraft · "+Str::number(world.serverPort()),world.serverPort());
            press(w,"invite");
            wait([&]{return field(w,"code")->text().startsWith("mirrors3.");},"sample invite");
            QList<QProcess *> friends;
            for(Str name:{"Ece","Mert"}) {
                auto p=new QProcess(w);
                p->start("/usr/bin/python3",{"-IB",root+"/bin/friend.py"});
                p->write(QJsonDocument(J{{"role","guest"},{"code",field(w,"code")->text()},{"id",name},{"name",name}}).toJson(QJsonDocument::Compact)+"\n");
                friends<<p;
                wait([&]{return part(w,Str("ban-%1").arg(friends.size()));},"sample guest");
            }
            press(w,"admin-1");
            wait([&]{return part(w,"guest-1");},"sample admin");
            QEventLoop pause; QTimer::singleShot(120,&pause,&QEventLoop::quit); pause.exec();
            w->grab().save(root+(language?"/lobby-en.png":"/lobby.png"));
            w->close();
            for(auto p:friends) p->waitForFinished(5000);
            wait([&]{return h.workers.isEmpty();},"sample shutdown");
        }
        fprintf(stderr,"PASS bridge windows: profile, invite, lobby, admin, ban, unban, game traffic and shutdown\n");
    }
    h.settings["lang"]=1;
    h.build();
    shot("library-en");
    for(auto code:{2,3}) {
        h.settings["lang"]=code;
        h.build();
        if (h.libraryBtn->text()!=(code==2?"ライブラリ":"Библиотека")) qFatal("Localized library");
        shot(code==2?"library-ja":"library-ru");
    }
    fprintf(stderr,"PASS system language, overrides, Japanese and Russian UI\n");
    h.settings["lang"]=0;
    h.build();
    #include "tests/lounge.inc"
    QTimer::singleShot(180, &h, [&h] {
        auto d = h.findChild<QDialog *>();
        if (d) {
            d->grab().save(root + "/settings.png");
            d->reject();
        }
    });
    h.settingsPanel();
    qInfo() << "OK" << h.games.size() << "games" << h.boxes.size() << "prefixes";
    h.close();
});
