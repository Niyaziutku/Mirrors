QTimer::singleShot(380, &h, [&h] {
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
    auto moved = h.moveGame(id, b);
    if (!moved)
        qFatal("move failed");
    if (!h.purge(src))
        qFatal("purge failed");
    if (h.purge(b))
        qFatal("shared prefix deleted");
    auto count = h.games.size();
    if (h.add(mod.fileName(), {}, false) != id || h.games.size() != count)
        qFatal("dedup failed");
    h.selected = b;
    h.refresh();
    shot("library");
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
