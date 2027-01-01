QMap<Str, QStringList> scopes;
QMap<Str, double> began;    // prefix → when its session started
QMap<Str, QStringList> ran; // prefix → EXE files started in that session
QSet<Str> searching;
QSet<Str> solo; // prefixes whose session cannot take a second program
QSet<Str> stopping;
// While a setup is open, look every few seconds. Many keep a window or the game open, and a sandbox desktop stays open anyway.
QSet<Str> watching;
void watch(Str b, QJsonArray before = {}, int pause = 5000) {
    watching.insert(b);
    QTimer::singleShot(testing ? 300 : pause, this, [=, this] {
        if (closing || !busy(b) || ran.value(b).isEmpty() || !boxes.contains(b)) { watching.remove(b); return; }
        auto p = worker(60000);
        auto took = std::make_shared<QElapsedTimer>();
        took->start();
        connect(p, &QProcess::errorOccurred, this, [=, this](auto e) { if (e == QProcess::FailedToStart) watching.remove(b); });
        connect(p, &QProcess::finished, this, [=, this](int rc) {
            auto o = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
            if (rc || closing || !boxes.contains(b) || !busy(b) || !o["setup"].toBool()) { watching.remove(b); return; }
            auto rows = o["programs"].toArray();
            // Twice the same: nothing is being written any more.
            if (!rows.isEmpty() && rows == before && !QApplication::activeModalWidget()) {
                bool known = std::any_of(games.cbegin(), games.cend(), [&](auto &g) { return g.box == b && g.file == rows[0].toObject()["file"].toString(); });
                if (!known) { ran.remove(b); offerInstalled(b, rows, true, true); }
                watching.remove(b); // a reinstalled game is left to the search at the end
                return;
            }
            watch(b, rows, qBound(5000, int(took->elapsed()) * 10, 30000));
        });
        p->setStandardErrorFile(QProcess::nullDevice());
        p->start("/usr/bin/python3", QStringList{"-IB", root + "/bin/installed.py", "live", pref(b), Str::number(began.value(b), 'f', 2)} + ran.value(b));
    });
}
// After a session, installed.py looks for what it left in the prefix. A setup always gets an answer.
void detect(Str b, bool manual = false) {
    if (!boxes.contains(b) || boxes[b].trash || busy(b) || closing || searching.contains(b)) return;
    auto since = manual ? 0. : began.take(b);
    auto files = ran.take(b);
    if (!manual && (since <= 0 || files.isEmpty())) return;
    searching.insert(b);
    if (manual) note(t("Kurulu programlar aranıyor…", "Looking for installed programs…"));
    auto p = worker(60000);
    connect(p, &QProcess::finished, this, [=, this](int rc) {
        searching.remove(b);
        if (closing || p->property("cancelled").toBool() || !boxes.contains(b) || boxes[b].trash) return;
        auto o = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
        if (rc || o.isEmpty()) {
            if (manual) note(t("Arama tamamlanamadı.", "The search did not finish."));
            return;
        }
        offerInstalled(b, o["programs"].toArray(), manual || o["setup"].toBool(), !manual);
    });
    connect(p, &QProcess::errorOccurred, this, [=, this](auto e) { if (e == QProcess::FailedToStart) searching.remove(b); });
    p->setStandardErrorFile(QProcess::nullDevice());
    p->start("/usr/bin/python3", QStringList{"-IB", root + "/bin/installed.py", pref(b), Str::number(since, 'f', 2)} + files);
}
// asked: the user ran a setup or pressed the button, so an empty result is worth saying.
// automatic: a clear winner goes straight into the prefix. Otherwise the user chooses.
void offerInstalled(Str b, QJsonArray rows, bool asked, bool automatic = false) {
    QSet<Str> have;
    for (auto &g : games) have.insert(g.file);
    auto seen = settings["exeSeen"].toArray();
    QJsonArray list;
    bool owned = false;
    for (auto v : rows) {
        auto file = v.toObject()["file"].toString();
        if (have.contains(file)) owned = true;
        else if (asked || !seen.contains(QJsonValue(file))) list.append(v);
    }
    if (list.isEmpty()) {
        if (asked) note(owned ? t("Kurulu programlar zaten kütüphanede.", "The installed programs are already in the library.")
                              : t("Kurulan program bulunamadı. Prefixe sağ tıkla → EXE ekle ile seç.",
                                  "No installed program found. Right-click the prefix → Add EXE."));
        return;
    }
    auto remember = [&] {
        for (auto v : list) {
            auto file = v.toObject()["file"];
            if (!seen.contains(file)) seen.append(file);
        }
        while (seen.size() > 2000) seen.removeFirst();
        settings["exeSeen"] = seen;
        save();
    };
    auto score = [&](int i) { return list[i].toObject()["score"].toInt(); };
    if (automatic && asked && !owned && score(0) >= 80 && (list.size() == 1 || score(0) - score(1) >= 10)) {
        remember();
        auto id = add(list[0].toObject()["file"].toString(), b, false);
        auto name = list[0].toObject()["name"].toString().simplified().left(80); // as its shortcut calls it
        if (!id.isEmpty() && !name.isEmpty()) {
            games[id].name = name;
            commit();
        }
        if (!id.isEmpty()) note(t("%1 kuruldu ve prefixe eklendi. Oyna’ya bas.", "%1 is installed and was added to the prefix. Press Play.").arg(games[id].name));
        return;
    }
    if (!isVisible()) front();
    QDialog d(this);
    d.setWindowTitle("Mirrors");
    d.resize(640, 380);
    auto l = vbox(&d);
    l->addWidget(label(list.size() == 1 ? t("Kurulan program bulundu", "Installed program found")
                                        : t("Kurulan programlar bulundu", "Installed programs found"), "h2"));
    auto text = label(boxes[b].name + "  •  " + t("En olası program işaretli. Bu prefixe eklenecekleri seç.",
                                                  "The most likely one is ticked. Choose what to add to this prefix."), "muted");
    text->setWordWrap(true);
    l->addWidget(text);
    auto view = new QListWidget;
    view->setObjectName("installed");
    l->addWidget(view);
    for (auto v : list) {
        auto file = v.toObject()["file"].toString();
        auto drive = pref(b) + "/drive_c/";
        auto shown = file.startsWith(drive) ? "C:/" + file.mid(drive.size()) : Str(file).replace(QDir::homePath(), "~");
        auto item = new QListWidgetItem(titleFor(file) + "   ·   " + shown, view);
        item->setToolTip(file);
        item->setCheckState(view->count() == 1 ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, file);
    }
    bool play = false;
    auto actions = line();
    actions->addStretch();
    actions->addWidget(button(t("Atla", "Skip"), [&] { d.reject(); }));
    actions->addWidget(button(t("Ekle", "Add"), [&] { d.accept(); }));
    auto start = button(t("Ekle ve oyna", "Add and play"), [&] { play = true; d.accept(); }, "primary");
    actions->addWidget(start);
    l->addLayout(actions);
    auto ticked = [view] {
        QStringList files;
        for (int i = 0; i < view->count(); ++i)
            if (view->item(i)->checkState() == Qt::Checked) files << view->item(i)->data(Qt::UserRole).toString();
        return files;
    };
    auto update = [&] { start->setEnabled(ticked().size() == 1); };
    connect(view, &QListWidget::itemChanged, &d, update);
    update();
    bool accepted = d.exec() == QDialog::Accepted;
    remember();
    if (!accepted || !boxes.contains(b)) return;
    auto files = ticked();
    for (int i = files.size(); i-- > 0;) add(files[i], b, play && files.size() == 1); // the best one ends up selected
}
Str makeBox(Str name, J defaults = {}) {
    LaunchPlan plan;
    auto problem = makePlan(defaults, plan);
    if (!problem.isEmpty()) {
        error(problem);
        return {};
    }
    Str b = slug(name);
    auto path = pref(b);
    if (canonical(root + "/prefixes") != root + "/prefixes" || !QDir().mkdir(path)) {
        error(t("Prefix oluşturulamadı.", "Could not create prefix."));
        return {};
    }
    boxes.insert(b, Box{b, name, standard(), false, defaults});
    return b;
}
Str add(Str path, Str b = {}, bool play = true) {
    Str file = canonical(path);
    if (!file.endsWith(".exe", Qt::CaseInsensitive) || !QFileInfo(file).isFile()) {
        error(t("Geçerli bir EXE seç.", "Select a valid EXE."));
        return {};
    }
    if (inside(file, root + "/runners") || inside(file, root + "/data")) {
        error(t("Çalışma ortamı dosyaları korumalı.", "Runtime files are protected."));
        return {};
    }
    // A program can be in the library and in a sandbox at once: trying it there must not take it out of its own prefix.
    for (auto g : games)
        if (g.file == file && (b.isEmpty() ? !made(g.box) || std::none_of(games.cbegin(), games.cend(), [&](auto &o) { return o.file == file && !made(o.box); })
                                           : g.box == b || (!made(b) && !made(g.box)))) {
            if (boxes[g.box].trash) {
                if (!confirm("Mirrors",
                             t("Bu prefix çöpte. Geri yüklensin mi?", "Restore this prefix from trash?"),
                             t("Geri yükle", "Restore")))
                    return {};
                boxes[g.box].trash = false;
            }
            if (!b.isEmpty() && g.box != b) {
                move(g.id, b);
                return g.id;
            }
            focusPrefix(g.box);
            chosen[g.box] = g.id;
            query.clear();
            search->clear();
            commit();
            if (play)
                launch(g.id);
            return g.id;
        }
    for (auto box : boxes)
        if (inside(file, pref(box.id))) {
            if (box.trash) {
                error(t("Önce prefixi geri yükle.", "Restore the prefix first."));
                return {};
            }
            b = box.id;
            break;
        }
    Str name = titleFor(file);
    if (name.isEmpty())
        name = "EXE";
    if (b.isEmpty())
        b = makeBox(name);
    if (!boxes.contains(b) || boxes[b].trash)
        return {};
    Str id = uid();
    games.insert(id, Game{id, name, file, b, {}, 0, 0, {}});
    focusPrefix(b);
    chosen[b] = id;
    query.clear();
    search->clear();
    commit();
    nextCover();
    if (play) {
        launch(id);
    }
    return id;
}
QSet<QProcess *> workers;
void cancelWorker(QProcess *p) {
    if (!workers.contains(p) || p->property("cancelled").toBool()) return;
    p->setProperty("cancelled", true);
    auto signalSession = [p](int sig) {
        auto pid = p->processId();
        // Only our private worker session, never the desktop or a shared Wine group.
        if (pid > 1 && ::getsid(pid) == pid && ::getpgid(pid) == pid)
            ::kill(-pid, sig);
        else if (p->state() == QProcess::Running) {
            if (sig == SIGTERM) p->terminate();
            else p->kill();
        }
    };
    signalSession(SIGTERM);
    auto grace = p->property("grace").toInt();
    QTimer::singleShot(grace ? grace : 1800, p, [signalSession]{ signalSession(SIGKILL); });
}
QProcess *worker(int timeoutMs) {
    auto p = new QProcess(this);
    p->setUnixProcessParameters(QProcess::UnixProcessFlag::CreateNewSession);
    workers.insert(p);
    auto done = [this,p] {
        workers.remove(p);
        if (installer == p) installer = nullptr;
        p->deleteLater();
        if (closing && workers.isEmpty() && jobs.isEmpty()) QTimer::singleShot(0,this,&QWidget::close);
    };
    connect(p,&QProcess::finished,this,done);
    connect(p,&QProcess::errorOccurred,this,[done](auto error){
        if (error == QProcess::FailedToStart) done();
    });
    connect(p,&QProcess::started,p,[p]{if (p->property("cancelled").toBool()) p->terminate();});
    QTimer::singleShot(timeoutMs,p,[this,p]{cancelWorker(p);});
    return p;
}
void stopScopes(Str b) {
    auto units = scopes.take(b);
    if (units.isEmpty()) return;
    QProcess p;
    p.setProgram("/usr/bin/timeout");
    p.setArguments(QStringList{"--kill-after=1","3",toolPath("systemctl"),"--user","stop","--no-block"} + units);
    p.setStandardErrorFile(QProcess::nullDevice());
    p.setStandardOutputFile(QProcess::nullDevice());
    p.startDetached();
}
void stop(Str b) {
    if (!busy(b) || stopping.contains(b) || filling.contains(b)) return;
    stopping.insert(b);
    stopScopes(b);
    for (auto &j : jobs) {
        if (j.box != b) continue;
        j.stopping = true;
        auto proc = j.proc;
        QTimer::singleShot(1000, proc, [proc] {
            if (proc->state() == QProcess::Running) proc->terminate();
        });
        QTimer::singleShot(4500, proc, [proc] {
            if (proc->state() == QProcess::Running) proc->kill();
        });
    }
    note(t("Bu prefix kapatılıyor…", "Stopping this prefix…"));
}
void finish(Str id, int rc) {
    if (!jobs.contains(id))
        return;
    auto s = jobs.take(id);
    s.proc->deleteLater();
    if (games.contains(id))
        games[id].seconds += s.credit();
    bool trial = trials.contains(s.sandbox);
    if (!busy(s.box)) {
        stopScopes(s.box);
        stopping.remove(s.box);
        if (!closing && !trial)
            QTimer::singleShot(400, this, [this, b = s.box] { detect(b); });
    }
    save();
    if (!closing) {
        if (!steamId(id).isEmpty()) scanLaunchers(false); // the first start creates a prefix
        refresh();
        auto blocked = s.sandbox.isEmpty() || !rc ? Str() : sandboxProblem(id);
        if (trial) {
            QFile::remove(root + "/logs/" + id + ".log");
            endTrial(s.sandbox, blocked);
            return;
        }
        if (!s.sandbox.isEmpty()) cleanSandbox(s.sandbox);
        if (!blocked.isEmpty()) {
            front();
            note(blocked);
        } else if (rc != 0 && !s.stopping) {
            front();
            auto why = steamProblem(id);
            note(!why.isEmpty() ? why : t("Çalıştırma hatası. Günlük: ", "Launch error. Log: ") + root + "/logs/" + id + ".log");
        }
    } else {
        if (!s.sandbox.isEmpty()) cleanSandbox(s.sandbox);
        if (jobs.isEmpty()) QTimer::singleShot(0, this, &QWidget::close);
    }
}
static QProcessEnvironment cleanEnvironment() {
    auto env = QProcessEnvironment::systemEnvironment();
    for (auto k : env.keys())
        if (k.startsWith("WINE") || k.startsWith("PROTON") || k.startsWith("STEAM_COMPAT") || k.startsWith("UMU_"))
            env.remove(k);
    return env;
}
// One session in its own systemd scope, so that stopping it reaches every process it started.
void start(Str id, Str b, Str unit, QProcessEnvironment env, Str folder, QStringList command) {
    auto proc = new QProcess(this);
    unit += "-" + uid() + ".scope";
    proc->setProcessEnvironment(env);
    proc->setWorkingDirectory(folder);
    proc->setProcessChannelMode(QProcess::MergedChannels);
    proc->setStandardOutputFile(root + "/logs/" + id + ".log");
    connect(proc, &QProcess::finished, this, [this, id](int code, QProcess::ExitStatus) { finish(id, code); });
    connect(proc, &QProcess::errorOccurred, this, [this, id](auto e) {
        if (e == QProcess::FailedToStart) finish(id, -1);
    });
    jobs[id] = Session{proc, b, unit, {}, false};
    jobs[id].clock.start();
    scopes[b] << unit;
    proc->start(toolPath("systemd-run"), QStringList{"--user", "--scope", "--collect", "--quiet", "--expand-environment=no",
                                                     "--property=TimeoutStopSec=4s", "--unit=" + unit, "--"} + command);
}
// Remote Play: remote.py runs the game in a gamescope window and offers only that window on a local port.
Str remoteWrap(LaunchPlan &plan, const J &spec) const {
    QStringList window, rest = plan.wrappers;
    auto at = std::find_if(rest.begin(), rest.end(), [](const Str &w) { return QFileInfo(w).fileName() == "gamescope"; });
    if (at != rest.end()) {
        int end = rest.indexOf("--", at - rest.begin());
        window = rest.mid(0, end);
        rest = end < 0 ? QStringList{} : rest.mid(end + 1);
    } else if (available("gamescope")) {
        auto size = screen() ? screen()->size() * screen()->devicePixelRatio() : QSize(1920, 1080);
        window = QStringList{toolPath("gamescope"), "-W", Str::number(size.width()), "-H", Str::number(size.height()), "-f"};
    } else return Str("gamescope") + t(" bulunamadı. Aracı kur veya seçimi kaldır.", " unavailable. Install it or clear its checkbox.");
    plan.wrappers = QStringList{"/usr/bin/python3", "-IB", root + "/bin/remote.py", "host",
                                Str::fromUtf8(QJsonDocument(spec).toJson(QJsonDocument::Compact)), "--"} + window + QStringList{"--"} + rest;
    return {};
}
void launch(Str id, Str configBox = {}, J remote = {}) {
    bool config = !configBox.isEmpty();
    if (!config && !games.contains(id))
        return;
    Str b = config ? configBox : games[id].box;
    if (config)
        id = "cfg-" + b;
    if (closing || !boxes.contains(b) || jobs.contains(id) || stopping.contains(b) || boxes[b].trash)
        return;
    auto runner = runnerPath(boxes[b].runner);
    if (runner.isEmpty() || canonical(pref(b)) != pref(b)) {
        error(t("Prefix veya Proton bulunamadı. Prefix ayarlarını kontrol et.",
                "Prefix or Proton missing. Check prefix settings."));
        return;
    }
    Str file = config ? Str("winecfg") : games[id].file;
    bool steamHere = std::any_of(jobs.cbegin(), jobs.cend(), [&](auto &j) { return j.box == b && j.unit.startsWith("mirrors-steam-"); });
    auto closed = sandboxFor(b);
    if (!closed.isEmpty() && needsSandbox()) return;
    if (!made(b) && busy(b) && (members(b).size() == 1 || steamHere || !closed.isEmpty())) {
        note(t("Önce açık işlemi durdur.", "Stop the active session first."));
        return;
    }
    if (!config && !QFileInfo(file).isFile()) {
        error(
            t("Dosya bulunamadı. Düzenle ile yeni konumunu seç.", "File missing. Use Edit to locate it."));
        return;
    }
    LaunchPlan plan;
    auto problem = makePlan(config ? J{} : effectiveOptions(games[id]), plan);
    if (!problem.isEmpty()) {
        error(problem);
        return;
    }
    if (!remote.isEmpty()) {
        problem = closed.isEmpty() ? remoteWrap(plan, remote) : t("Sandbox’taki oyun paylaşılamaz.", "A game in a sandbox cannot be shared.");
        if (!problem.isEmpty()) { error(problem); return; }
    }
    if (made(b) && !config) { launchInDesk(id, plan); return; }
    if (filling.contains(b)) { note(t("Dosyalar kopyalanıyor, bitmesini bekle.", "Files are being copied, wait for it to finish.")); return; }
    bool shared = busy(b);
    if (shared && solo.contains(b)) { // it was started when there was nothing to share it with
        note(t("Önce kurulum penceresini kapat, sonra Oyna’ya bas.", "Close the setup window first, then press Play."));
        return;
    }
    if (!shared) members(b).size() > 1 ? void(solo.remove(b)) : void(solo.insert(b));
    if (!shared) {
        began[b] = QDateTime::currentMSecsSinceEpoch() / 1000. - 1;
        ran.remove(b);
    }
    if (!config) ran[b] << file;
    if (!config && !watching.contains(b)) watch(b);
    auto env = cleanEnvironment();
    env.insert("WINEPREFIX", pref(b));
    env.insert("PROTONPATH", runner);
    env.insert("GAMEID", "umu-default");
    env.insert("UMU_FOLDERS_PATH", root + "/data");
    env.insert("XDG_DATA_HOME", root + "/data");
    env.insert("XDG_CONFIG_HOME", root + "/config");
    env.insert("XDG_STATE_HOME", root + "/state");
    env.insert("XDG_CACHE_HOME", root + "/cache");
    env.insert("WINEDLLOVERRIDES", "winemenubuilder.exe=d");
    env.insert("PYTHONDONTWRITEBYTECODE", "1");
    env.insert("PROTON_VERB", "run");
    env.insert("UMU_RUNTIME_UPDATE", flag("runtimeUpdates") ? "1" : "0");
    if (shared || members(b).size() > 1)
        env.insert("UMU_CONTAINER_NSENTER", "1");
    for (auto it = plan.vars.cbegin(); it != plan.vars.cend(); ++it)
        env.insert(it.key(), it.value());
    if (!closed.isEmpty()) {
        if (!config) games[id].last = QDateTime::currentMSecsSinceEpoch();
        auto session = uid(), folder = programFolder(file), here = QFileInfo(file).absolutePath();
        bool within = config || inside(file, pref(b));
        auto share = within ? Str() : folder.isEmpty() ? file : folder;
        auto cwd = config ? pref(b) : plan.cwd == share || inside(plan.cwd, share) || inside(plan.cwd, pref(b)) ? plan.cwd : here;
        closed["id"] = session;
        closed["prefix"] = pref(b);
        closed["proton"] = runner;
        closed["share"] = share;
        closed["cwd"] = cwd;
        start(id, b, "mirrors-" + b, cleanEnvironment(), root, sandboxCommand(closed, plan, {toolPath("umu-run"), file}, !config));
        jobs[id].sandbox = session;
        commit();
        note(t("Sandbox’ta açılıyor  ·  ", "Opening in a sandbox  ·  ") + (config ? "Winecfg" : games[id].name));
        return;
    }
    if (!config)
        games[id].last = QDateTime::currentMSecsSinceEpoch();
    start(id, b, "mirrors-" + b, env, config ? pref(b) : plan.cwd.isEmpty() ? QFileInfo(file).absolutePath() : plan.cwd,
          plan.wrappers + QStringList{toolPath("umu-run"), file} + plan.args);
    commit();
    note(t("Başlatılıyor  ·  ", "Launching  ·  ") + (config ? "Winecfg" : games[id].name) + "   /   " +
         boxes[b].runner);
}
void closeEvent(QCloseEvent *e) override {
    if (!deleting.isEmpty()) { e->ignore(); return; }
    if (!jobs.isEmpty() || !workers.isEmpty()) {
        e->ignore();
        if (closing) return;
        if (!jobs.isEmpty() && !confirm("Mirrors",
                  t("Açık Mirrors oyunları durdurulacak. Kaydedilmemiş ilerleme kaybolabilir.",
                    "Running Mirrors games will stop. Unsaved progress may be lost."),
                  t("Tümünü kapat", "Close all"))) return;
        closing = true;
        for (auto p : workers.values()) cancelWorker(p);
        QSet<Str> open;
        for (auto &j : jobs) open.insert(j.box);
        for (auto &b : open) stop(b);
        if (jobs.isEmpty() && workers.isEmpty()) QTimer::singleShot(0,this,&QWidget::close);
        return;
    }
    save();
    e->accept();
    qApp->quit();
}
