// Plugins ask before installing, and Remote Play opens a game and shows it to a second window.
if (qEnvironmentVariableIsSet("MIRRORS_REMOTE_UI")) {
    auto until = [](std::function<bool()> ready, const char *what) {
        QElapsedTimer clock;
        clock.start();
        while (!ready()) {
            if (clock.elapsed() > 12000) qFatal("Timeout: %s", what);
            QApplication::processEvents(QEventLoop::AllEvents, 20);
        }
    };
    auto part = [](QWidget *d, Str name) -> QWidget * {
        for (auto w : d->findChildren<QWidget *>()) if (w->property("part") == name) return w;
        qFatal("Part %s", qPrintable(name));
    };
    auto press = [&](QWidget *d, Str name) { static_cast<QPushButton *>(part(d, name))->click(); };
    auto words = [&](QWidget *d, Str name) { return static_cast<QLabel *>(part(d, name))->text(); };
    auto rest = [] { QEventLoop pause; QTimer::singleShot(120, &pause, &QEventLoop::quit); pause.exec(); };
    // Runs the plugin window while the steps go on, answering the package question as told.
    auto plugins = [&](std::function<void(QDialog *)> work) {
        QTimer::singleShot(60, &h, [&, work] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) qFatal("No plugin window");
            work(d);
            d->reject();
        });
        h.pluginsPanel();
    };
    auto answer = [&](bool yes, Str *asked) {
        auto timer = new QTimer(&h);
        QObject::connect(timer, &QTimer::timeout, &h, [=] {
            auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            timer->deleteLater();
            timer->stop();
            *asked = box->text();
            for (auto b : box->buttons()) if ((box->buttonRole(b) == QMessageBox::AcceptRole) == yes) { b->click(); return; }
        });
        timer->start(20);
    };
    const auto game = h.games.firstKey(), box = h.games[game].box;
    if (h.feature("sandbox") || h.feature("remote") || !h.sandboxBtn->isHidden()) qFatal("Plugins on by default");
    // A prefix that wants the sandbox never opens without it.
    h.boxes[box].sandbox = J{{"mode", "on"}};
    QTimer::singleShot(60, &h, [] { QApplication::activeModalWidget()->close(); });
    h.launch(game);
    if (!h.jobs.isEmpty()) qFatal("Opened without the sandbox");
    h.boxes[box].sandbox = {};
    Str asked;
    plugins([&](QDialog *d) {
        d->grab().save(root + "/plugins.png");
        answer(false, &asked);
        press(d, "plugin-sandbox");
        until([&] { return !asked.isEmpty() && h.workers.size() < 2; }, "question");
        rest();
        if (!asked.contains("gamescope") || h.feature("sandbox")) qFatal("Declined question");
        answer(true, &asked);
        press(d, "plugin-sandbox");
        until([&] { return h.feature("sandbox"); }, "sandbox plugin");
        press(d, "plugin-remote");
        answer(true, &asked);
        until([&] { return words(d, "plugin-remote-status").contains("sudo pacman -Syu --needed gst-libav steam-devices"); }, "failed packages");
        if (h.feature("remote")) qFatal("On without packages");
        QFile allow(root + "/allow");
        if (!allow.open(QIODevice::WriteOnly)) qFatal("Fixture");
        press(d, "plugin-remote");
        answer(true, &asked);
        until([&] { return h.feature("remote"); }, "remote plugin");
        rest();
        d->grab().save(root + "/plugins-on.png");
    });
    if (h.sandboxBtn->isHidden()) qFatal("Sandbox button");
    h.boxes[box].sandbox = J{{"mode", "on"}};
    plugins([&](QDialog *d) {
        press(d, "plugin-sandbox");
        if (!h.feature("sandbox") || !words(d, "plugin-sandbox-status").contains(h.boxes[box].name)) qFatal("Removed while in use");
        h.boxes[box].sandbox = {};
        press(d, "plugin-sandbox");
        if (h.feature("sandbox")) qFatal("Not removed");
    });
    if (!h.sandboxBtn->isHidden()) qFatal("Sandbox button stayed");

    h.settings["profile"] = J{{"name", "Deniz"}, {"id", "one"}};
    h.games[game].launchOptions = J{{"wrap", "gamescope\n-W\n1280\n--\ngamemoderun"}, {"args", "-window"}};
    h.playTogether();
    auto host = h.friendWindow.data();
    press(host, "share");
    rest();
    host->grab().save(root + "/remote.png");
    press(host, "begin");
    if (!h.jobs.contains(game)) qFatal("Game not started");
    auto code = static_cast<QLineEdit *>(part(host, "code"));
    until([&] { return code->text().startsWith("mirrorsplay3."); }, "code");
    rest();
    host->grab().save(root + "/remote-code.png");
    if (!code->isVisible()) qFatal("Hidden code");
    h.friendWindow = nullptr;
    h.settings["profile"] = J{{"name", "Ece"}, {"id", "two"}};
    h.setFeature("remote", false);
    h.playTogether();
    auto guest = h.friendWindow.data();
    if (!part(guest, "share")->isHidden()) qFatal("Remote Play without its plugin");
    press(guest, "join");
    static_cast<QLineEdit *>(part(guest, "input"))->setText(code->text());
    press(guest, "connect");
    if (!words(guest, "status").contains(t("Eklentiler", "Plugins"))) qFatal("No hint at the plugin");
    h.setFeature("remote", true);
    press(guest, "connect");
    until([&] { return QFileInfo::exists(root + "/viewed"); }, "viewer");
    rest();
    guest->grab().save(root + "/remote-guest.png");
    until([&] { return part(guest, "again")->isVisible(); }, "viewer closed"); // the first viewer ends by itself
    QFile::remove(root + "/viewed");
    press(guest, "again");
    until([&] { return QFileInfo::exists(root + "/viewed"); }, "viewer again");
    until([&] { return words(host, "status").contains("steam-devices"); }, "controller trouble");
    host->close();
    until([&] { return part(guest, "connect")->isVisible(); }, "closed bridge");
    guest->close();
    h.stop(box);
    until([&] { return h.workers.isEmpty() && h.jobs.isEmpty(); }, "shutdown");
    fprintf(stderr, "PASS plugins ask first and never drop the sandbox, Remote Play from both sides\n");
    h.close();
    return;
}
