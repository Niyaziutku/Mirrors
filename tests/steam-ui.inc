// Scan, run one Steam game in the prefix of another, go back, add a Wine program. Uses the real clients.py on a fake home.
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
        h.message->hide();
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
    if (h.sources.size() != 8 || h.steamPrefix(key("10")) != "10" || (h.artFor(key("10")).isNull() && !qEnvironmentVariableIsSet("SHOT_PLAIN"))) qFatal("Scan result %d", int(h.sources.size()));
    // A second scan must not offer the same programs again, and must keep the chosen one.
    h.scanLaunchers(true);
    wait([&] { return !h.scanning; }, "second scan");
    if (h.sources.size() != 8 || QApplication::activeModalWidget()) qFatal("Repeated scan");
    h.refresh();
    shot("steam");
    // Linux builds: penguin, own filter, no prefix header. The rest looks like Mirrors' own prefixes.
    const Str tool = key("3000000001"), script = key("3000000002");
    if (h.sourceName(tool) != "Pixel Editor" || h.isNative(tool) || !h.isNative(script) || !h.isNative(key("30")) || h.isNative(key("10")))
        qFatal("Linux versions");
    if (!h.headed(key("10")) || h.headed(key("30")) || h.headed(tool) || !dynamic_cast<PrefixHeader *>(h.anchors[key("10")].data())) qFatal("Prefix headers");
    if (h.oldSteam.size() != 1 || h.prefixTitle("50") != "Old Kingdom") qFatal("Prefix of a removed game");
    auto oldPrefixes = [&h] {
        for (auto b : h.findChildren<QPushButton *>()) if (b->property("part") == "oldPrefixes" && b->isVisibleTo(&h)) return b;
        qFatal("Old prefix section");
    };
    oldPrefixes()->click();
    shot("steam-old");
    oldPrefixes()->click();
    h.changeFilter(h.filterIds.indexOf("linux"));
    if (h.shown.size() != 3 || !h.shown.contains(script)) qFatal("Linux filter %d", int(h.shown.size()));
    int birds = 0;
    for (auto w : h.tiles) birds += static_cast<Tile *>(w)->native;
    if (birds != 3) qFatal("Penguins");
    shot("steam-linux");
    h.changeFilter(0);
    static_cast<QPushButton *>(h.anchors[key("10")].data())->click();
    if (h.selected != key("10") || !dynamic_cast<Tile *>(h.anchors[key("10")].data())) qFatal("Open prefix");
    h.selected.clear();
    h.refresh();
    const Str experimental = "Steam · Proton - Experimental", hotfix = "Steam · Proton Hotfix";
    if (!h.runners().contains(experimental) || !h.runners().contains(hotfix) || h.runnerPath(hotfix).isEmpty() ||
        h.standard() != "GE-Proton10-1") qFatal("Steam Protons");
    auto played = [&](Str id) {
        h.playTitle(id);
        if (!h.jobs.contains(id)) qFatal("Direct launch");
        wait([&] { return h.jobs.isEmpty() && !h.scanning; }, "game end");
    };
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
    drop(key("10"), key("30"), true, false); // a Linux game has no prefix
    if (h.steamPrefix(key("10")) != "10") qFatal("Missing prefix accepted");
    drop(h.games.firstKey(), key("20"), true, false); // a Mirrors game cannot enter Steam's prefix
    drop(key("30"), key("20"), true, true);           // explains the Linux version, then opens Steam
    if (!h.steamRun(key("30")).isEmpty()) qFatal("Linux game moved");
    drop(key("10"), key("20"), true, true);
    if (h.steamPrefix(key("10")) != "20" || h.steamChoice(key("10")) != "10") qFatal("Chosen prefix");
    if (h.anchors[key("10")] != h.anchors[key("20")]) qFatal("Grouping");
    h.selected = key("10");
    h.refresh();
    shot("steam-shared");
    played(key("10"));
    h.setSteamRun(key("10"), "proton", hotfix);
    if (h.steamProton(key("10")) != hotfix) qFatal("Chosen Proton");
    played(key("10"));
    // A Mirrors prefix works as well, and is protected while a Steam game uses it.
    auto box = h.games.first().box;
    drop(key("10"), box, true, true);
    if (h.steamFolder(key("10")) != pref(box) || h.canPurge(box) || h.steamUsers(box) != QStringList{"Hollow Skies"}) qFatal("Mirrors prefix");
    played(key("10"));
    h.setSteamRun(key("10"), "proton", {});
    h.shareSteam(key("10"), "10"); // as in Steam, nothing to confirm
    if (!h.steamRun(key("10")).isEmpty() || !h.settings["steamRuns"].toObject().isEmpty() || !h.headed(key("10"))) qFatal("Back to Steam");
    h.playTitle(key("10"));
    if (!h.jobs.isEmpty()) qFatal("Steam starts its own games");
    QThread::msleep(300);
    h.playTitle(tool);
    QThread::msleep(300);
    for (auto id : h.sources.keys()) if (h.category(id) == "Wine") { h.playTitle(id); h.forgetSource(id); }
    h.scanLaunchers(true);
    wait([&] { return !h.scanning; }, "last scan");
    if (h.sources.size() != 7 || QApplication::activeModalWidget()) qFatal("Forgotten program returned");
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
    fprintf(stderr, "PASS Steam prefixes, added programs, Linux filter, chosen prefix and Proton, refusals, back to Steam and Wine programs\n");
    h.close();
    return;
}
