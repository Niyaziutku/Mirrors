int main(int argc, char **argv) {
    umask(0077);
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1"); // otherwise SDL swallows the logout signal
    QApplication app(argc, argv);
    app.setApplicationName("mirrors");
    app.setApplicationVersion(MIRRORS_VERSION);
    app.setApplicationDisplayName("Mirrors");
    app.setDesktopFileName("mirrors");
    app.setQuitOnLastWindowClosed(false);
    root = QDir::cleanPath(app.applicationDirPath() + "/..");
    app.setWindowIcon(QIcon(root + "/bin/mirrors.svg"));
    QIcon::setThemeName("breeze-dark");
    QStringList args = app.arguments().mid(1), paths;
    for (auto a : args)
        if (a.endsWith(".exe", Qt::CaseInsensitive))
            paths << QFileInfo(a).absoluteFilePath();
    Str serverName = "mirrors-" + Str::number(getuid()) + "-" +
                     QCryptographicHash::hash(root.toUtf8(), QCryptographicHash::Sha256).toHex().left(12);
    QLockFile lock(root + "/instance.lock");
    lock.setStaleLockTime(0);
    if (!lock.tryLock(250)) {
        QLocalSocket socket;
        socket.connectToServer(serverName);
        if (!socket.waitForConnected(2500))
            return 2;
        socket.write(QJsonDocument(QJsonArray::fromStringList(paths)).toJson(QJsonDocument::Compact) +
                     "\n");
        socket.waitForBytesWritten(1000);
        return 0;
    }
    QLocalServer srv;
    srv.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(serverName);
    if (!srv.listen(serverName))
        return 3;
    try {
        Hub h;
        auto openFiles = [&](QStringList files) {
            if (files.isEmpty()) {
                h.front();
                return;
            }
            for (auto f : files)
                h.add(f);
            if (!h.isVisible() && !h.tray)
                h.front();
        };
        QObject::connect(&srv, &QLocalServer::newConnection, &h, [&] {
            while (auto s = srv.nextPendingConnection()) {
                auto handle = [&, s] {
                    if (!s->canReadLine())
                        return;
                    QStringList l;
                    for (auto v : QJsonDocument::fromJson(s->readLine()).array())
                        if (v.isString())
                            l << v.toString();
                    openFiles(l);
                    s->disconnectFromServer();
                };
                QObject::connect(s, &QLocalSocket::readyRead, &h, handle);
                QObject::connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
                handle();
            }
        });
        if (qEnvironmentVariableIsSet("MIRRORS_QA")) {
            h.show();
#ifdef MIRRORS_TEST
#include "qa.inc"
#endif
        } else {
            openFiles(paths);
            auto look = [&h, last = std::make_shared<QElapsedTimer>()](auto state) {
                if (state != Qt::ApplicationActive || h.testing || (last->isValid() && last->elapsed() < 20000)) return;
                last->start();
                h.followClients();
            };
            QObject::connect(&app, &QGuiApplication::applicationStateChanged, &h, look);
            QTimer::singleShot(1500, &h, [&h] { if (!h.testing) h.nextCover(); });
        }
        if (!h.testing && paths.isEmpty() && h.couch["start"].toBool()) h.enterTV();
#ifdef MIRRORS_TEST
        if (qEnvironmentVariableIsSet("MIRRORS_FIXTURE") && !paths.isEmpty()) {
            auto wait = new QTimer(&h);
            QObject::connect(wait, &QTimer::timeout, &h, [&h] { if (h.jobs.isEmpty()) h.close(); });
            wait->start(50);
        }
#endif
        return app.exec();
    } catch (const std::exception &e) {
#ifdef MIRRORS_TEST
        if (qEnvironmentVariableIsSet("MIRRORS_FIXTURE"))
            return 1;
#endif
        QMessageBox::critical(nullptr, "Mirrors", e.what());
        return 1;
    }
}
