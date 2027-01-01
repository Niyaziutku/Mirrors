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
            !list->item(0)->data(Qt::UserRole).toString().endsWith("/Lantern/Lantern.exe")) qFatal("Suggestion %d: %s", list->count(), qPrintable(list->item(0)->text()));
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
    // A setup that stays open: its game appears in the prefix meanwhile, once, without a question.
    auto open = h.add(root + "/samples/OpenSetup.exe", {}, false);
    auto place = h.games[open].box;
    h.launch(open);
    until([&] { return h.members(place).size() == 2; }, "game of an open setup");
    if (!h.busy(place) || asked != 3 || h.games[h.picked(place)].name != "Beacon" || !h.message->text().contains("Beacon")) qFatal("Live result");
    h.grab().save(root + "/installed-live.png");
    h.launch(h.picked(place));
    if (h.jobs.size() != 1 || !h.message->text().contains(t("kurulum penceresini", "setup window"))) qFatal("Started beside the setup");
    h.stop(place);
    settle();
    if (asked != 3 || h.members(place).size() != 2) qFatal("Asked twice");

    // Folders and files dropped on a prefix or on the window.
    auto accept = [&](QWidget *target, QStringList paths, std::function<void(QDialog *)> look) {
        QMimeData data;
        QList<QUrl> urls;
        for (auto &p : paths) urls << QUrl::fromLocalFile(p);
        data.setUrls(urls);
        QDragEnterEvent enter(QPointF(4, 4), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(target, &enter);
        QDropEvent drop(QPointF(4, 4), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(target, &drop);
        if (!drop.isAccepted()) qFatal("Drop refused");
        bool done = false;
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, &h, [&] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) return;
            timer.stop();
            d->grab().save(root + "/place.png");
            look(d);
            done = true;
            d->findChild<QPushButton *>("primary")->click();
        });
        timer.start(20);
        until([&] { return done; }, "add window");
        settle();
    };
    auto combo = [](QDialog *d) { for (auto c : d->findChildren<QComboBox *>()) if (c->property("part") == "place") return c; qFatal("Place"); };
    accept(h.anchors[place], {root + "/shelf/Pocket Game"}, [&](QDialog *d) {
        if (combo(d)->currentData().toString() != pref(place) + "/drive_c/Games") qFatal("Default folder");
    });
    auto pocket = pref(place) + "/drive_c/Games/Pocket Game/Pocket.exe";
    if (h.members(place).size() != 3 || h.games[h.picked(place)].file != pocket || !QFileInfo::exists(root + "/shelf/Pocket Game/Pocket.exe")) qFatal("Folder");
    accept(h.anchors[place], {root + "/samples/save.dat"}, [&](QDialog *d) {
        if (combo(d)->currentData().toString() != QFileInfo(pocket).absolutePath()) qFatal("Not beside the game");
    });
    if (!QFileInfo::exists(QFileInfo(pocket).absolutePath() + "/save.dat")) qFatal("File");
    int boxes = h.boxes.size();
    accept(&h, {root + "/shelf/Pocket Game"}, [&](QDialog *d) { if (!combo(d)->isHidden()) qFatal("Place for a new prefix"); });
    if (h.boxes.size() != boxes + 1 || h.members(h.selected).size() != 1 || h.games[h.picked(h.selected)].file == pocket) qFatal("Folder as a prefix");
    h.grab().save(root + "/place-library.png");
    fprintf(stderr, "PASS setup result offered, skipped, repeated, searched by hand, started, an empty setup explained, an open setup noticed, folders and files dropped\n");
    h.close();
    return;
}
