QMap<Str, QStringList> scopes;
QMap<Str, QSet<Str>> before;
QSet<Str> stopping;
QSet<Str> scan(Str b) {
    QSet<Str> list;
    Str drive = pref(b) + "/drive_c";
    if (canonical(drive) != drive)
        return list;
    static QRegularExpression skip(
        "(?i)(^|/"
        ")(unins(tall)?[0-9]*|crash.*|unitycrash.*|vc_redist.*|dxsetup|redist.*|update(r)?|setup|.*"
        "crashreport.*)\\.exe$|/(temp|_redist|installer|windows|common "
        "files|programdata|microsoft/edge.*)/");
    for (auto dir : QDir(drive).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks)) {
        if (QStringList{"windows", "ProgramData", "Program Files/Common Files"}.contains(
                dir, Qt::CaseInsensitive))
            continue;
        QDirIterator it(drive + "/" + dir, {"*.exe"}, QDir::Files | QDir::NoSymLinks,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            auto path = it.next();
            if (!skip.match(path).hasMatch() && !path.contains("/Internet Explorer/") &&
                !path.contains("/Windows Media Player/") && !path.contains("/Windows NT/"))
                list.insert(path);
        }
    }
    return list;
}
void detect(Str b) {
    if (!boxes.contains(b) || busy(b) || closing)
        return;
    auto found = scan(b) - before.take(b);
    for (auto &g : games)
        found.remove(g.file);
    if (found.isEmpty() || testing)
        return;
    if (!isVisible())
        front();
    QDialog d(this);
    d.setWindowTitle("Mirrors");
    d.resize(585, 360);
    auto l = vbox(&d);
    l->addWidget(label(t("Yeni uygulamalar bulundu", "New programs found"), "h2"));
    l->addWidget(
        label(boxes[b].name + "  •  " +
                  t("Bu prefixe eklenecek dosyaları seç.", "Choose which files to add to this prefix."),
              "muted"));
    auto list = new QListWidget;
    l->addWidget(list);
    auto paths = found.values();
    paths.sort(Qt::CaseInsensitive);
    for (auto f : paths) {
        auto item = new QListWidgetItem(f.mid(pref(b).size() + 9), list);
        item->setCheckState(paths.size() == 1 ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole, f);
    }
    auto actions = line();
    actions->addStretch();
    actions->addWidget(button(t("Atla", "Skip"), [&] { d.reject(); }));
    actions->addWidget(button(t("Ekle", "Add"), [&] { d.accept(); }, "primary"));
    l->addLayout(actions);
    if (d.exec() == QDialog::Accepted && boxes.contains(b))
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->checkState() == Qt::Checked)
                add(list->item(i)->data(Qt::UserRole).toString(), b, false);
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
    for (auto g : games)
        if (g.file == file) {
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
            trash = false;
            selected = g.box;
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
    games.insert(id, Game{id, name, file, b, {}, 0, 0, boxes[b].defaults});
    selected = b;
    chosen[b] = id;
    trash = false;
    query.clear();
    search->clear();
    commit();
    if (flag("covers"))
        fetchCover(id, true);
    if (play) {
        launch(id);
    }
    return id;
}
void stopScopes(Str b) {
    auto units = scopes.take(b);
    if (units.isEmpty())
        return;
    // Only transient scopes created by this instance for this exact prefix.
    QProcess p;
    p.setStandardErrorFile(QProcess::nullDevice());
    p.start(toolPath("systemctl"), QStringList{"--user", "stop", "--no-block"} + units);
    p.waitForFinished(1800);
}
void stop(Str b) {
    if (!busy(b))
        return;
    stopping.insert(b);
    for (auto &j : jobs)
        if (j.box == b)
            j.stopping = true;
    stopScopes(b);
    for (auto &j : jobs)
        if (j.box == b) {
            QPointer<QProcess> proc = j.proc;
            QTimer::singleShot(3800, this, [proc] {
                if (proc && proc->state() != QProcess::NotRunning)
                    proc->terminate();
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
        games[id].seconds += s.clock.elapsed() / 1000;
    if (!busy(s.box)) {
        stopScopes(s.box);
        stopping.remove(s.box);
        if (!closing)
            QTimer::singleShot(400, this, [this, b = s.box] { detect(b); });
    }
    save();
    if (!closing) {
        refresh();
        if (rc != 0 && !s.stopping) {
            front();
            note(t("Çalıştırma hatası. Günlük: ", "Launch error. Log: ") + root + "/logs/" + id + ".log");
        }
    } else if (jobs.isEmpty())
        QTimer::singleShot(0, this, &QWidget::close);
}
void launch(Str id, Str configBox = {}) {
    bool config = !configBox.isEmpty();
    if (!config && !games.contains(id))
        return;
    Str b = config ? configBox : games[id].box;
    if (config)
        id = "cfg-" + b;
    if (closing || !boxes.contains(b) || jobs.contains(id) || stopping.contains(b) || boxes[b].trash)
        return;
    Str runner = root + "/runners/" + boxes[b].runner;
    if (!runners().contains(boxes[b].runner) || canonical(pref(b)) != pref(b)) {
        error(t("Prefix veya Proton bulunamadı. Prefix ayarlarını kontrol et.",
                "Prefix or Proton missing. Check prefix settings."));
        return;
    }
    Str file = config ? Str("winecfg") : games[id].file;
    if (busy(b) && members(b).size() == 1) {
        note(t("Önce açık işlemi durdur.", "Stop the active session first."));
        return;
    }
    if (!config && !QFileInfo(file).isFile()) {
        error(
            t("Dosya bulunamadı. Düzenle ile yeni konumunu seç.", "File missing. Use Edit to locate it."));
        return;
    }
    LaunchPlan plan;
    auto problem = makePlan(config ? J{} : games[id].launchOptions, plan);
    if (!problem.isEmpty()) {
        error(problem);
        return;
    }
    bool shared = busy(b);
    if (!shared)
        before[b] = scan(b);
    auto proc = new QProcess(this);
    auto env = QProcessEnvironment::systemEnvironment();
    for (auto k : env.keys())
        if (k.startsWith("WINE") || k.startsWith("PROTON") || k.startsWith("STEAM_COMPAT") ||
            k.startsWith("UMU_"))
            env.remove(k);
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
    proc->setProcessEnvironment(env);
    proc->setWorkingDirectory(config ? pref(b) : plan.cwd.isEmpty() ? QFileInfo(file).absolutePath() : plan.cwd);
    Str unit = "mirrors-" + b + "-" + uid() + ".scope";
    proc->setProcessChannelMode(QProcess::MergedChannels);
    proc->setStandardOutputFile(root + "/logs/" + id + ".log");
    connect(proc, &QProcess::finished, this,
            [this, id](int code, QProcess::ExitStatus) { finish(id, code); });
    connect(proc, &QProcess::errorOccurred, this, [this, id](auto e) {
        if (e == QProcess::FailedToStart)
            finish(id, -1);
    });
    jobs[id] = Session{proc, b, unit, {}, false};
    jobs[id].clock.start();
    scopes[b] << unit;
    if (!config)
        games[id].last = QDateTime::currentMSecsSinceEpoch();
    QStringList command{"--user", "--scope", "--collect", "--quiet", "--expand-environment=no",
                        "--unit=" + unit, "--"};
    command << plan.wrappers << toolPath("umu-run") << file << plan.args;
    proc->start(toolPath("systemd-run"), command);
    commit();
    note(t("Başlatılıyor  ·  ", "Launching  ·  ") + (config ? "Winecfg" : games[id].name) + "   /   " +
         boxes[b].runner);
}
void closeEvent(QCloseEvent *e) override {
    if (installer) {
        e->ignore();
        front();
        note(t("Önce indirmeyi tamamla.", "Finish the download first."));
        return;
    }
    if (!jobs.isEmpty()) {
        e->ignore();
        if (closing)
            return;
        if (!confirm("Mirrors",
                     t("Mirrors kapanınca açık oyunlar ve ilgili prefix işlemleri de kapanacak. "
                       "Kaydedilmemiş ilerleme kaybolabilir.",
                       "Closing Mirrors stops its running games and prefix processes. Unsaved progress may "
                       "be lost."),
                     t("Tümünü kapat", "Close all")))
            return;
        closing = true;
        for (auto b : boxes.keys())
            stop(b);
        return;
    }
    save();
    e->accept();
    qApp->quit();
}
