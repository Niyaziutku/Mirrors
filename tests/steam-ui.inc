// Scan, drag one Steam game onto another, go back, add a Wine program. Uses the real clients.py on a fake home.
if (qEnvironmentVariableIsSet("MIRRORS_STEAM_UI")) {
    auto wait = [&h](std::function<bool()> ready, const char *what) {
        QElapsedTimer clock;
        clock.start();
        while (!ready()) {
            if (clock.elapsed() > 9000) qFatal("Timeout: %s", what);
            QApplication::processEvents(QEventLoop::AllEvents, 30);
        }
    };
    auto shot = [&h](Str name) {
        for (int i = 0; i < 5; ++i) QApplication::processEvents();
        h.grab().save(root + "/" + name + ".png");
    };
    h.resize(1240, 860);
    for (auto n : {"Neon Drift", "Signal"}) {
        auto id = h.add(root + "/samples/" + n + ".exe", {}, false);
        h.games[id].seconds = 9000;
    }
    bool offered = false;
    QTimer picker;
    QObject::connect(&picker, &QTimer::timeout, &h, [&] {
        auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        auto list = d ? d->findChild<QListWidget *>() : nullptr;
        if (!list) return;
        picker.stop();
        if (list->count() != 2) qFatal("Wine offers");
        list->item(0)->setCheckState(Qt::Checked);
        d->grab().save(root + "/wine.png");
        offered = true;
        d->findChild<QPushButton *>("primary")->click();
    });
    picker.start(20);
    h.scanLaunchers(true);
    wait([&] { return offered && !h.scanning; }, "scan");
    auto key = [&h](const char *id) { return h.sourceKey("Steam", id); };
    if (h.sources.size() != 6 || h.steamPrefix(key("10")) != "10" || (h.artFor(key("10")).isNull() && !qEnvironmentVariableIsSet("SHOT_PLAIN"))) qFatal("Scan result %d", int(h.sources.size()));
    // A second scan must not offer the same programs again, and must keep the chosen one.
    h.scanLaunchers(true);
    wait([&] { return !h.scanning; }, "second scan");
    if (h.sources.size() != 6 || QApplication::activeModalWidget()) qFatal("Repeated scan");
    h.refresh();
    shot("steam");
    auto drop = [&](Str from, Str onto, bool accept, bool asks) {
        QTimer answer;
        bool asked = false;
        QObject::connect(&answer, &QTimer::timeout, &h, [&] {
            auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            answer.stop();
            asked = true;
            for (auto b : box->buttons())
                if (box->buttonRole(b) == (accept ? QMessageBox::AcceptRole : QMessageBox::RejectRole)) { b->click(); return; }
        });
        answer.start(10);
        QMimeData data;
        data.setData(dragType, from.toUtf8());
        QDragEnterEvent enter(QPointF(9, 9), Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(h.anchors[onto], &enter);
        QDropEvent ev(QPointF(9, 9), Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(h.anchors[onto], &ev);
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 250) QApplication::processEvents(QEventLoop::AllEvents, 20);
        if (asked != asks) qFatal("Drop confirmation");
    };
    drop(key("10"), key("20"), false, true);
    if (!h.workers.isEmpty() || h.steamPrefix(key("10")) != "10") qFatal("Cancelled drop");
    drop(key("10"), key("30"), true, false); // never ran with Proton
    if (h.steamPrefix(key("10")) != "10") qFatal("Missing prefix accepted");
    drop(h.games.firstKey(), key("20"), true, false); // a Mirrors game cannot enter Steam's prefix
    drop(key("10"), key("20"), true, true);
    wait([&] { return h.steamPrefix(key("10")) == "20" && !h.scanning; }, "shared prefix");
    if (!h.sharedPrefix(key("10")) || !h.sharedPrefix(key("20")) || h.sharedPrefix(key("40"))) qFatal("Grouping");
    if (h.shown.indexOf(key("10")) < 0 || qAbs(h.shown.indexOf(key("10")) - h.shown.indexOf(key("20"))) != 1) qFatal("Group order");
    h.selected = key("10");
    h.refresh();
    shot("steam-shared");
    QTimer::singleShot(40, &h, [] {
        auto d = QApplication::activeModalWidget();
        auto edit = d->findChild<QLineEdit *>("steamOptions");
        if (!edit->text().contains("STEAM_COMPAT_DATA_PATH")) qFatal("Steam options");
        edit->setText("DXVK_HUD=fps " + edit->text());
        d->grab().save(root + "/steam-options.png");
        d->findChild<QPushButton *>("primary")->click();
    });
    h.steamOptions(key("10"));
    wait([&] { return h.steamApp(key("10"))["options"].toString().startsWith("DXVK_HUD=fps") && !h.scanning; }, "options");
    if (h.steamPrefix(key("10")) != "20") qFatal("Options lost the prefix");
    drop(key("10"), key("10"), true, false);
    QTimer::singleShot(60, &h, [] {
        auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        for (auto b : box->buttons()) if (box->buttonRole(b) == QMessageBox::AcceptRole) { b->click(); return; }
    });
    h.shareSteam(key("10"), "10");
    wait([&] { return h.steamPrefix(key("10")) == "10" && !h.scanning; }, "own prefix");
    if (h.steamApp(key("10"))["options"] != "DXVK_HUD=fps %command%" || !h.sharedNow.isEmpty()) qFatal("Own prefix options");
    for (auto id : h.sources.keys()) if (h.category(id) == "Wine") { h.playTitle(id); h.forgetSource(id); }
    h.scanLaunchers(true);
    wait([&] { return !h.scanning; }, "last scan");
    if (h.sources.size() != 5 || QApplication::activeModalWidget()) qFatal("Forgotten program returned");
    auto game = h.games.firstKey();
    QTimer::singleShot(40, &h, [] {
        auto d = QApplication::activeModalWidget();
        d->findChild<QLineEdit *>("launchLine")->setText("DXVK_HUD=fps gamemoderun %command% -windowed \"Player One\"");
        d->grab().save(root + "/launch.png");
        d->findChild<QLineEdit *>("launchLine")->setText("WINEPREFIX=/tmp %command%");
        d->grab().save(root + "/launch-bad.png");
        d->close();
    });
    h.launchEditor(game);
    h.settings["lang"] = 0;
    fprintf(stderr, "PASS Steam cards, covers, drag to share, cancel, refusals, options, own prefix and Wine programs\n");
    h.close();
    return;
}
