// Folders, saves, mods or documents go into a prefix. installed.py copies them and names the programs inside.
struct Place { Str folder, title; };
// Only real folders of the prefix. Links that lead out of it are left alone.
QList<Place> places(Str b) const {
    const auto drive = pref(b) + "/drive_c";
    QList<Place> list;
    auto offer = [&](Str folder, Str title) {
        if ((folder == drive || inside(folder, drive)) && canonical(folder) == folder && QFileInfo(folder).isDir() &&
            std::none_of(list.cbegin(), list.cend(), [&](auto &p) { return p.folder == folder; })) list << Place{folder, title};
    };
    offer(drive + "/Games", t("Oyunlar", "Games") + "  ·  C:\\Games");
    for (auto &id : members(b)) offer(QFileInfo(games[id].file).absolutePath(), t("%1 klasörü", "Folder of %1").arg(games[id].name));
    for (auto user : QDir(drive + "/users").entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (user != "Public") {
            offer(drive + "/users/" + user + "/Desktop", t("Masaüstü", "Desktop"));
            offer(drive + "/users/" + user + "/Documents", t("Belgeler", "Documents"));
        }
    offer(drive, "C:\\");
    return list;
}
// Without a prefix the folder gets one of its own.
void addToPrefix(Str b, QStringList paths) {
    QStringList items;
    bool folders = false;
    for (auto &p : paths) {
        QFileInfo info(p);
        if (!info.exists() || canonical(p) == "/" || inside(root + "/", canonical(p) + "/") || canonical(p) == QDir::homePath()) continue;
        items << info.absoluteFilePath();
        folders |= info.isDir();
    }
    if (items.isEmpty()) { error(t("Bu klasör eklenemez.", "This folder cannot be added.")); return; }
    bool fresh = b.isEmpty();
    if (!fresh && (!boxes.contains(b) || boxes[b].trash)) return;
    if (!fresh && busy(b)) { note(t("Önce açık işlemi durdur.", "Stop the active session first.")); return; }
    if (!fresh && (canonical(pref(b)) != pref(b) || (QFileInfo(pref(b) + "/drive_c").isSymLink()) || !QDir().mkpath(pref(b) + "/drive_c/Games"))) {
        error(t("Prefix klasörü açılamadı.", "Could not open the prefix folder."));
        return;
    }
    QDialog d(this);
    d.setWindowTitle(t("Prefixe ekle", "Add to prefix"));
    d.setMinimumWidth(520);
    auto l = vbox(&d);
    auto name = QFileInfo(items.first()).fileName();
    l->addWidget(label((items.size() == 1 ? name : t("%1 öğe", "%1 items").arg(items.size())) + "  →  " + (fresh ? t("Yeni prefix", "New prefix") : boxes[b].name), "h3"));
    auto where = new QComboBox;
    where->setProperty("part", "place");
    if (fresh) where->hide();
    else {
        for (auto &p : places(b)) where->addItem(p.title, p.folder);
        // Loose files usually belong beside the game.
        auto game = QFileInfo(games.value(picked(b)).file).absolutePath();
        if (!folders && where->findData(game) >= 0) where->setCurrentIndex(where->findData(game));
    }
    auto row = line();
    row->addWidget(where, 1);
    auto other = button(t("Başka klasör", "Other folder"), [&] {
        auto drive = pref(b) + "/drive_c";
        auto path = canonical(QFileDialog::getExistingDirectory(&d, t("Prefixteki klasörü seç", "Choose a folder in the prefix"), where->currentData().toString()));
        if (path.isEmpty()) return;
        if (path != drive && !inside(path, drive)) { error(t("Bu prefixin C: sürücüsünden bir klasör seç.", "Choose a folder on drive C: of this prefix.")); return; }
        if (where->findData(path) < 0) where->addItem("C:" + path.mid(drive.size()).replace('/', '\\'), path);
        where->setCurrentIndex(where->findData(path));
    });
    other->setVisible(!fresh);
    row->addWidget(other);
    l->addLayout(row);
    auto link = check(t("Kopyalama, bağlantı kur  ·  Yer kaplamaz, asıl dosyalar kullanılır", "Link instead of copying  ·  Uses no space and works on the original files"), false);
    link->setProperty("part", "link");
    link->setVisible(fresh ? !settings["sandbox"].toObject()["all"].toBool() : !sandboxed(b)); // a link leads out of a sandbox
    l->addWidget(link);
    auto bar = line();
    bar->addStretch();
    bar->addWidget(button(t("Vazgeç", "Cancel"), [&] { d.reject(); }));
    bar->addWidget(button(t("Ekle", "Add"), [&] {
        QStringList taken;
        if (!fresh) for (auto &p : items) {
            QFileInfo target(where->currentData().toString() + "/" + QFileInfo(p).fileName());
            if ((target.exists() || target.isSymLink()) && target.absoluteFilePath() != p) taken << target.fileName();
        }
        if (!taken.isEmpty()) {
            if (link->isChecked()) { error(t("Bu adla bir öğe zaten var: %1", "An item with this name already exists: %1").arg(taken.join(", "))); return; }
            if (!confirm(t("Prefixe ekle", "Add to prefix"), t("Zaten var: %1. Aynı adlı dosyaların üzerine yazılsın mı?", "Already there: %1. Overwrite files with the same name?").arg(taken.join(", ")), t("Üzerine yaz", "Overwrite"))) return;
        }
        d.accept();
    }, "primary"));
    l->addLayout(bar);
    if (!d.exec()) return;
    if (fresh) {
        b = makeBox(titleFor(name + ".exe"));
        if (b.isEmpty() || !QDir().mkpath(pref(b) + "/drive_c/Games")) return;
        focusPrefix(b);
        commit();
    }
    if (busy(b)) { note(t("Önce açık işlemi durdur.", "Stop the active session first.")); return; }
    place(b, fresh ? pref(b) + "/drive_c/Games" : where->currentData().toString(), link->isChecked(), items);
}
QSet<Str> filling; // prefixes that receive files, closed for everything else meanwhile
void place(Str b, Str folder, bool link, QStringList items) {
    auto d = new QDialog(this);
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setWindowTitle(t("Prefixe ekle", "Add to prefix"));
    d->setMinimumWidth(420);
    auto l = vbox(d);
    l->addWidget(label(t("Kopyalanıyor…", "Copying…")));
    auto progress = new QProgressBar;
    progress->setRange(0, 0);
    l->addWidget(progress);
    l->addWidget(button(t("İptal", "Cancel"), [d] { d->reject(); }), 0, Qt::AlignRight);
    auto p = worker(43200000);
    p->setProperty("grace", 15000); // time to remove a half copy
    filling.insert(b);
    connect(d, &QDialog::rejected, p, [this, p] { cancelWorker(p); });
    auto data = std::make_shared<QByteArray>();
    connect(p, &QProcess::readyReadStandardOutput, d, [=] {
        while (p->canReadLine()) {
            auto text = p->readLine().trimmed();
            if (text.startsWith('{')) *data = text;
            else { progress->setRange(0, 100); progress->setValue(text.toInt()); }
        }
    });
    connect(p, &QProcess::errorOccurred, this, [=, this](auto e) { if (e == QProcess::FailedToStart) { filling.remove(b); d->close(); } });
    connect(p, &QProcess::finished, this, [=, this, shown = QPointer<QDialog>(d)](int rc, QProcess::ExitStatus s) {
        filling.remove(b);
        bool stopped = p->property("cancelled").toBool();
        if (shown) { shown->disconnect(p); shown->close(); }
        if (closing || !boxes.contains(b)) return;
        refresh();
        if (stopped) { note(t("Ekleme iptal edildi.", "Adding was cancelled.")); return; }
        if (rc || s != QProcess::NormalExit) { error(t("Dosyalar eklenemedi. Boş alanı ve klasör iznini kontrol et.", "Could not add the files. Check free space and folder permissions.")); return; }
        auto rows = QJsonDocument::fromJson(*data).object()["programs"].toArray();
        auto drive = pref(b) + "/drive_c";
        auto done = t("%1 prefixe eklendi  ·  ", "%1 added to the prefix  ·  ").arg(items.size() == 1 ? QFileInfo(items.first()).fileName() : t("%1 öğe", "%1 items").arg(items.size())) +
                    "C:" + (folder + "/").mid(drive.size()).replace('/', '\\');
        QSet<Str> have;
        for (auto &g : games) if (g.box == b) have.insert(g.file);
        QJsonArray list;
        for (auto v : rows) if (!have.contains(v.toObject()["file"].toString())) list.append(v);
        if (list.size() == 1) add(list[0].toObject()["file"].toString(), b, false);
        else if (!list.isEmpty()) offerInstalled(b, list, true);
        note(done);
    });
    p->setStandardErrorFile(QProcess::nullDevice());
    p->start("/usr/bin/python3", QStringList{"-IB", root + "/bin/installed.py", "place", pref(b), folder, link ? "link" : "copy"} + items);
    QTimer::singleShot(300, d, [d] { d->show(); }); // most copies on the same disk end before that
}
// What is dropped on a prefix, or on the window when b is empty. Programs are added where they are.
void drop(Str b, QStringList paths) {
    QStringList others, programs;
    for (auto &p : paths) (QFileInfo(p).isFile() && p.endsWith(".exe", Qt::CaseInsensitive) ? programs : others) << p;
    for (auto &p : programs) add(p, b, false);
    if (others.isEmpty()) return;
    if (b.isEmpty() && std::none_of(others.cbegin(), others.cend(), [](auto &p) { return QFileInfo(p).isDir(); })) {
        note(t("Dosyayı eklemek istediğin prefixin üstüne bırak.", "Drop the file onto the prefix it belongs to."));
        return;
    }
    // The file manager waits for the drop to end before it reacts again.
    QTimer::singleShot(0, this, [=, this] { addToPrefix(b, others); });
}
void chooseFolder(Str b) {
    auto path = QFileDialog::getExistingDirectory(this, t("Klasör ekle", "Add folder"), QDir::homePath());
    if (!path.isEmpty()) addToPrefix(b, {path});
}
void chooseFiles(Str b) {
    auto paths = QFileDialog::getOpenFileNames(this, t("Dosya ekle", "Add files"), QDir::homePath());
    if (!paths.isEmpty()) addToPrefix(b, paths);
}
