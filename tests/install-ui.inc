// Run a fake setup through the normal launch path and answer the dialog that follows.
if (qEnvironmentVariableIsSet("MIRRORS_INSTALL_UI")) {
    auto until = [](std::function<bool()> ready, const char *what) {
        QElapsedTimer clock;
        clock.start();
        while (!ready()) {
            if (clock.elapsed() > 9000) qFatal("Timeout: %s", what);
            QApplication::processEvents(QEventLoop::AllEvents, 30);
        }
    };
    int asked = 0;
    Str press;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &h, [&] {
        auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        auto list = d ? d->findChild<QListWidget *>("installed") : nullptr;
        if (!list) return;
        ++asked;
        if (list->count() != 2 || list->item(0)->checkState() != Qt::Checked || list->item(1)->checkState() == Qt::Checked ||
            !list->item(0)->data(Qt::UserRole).toString().endsWith("/Lantern/Lantern.exe")) qFatal("Suggestion");
        d->grab().save(root + "/installed.png");
        for (auto b : d->findChildren<QPushButton *>()) if (b->text() == press) { b->click(); return; }
        qFatal("Button");
    });
    answer.start(20);
    auto idle = [&] { return h.jobs.isEmpty() && h.workers.isEmpty() && h.searching.isEmpty() && !QApplication::activeModalWidget(); };
    auto settle = [&] {
        QElapsedTimer clock;
        clock.start();
        until([&] { return clock.elapsed() > 700 && idle(); }, "idle");
    };
    auto setup = h.add(root + "/samples/LanternSetup.exe", {}, false);
    auto box = h.games[setup].box;
    press = t("Atla", "Skip");
    h.launch(setup);
    settle();
    if (asked != 1 || h.games.size() != 1) qFatal("Skip %d", asked);
    h.launch(setup); // a second run must ask again although no file is new
    settle();
    if (asked != 2) qFatal("Repeat");
    press = t("Ekle ve oyna", "Add and play");
    h.detect(box, true);
    settle();
    if (asked != 3 || h.games.size() != 2 || h.members(box).size() != 2) qFatal("Manual search");
    // The game itself ran in between and asked nothing, since its neighbour was already offered.
    auto cancelled = h.add(root + "/samples/EmptySetup.exe", {}, false);
    h.launch(cancelled);
    settle();
    if (asked != 3 || !h.message->text().contains(t("Kurulan program bulunamadı", "No installed program found"))) qFatal("Empty result");
    fprintf(stderr, "PASS setup result offered, skipped, repeated, searched by hand, started, and an empty setup explained\n");
    h.close();
    return;
}
