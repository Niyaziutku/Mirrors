QTimer::singleShot(380, &h, [&h] {
    #include "tests/hidden.inc"
    #include "tests/sources.inc"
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
        host->findChild<QPushButton *>("bridgeHost")->click();
        auto invite=host->findChild<QPushButton *>("bridgeInvite");
        host->findChild<QComboBox *>("bridgeGame")->setEditText("80");
        invite->click();
        if (invite->isHidden()) qFatal("Accepted a privileged port");
        wait([&]{return h.workers.isEmpty();},"port scan");
        host->findChild<QComboBox *>("bridgeGame")->setEditText(Str::number(world.serverPort()));
        invite->click();
        auto code=host->findChild<QLineEdit *>("bridgeCode");
        wait([&]{return code->text().startsWith("mirrors2.");},"invite");
        if (qEnvironmentVariableIsSet("MIRRORS_FRIEND_SHOT")) host->grab().save(root+"/friend.png");
        h.friendWindow=nullptr;
        h.playTogether();
        auto guest=h.friendWindow.data();
        guest->findChild<QPushButton *>("bridgeJoin")->click();
        auto input=guest->findChild<QLineEdit *>("bridgeInput");
        auto go=guest->findChild<QPushButton *>("bridgeConnect");
        input->setText("mirrors1.old");
        go->click();
        if (go->isHidden()) qFatal("Accepted an old code");
        input->setText(code->text());
        go->click();
        auto address=guest->findChild<QLabel *>("bridgeAddress");
        wait([&]{return address->text().startsWith("127.0.0.1:");},"guest");
        QTcpSocket player;
        player.connectToHost(QHostAddress::LocalHost,address->text().section(':',1).toUShort());
        player.write("hello");
        QTcpSocket *peer=nullptr;
        wait([&]{return peer || (peer=world.nextPendingConnection());},"player");
        wait([&]{return peer->bytesAvailable()==5;},"game data");
        guest->close();
        host->close();
        wait([&]{return h.workers.isEmpty();},"bridge shutdown");
        fprintf(stderr,"PASS bridge windows: host, invite, join, game traffic and shutdown\n");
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
