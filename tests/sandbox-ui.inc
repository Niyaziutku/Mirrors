// Turn the sandbox on for a prefix, then for all, then throw programs away.
if (qEnvironmentVariableIsSet("MIRRORS_SANDBOX_UI")) {
    auto until = [](std::function<bool()> ready, const char *what) {
        QElapsedTimer clock;
        clock.start();
        while (!ready()) {
            if (clock.elapsed() > 9000) qFatal("Timeout: %s", what);
            QApplication::processEvents(QEventLoop::AllEvents, 20);
        }
    };
    auto settle = [&] {
        until([&] { return h.jobs.isEmpty() && h.workers.isEmpty() && h.trials.isEmpty(); }, "idle");
        QThread::msleep(250); // the detached cleaner writes its order
    };
    auto later = [&h](std::function<void(QDialog *)> work) {
        QTimer::singleShot(80, &h, [work] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) qFatal("No dialog");
            work(d);
        });
    };
    auto part = [](QWidget *d, const char *name) {
        for (auto w : d->findChildren<QWidget *>()) if (w->property("part") == name) return w;
        qFatal("Part %s", name);
    };
    auto save = [](QDialog *d) { for (auto b : d->findChildren<QPushButton *>("primary")) if (b->text() == t("Kaydet", "Save")) { b->click(); return; } qFatal("Save"); };
    const auto home = QDir::homePath();
    if (h.programFolder(home + "/Games/Lantern/Binaries/Win64/Lantern.exe") != home + "/Games/Lantern" ||
        !h.programFolder(home + "/Downloads/Crack.exe").isEmpty() || !h.programFolder(home + "/x.exe").isEmpty() ||
        !h.programFolder(home + "/Games/bin/x.exe").startsWith(home + "/Games/bin") || !h.programFolder("/tmp/x.exe").isEmpty() ||
        !h.programFolder(root + "/bin/x.exe").isEmpty()) qFatal("Program folder");
    auto game = h.add(home + "/Games/Lantern/Binaries/Win64/Lantern.exe", {}, false);
    auto box = h.games[game].box;
    if (h.sandboxed(box)) qFatal("On by default");
    later([&](QDialog *d) {
        auto mode = static_cast<QComboBox *>(part(d, "sandboxMode"));
        mode->setCurrentIndex(mode->findData("on"));
        static_cast<QCheckBox *>(part(d, "sandboxNet"))->setChecked(true);
        d->grab().save(root + "/sandbox-prefix.png");
        save(d);
    });
    h.editBox(box);
    if (!h.sandboxed(box) || !h.sandboxFor(box)["net"].toBool() || h.sandboxFor(box)["sound"].toBool()) qFatal("Prefix sandbox");
    h.games[game].launchOptions = J{{"env", "DXVK_HUD=fps"}, {"wrap", "gamescope\n-f\n--\ngamemoderun"}, {"args", "-window"}};
    h.grab().save(root + "/sandbox-library.png");
    h.launch(game);
    settle();
    // Turning it off asks first.
    later([&](QDialog *d) {
        auto mode = static_cast<QComboBox *>(part(d, "sandboxMode"));
        mode->setCurrentIndex(mode->findData(""));
        later([](QDialog *ask) { static_cast<QMessageBox *>(ask)->buttons().last()->click(); });
        save(d);
        if (!d->isVisible()) qFatal("Closed without consent");
        d->reject();
    });
    h.editBox(box);
    if (!h.sandboxed(box)) qFatal("Left the sandbox");
    h.boxes[box].sandbox = {};
    h.settings["sandbox"] = J{{"all", true}, {"sound", true}};
    h.games[game].launchOptions = {};
    h.launch(game);
    settle();
    later([&](QDialog *d) {
        auto tabs = d->findChild<QTabWidget *>();
        for (int i = 0; i < tabs->count(); ++i) if (tabs->tabText(i) == "Sandbox") tabs->setCurrentIndex(i);
        static_cast<QCheckBox *>(part(d, "sandboxAll"))->setChecked(true);
        QApplication::processEvents();
        d->grab().save(root + "/sandbox-settings.png");
        d->reject();
    });
    h.settingsPanel();
    h.settings["sandbox"] = J{};
    // The files a throwaway program leaves are listed before they disappear.
    later([&](QDialog *d) {
        d->grab().save(root + "/sandbox.png");
        if (!static_cast<QCheckBox *>(part(d, "sandboxFolder"))->isChecked()) qFatal("Folder choice");
        static_cast<QPushButton *>(d->findChild<QPushButton *>("primary"))->click();
    });
    h.tryProgram(h.games[game].file, box);
    if (h.jobs.size() != 1 || !h.busy(box)) qFatal("Throwaway start");
    QTimer files;
    bool listed = false;
    QObject::connect(&files, &QTimer::timeout, &h, [&] {
        auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!d) return;
        files.stop();
        if (d->findChild<QListWidget *>()->count() != 2) qFatal("Left files");
        d->grab().save(root + "/sandbox-files.png");
        listed = true;
        d->findChild<QPushButton *>("primary")->click();
    });
    files.start(20);
    until([&] { return listed; }, "left files");
    settle();
    int before = h.games.size();
    h.startTrial(home + "/Downloads/Crack.exe", {}, home + "/Downloads/Crack.exe", false, false);
    settle();
    if (!h.message->text().contains("Crack")) qFatal("Deleted note");
    h.startTrial(home + "/Downloads/Broken.exe", {}, home + "/Downloads/Broken.exe", false, false);
    settle();
    if (!h.message->text().contains(t("program açılmadı", "was not opened"))) qFatal("Sandbox failure hidden: %s", qPrintable(h.message->text()));
    if (h.games.size() != before || h.boxes.size() != 1) qFatal("Throwaway program entered the library");
    // Sandboxes of one's own: several programs side by side, none in the library, and all gone in the end.
    h.sandboxBtn->click();
    h.grab().save(root + "/sandbox-empty.png");
    if (!h.shown.isEmpty()) qFatal("An ordinary prefix among the sandboxes");
    later([&](QDialog *d) { d->findChild<QPushButton *>("primary")->click(); });
    h.newSandbox();
    auto mine = h.selected;
    if (!h.made(mine) || !h.sandboxed(mine) || h.sandboxTarget() != mine) qFatal("New sandbox");
    auto first = h.add(home + "/Games/Lantern/Binaries/Win64/Lantern.exe", h.sandboxTarget(), false);
    auto second = h.add(home + "/Downloads/Crack.exe", h.sandboxTarget(), false);
    if (first == game || h.games[game].box != box || h.games[first].box != mine || h.members(mine).size() != 2) qFatal("Adding took the program out of its prefix");
    h.launch(first);
    h.launch(second);
    if (!h.jobs.contains(h.deskJob(mine))) qFatal("Desktop");
    until([&] { return h.jobs.size() == 1; }, "programs started");
    h.refresh();
    h.grab().save(root + "/sandbox-page.png");
    auto late = home + "/Downloads/Broken.exe";
    h.launch(h.add(late, mine, false));
    if (h.jobs.size() != 1 || !h.message->text().contains(t("sonra eklendi", "was added after"))) qFatal("Late program");
    h.libraryBtn->click();
    if (h.shown != QStringList{box} || h.add(h.games[game].file, {}, false) != game || h.sandboxView) qFatal("Sandbox in the library");
    QDir().mkpath(pref(mine) + "/locked/inner");
    ::chmod(QFile::encodeName(pref(mine) + "/locked").constData(), 0);
    later([](QDialog *ask) { for (auto b : static_cast<QMessageBox *>(ask)->buttons()) if (b->text() == t("Yok et", "Destroy")) { b->click(); return; } qFatal("Destroy"); });
    h.destroy(mine);
    until([&] { return !h.boxes.contains(mine); }, "destroyed");
    settle();
    if (h.games.size() != before || h.boxes.size() != 1 || QFileInfo::exists(pref(mine)) || !QFileInfo::exists(late)) qFatal("Not destroyed");
    fprintf(stderr, "PASS sandbox per prefix and for all, leaving asks, throwaway programs, own sandboxes with several programs, destroying, left files, failures and cleanup\n");
    h.close();
    return;
}
