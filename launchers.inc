// Games owned by Steam, Heroic, Lutris or a plain Wine prefix. clients.py reads their files.
J steamApps; // Steam app ID → options, prefix, folder, art. Read again on every scan, never saved.
bool scanning = false;
static const QStringList &clientNames() {
    static const QStringList names{"Steam", "Epic", "GOG", "Amazon", "Heroic", "Lutris", "Wine"};
    return names;
}
static bool validWine(const J &row) {
    auto file = row["target"].toString(), prefix = row["prefix"].toString();
    return QDir::isAbsolutePath(prefix) && QDir::cleanPath(file) == file && inside(file, prefix + "/drive_c") &&
           file.endsWith(".exe", Qt::CaseInsensitive) && !file.contains(QChar::Null);
}
bool launchWine(const J &row) {
    auto file = row["target"].toString();
    if (!validWine(row) || !QFileInfo(file).isFile() || !available("wine")) return false;
    QProcess proc;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("WINEPREFIX", row["prefix"].toString());
    proc.setProcessEnvironment(env);
    proc.setProgram(toolPath("wine"));
    proc.setArguments({file});
    proc.setWorkingDirectory(QFileInfo(file).absolutePath());
    proc.setStandardInputFile(QProcess::nullDevice());
    proc.setStandardOutputFile(QProcess::nullDevice());
    proc.setStandardErrorFile(QProcess::nullDevice());
    return proc.startDetached();
}
// Covers: a chosen or downloaded file first, then the picture Steam already keeps on disk.
QHash<Str, QPair<qint64, QPixmap>> artCache;
Str artPath(Str id) const {
    auto own = coverFile(id);
    if (QFileInfo::exists(own)) return own;
    auto row = sources.value(id).toObject();
    return row["source"] == "Steam" ? steamApps.value(row["target"].toString()).toObject()["art"].toString() : Str();
}
QPixmap artFor(Str id) {
    auto path = artPath(id);
    if (path.isEmpty()) return {};
    auto stamp = QFileInfo(path).lastModified().toMSecsSinceEpoch();
    auto &entry = artCache[path];
    if (entry.second.isNull() || entry.first != stamp) entry = {stamp, scaledArt(path, {400, 300})};
    return entry.second;
}
void nextCover() {
    if (!flag("covers", true) || testing || closing || !loadingCovers.isEmpty()) return;
    if (coversPaused.isValid() && coversPaused.elapsed() < 300000) return;
    auto missed = settings["coverMiss"].toObject();
    auto wanted = [&](Str id) {
        return artPath(id).isEmpty() && missed.value(id).toString() != sourceName(id);
    };
    for (auto &g : games) if (wanted(g.id)) { fetchCover(g.id, true); return; }
    for (auto id : sources.keys())
        if (clientNames().contains(category(id)) && wanted(id)) { fetchCover(id, true); return; }
}
void coverMenu(Str id) {
    QMenu menu(this);
    menu.addAction(t("Kapak bul", "Find cover"), [this, id] { fetchCover(id); });
    menu.addAction(t("Görsel seç", "From file"), [this, id] { pickCover(id); });
    menu.addAction(t("Kapağı kaldır", "Clear cover"), [this, id] { clearCover(id); })
        ->setEnabled(QFileInfo::exists(coverFile(id)));
    menu.exec(QCursor::pos());
}
void pickCover(Str id) {
    auto file = QFileDialog::getOpenFileName(this, "Mirrors", {}, "Images (*.png *.jpg *.jpeg *.webp)");
    if (file.isEmpty()) return;
    auto img = scaledArt(file, {480, 600});
    if (img.isNull()) { error(t("Bu resim açılamadı.", "Could not open this picture.")); return; }
    img.save(coverFile(id), "JPG", 90);
    refresh();
}
void clearCover(Str id) {
    QFile::remove(coverFile(id));
    // Do not fetch the picture again that the user just removed.
    auto missed = settings["coverMiss"].toObject();
    missed[id] = sourceName(id);
    settings["coverMiss"] = missed;
    commit();
}

// Look for games everywhere. A manual scan may add launchers and ask about Wine programs.
void scanLaunchers(bool manual, std::function<void()> done = {}) {
    if (scanning) return;
    scanning = true;
    if (manual) {
        discoverClients();
        note(t("Oyunlar aranıyor…", "Looking for games…"));
    }
    auto p = worker(60000);
    connect(p, &QProcess::finished, this, [=, this](int rc) {
        scanning = false;
        if (closing || p->property("cancelled").toBool()) return;
        auto result = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
        if (!rc && !result.isEmpty()) useScan(result, manual);
        if (done) done();
        nextCover();
    });
    connect(p, &QProcess::errorOccurred, this, [this](auto e) { if (e == QProcess::FailedToStart) scanning = false; });
    p->setStandardErrorFile(QProcess::nullDevice());
    p->start("/usr/bin/python3", {"-IB", root + "/bin/clients.py", "scan"});
}
bool hasClients() const {
    for (auto id : sources.keys()) if (clientNames().contains(category(id))) return true;
    return false;
}
void useScan(J result, bool manual) {
    steamApps = result["steam"].toObject();
    if (manual || hasClients()) {
        const QStringList owned{"Lutris", "Amazon", "Heroic"};
        for (auto id : sources.keys()) if (owned.contains(category(id))) sources.remove(id);
        for (auto v : result["games"].toArray()) {
            auto o = v.toObject();
            if (owned.contains(o["source"].toString()))
                rememberTitle(sources, o["source"].toString(), o["target"].toString(), o["name"].toString(), o["flatpak"].toBool());
        }
    }
    commit();
    if (!manual) return;
    int found = 0;
    for (auto id : sources.keys()) found += clientNames().contains(category(id));
    note(t("%1 oyun bulundu.", "%1 games found.").arg(found));
    offerWine(result["wine"].toArray());
}
void offerWine(QJsonArray rows) {
    auto seen = settings["wineSeen"].toArray();
    QJsonArray fresh;
    for (auto v : rows) {
        auto o = v.toObject();
        J row{{"source", "Wine"}, {"target", o["file"]}, {"prefix", o["prefix"]}, {"flatpak", false}};
        auto file = o["file"].toString();
        bool known = seen.contains(QJsonValue(file)) || sources.contains(sourceKey("Wine", file));
        for (auto &g : games) known |= g.file == file;
        if (known || !validWine(row)) continue;
        row["name"] = titleFor(file);
        fresh.append(row);
    }
    if (fresh.isEmpty()) return;
    QDialog d(this);
    d.setWindowTitle("Mirrors");
    d.resize(620, 400);
    auto l = vbox(&d);
    l->addWidget(label(t("Wine içinde uygulamalar bulundu", "Programs found inside Wine"), "h2"));
    auto text = label(t("Kütüphaneye eklemek istediklerini işaretle. Kendi Wine prefixlerinde açılırlar.",
                        "Tick the ones to add to the library. They open in their own Wine prefix."), "muted");
    text->setWordWrap(true);
    l->addWidget(text);
    auto list = new QListWidget;
    l->addWidget(list);
    for (auto v : fresh) {
        auto o = v.toObject();
        auto item = new QListWidgetItem(o["name"].toString() + "   ·   " +
                                        o["target"].toString().replace(QDir::homePath(), "~"), list);
        item->setToolTip(o["target"].toString());
        item->setCheckState(Qt::Unchecked);
        item->setData(Qt::UserRole, o);
    }
    auto bar = line();
    bar->addStretch();
    bar->addWidget(button(t("Şimdi değil", "Not now"), [&] { d.reject(); }));
    bar->addWidget(button(t("Ekle", "Add"), [&] { d.accept(); }, "primary"));
    l->addLayout(bar);
    if (!d.exec()) return;
    for (int i = 0; i < list->count(); ++i) {
        auto o = list->item(i)->data(Qt::UserRole).toJsonObject();
        auto file = o["target"].toString();
        if (list->item(i)->checkState() == Qt::Checked) sources[sourceKey("Wine", file)] = o;
        else seen.append(file); // offered once
    }
    settings["wineSeen"] = seen;
    commit();
}

// Steam prefixes
Str steamId(Str key) const {
    auto row = sources.value(key).toObject();
    return row["source"] == "Steam" ? row["target"].toString() : Str();
}
J steamApp(Str key) const { return steamApps.value(steamId(key)).toObject(); }
Str steamPrefix(Str key) const { return steamApp(key)["prefix"].toString(steamId(key)); }
Str prefixTitle(Str prefix) const {
    auto key = sourceKey("Steam", prefix);
    if (sources.contains(key)) return sourceName(key);
    return prefix.startsWith('/') ? QFileInfo(prefix).fileName() : "Steam " + prefix;
}
bool ownsPrefix(Str app) const { return !steamApps.value(app).toObject()["folder"].toString().isEmpty(); }
Str steamFolder(Str key) const {
    auto prefix = steamPrefix(key);
    return prefix.startsWith('/') ? prefix : steamApps.value(prefix).toObject()["folder"].toString();
}
void steamEdit(J request) {
    auto p = worker(90000);
    connect(p, &QProcess::started, this, [p, request] {
        p->write(QJsonDocument(request).toJson(QJsonDocument::Compact) + "\n");
        p->closeWriteChannel();
    });
    connect(p, &QProcess::finished, this, [=, this] {
        if (closing) return;
        auto o = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
        if (o["ok"].toBool()) {
            scanLaunchers(false, [this] { note(t("Steam ayarı kaydedildi.", "Steam setting saved.")); });
            return;
        }
        auto why = o["error"].toString();
        error(why == "game" ? t("Önce açık Steam oyununu kapat.", "Close the running Steam game first.")
              : why == "running" ? t("Steam kapanmadı. Elle kapatıp yeniden dene.", "Steam did not close. Quit it yourself and try again.")
              : why == "account" ? t("Steam hesabı bulunamadı. Steam’i bir kez açıp giriş yap.", "No Steam account found. Open Steam and sign in once.")
              : why == "prefix" ? t("Seçilen oyunun Proton prefixi yok. O oyunu Steam’de bir kez aç.",
                                    "The chosen game has no Proton prefix. Start that game once in Steam.")
              : t("Steam ayarı yazılamadı. Dosyan değişmedi.", "Could not write the Steam setting. Your file is unchanged."));
    });
    p->setStandardErrorFile(QProcess::nullDevice());
    note(t("Steam ayarı yazılıyor…", "Writing the Steam setting…"));
    p->start("/usr/bin/python3", {"-IB", root + "/bin/clients.py", "steam"});
}
void shareSteam(Str key, Str prefix) {
    auto app = steamId(key);
    if (app.isEmpty()) {
        note(t("Buraya yalnızca Steam oyunu bırakılabilir.", "Only Steam games can be dropped here."));
        return;
    }
    if (steamPrefix(key) == prefix) return;
    bool own = prefix == app;
    if (!own && !ownsPrefix(prefix)) {
        note(t("%1 henüz Proton ile açılmamış, prefixi yok.", "%1 has not run with Proton yet, so it has no prefix.").arg(prefixTitle(prefix)));
        return;
    }
    auto text = own ? t("%1 yeniden kendi prefixinde açılacak.", "%1 will use its own prefix again.").arg(sourceName(key))
                    : t("%1, %2 prefixinde açılacak.", "%1 will run in the prefix of %2.").arg(sourceName(key), prefixTitle(prefix));
    text += "\n\n" + t("Eski prefix ve içindeki kayıtlar silinmez, ama oyun yeni prefixteki kayıtları görür. Steam açıksa kapatılıp yeniden açılır.",
                       "The old prefix and its saves are not deleted, but the game sees the saves in the new prefix. If Steam is open, it restarts.");
    if (!own && !ownsPrefix(app))
        text += "\n\n" + t("Bu oyun Proton ile hiç açılmamış. Linux sürümünü oynuyorsan bunun etkisi olmaz.",
                           "This game never ran with Proton. If you play its Linux version, this has no effect.");
    if (!own && ownsPrefix(app) && steamApp(key)["proton"] != steamApps.value(prefix).toObject()["proton"])
        text += "\n\n" + t("İki oyun farklı Proton sürümü kullanıyor. Steam’de ikisine de aynı sürümü seç.",
                           "The two games use different Proton versions. Choose the same version for both in Steam.");
    if (confirm(t("Steam prefixi", "Steam prefix"), text, t("Uygula", "Apply")))
        steamEdit(J{{"app", app}, {"prefix", prefix}});
}
void prefixMenu(Str key) {
    QMenu menu(this);
    auto app = steamId(key), now = steamPrefix(key);
    auto add = [&](Str title, Str prefix) {
        auto a = menu.addAction(title, [this, key, prefix] { shareSteam(key, prefix); });
        a->setCheckable(true);
        a->setChecked(prefix == now);
    };
    add(t("Kendi prefixi", "Its own prefix"), app);
    menu.addSeparator();
    QMap<Str, Str> others;
    for (auto id : steamApps.keys())
        if (id != app && ownsPrefix(id) && sources.contains(sourceKey("Steam", id))) others[prefixTitle(id).toLower() + id] = id;
    for (auto id : others) add(prefixTitle(id), id);
    menu.exec(QCursor::pos());
}
void steamOptions(Str key) {
    QDialog d(this);
    d.setWindowTitle(t("Başlatma seçenekleri · ", "Launch options · ") + sourceName(key));
    d.setMinimumWidth(600);
    auto l = vbox(&d);
    auto edit = new QLineEdit(steamApp(key)["options"].toString());
    edit->setObjectName("steamOptions");
    edit->setPlaceholderText("DXVK_HUD=fps %command%");
    edit->setMaxLength(4000);
    edit->setCursorPosition(0);
    l->addWidget(edit);
    auto text = label(t("Steam’deki başlatma seçenekleri alanının aynısı. Steam açıksa kaydederken kapatılıp yeniden açılır.",
                        "The same field as the launch options in Steam. If Steam is open, saving restarts it."), "muted");
    text->setWordWrap(true);
    l->addWidget(text);
    auto bar = line();
    bar->addStretch();
    bar->addWidget(button(t("Vazgeç", "Cancel"), [&] { d.reject(); }));
    bar->addWidget(button(t("Kaydet", "Save"), [&] { d.accept(); }, "primary"));
    l->addLayout(bar);
    if (d.exec() && edit->text().trimmed() != steamApp(key)["options"].toString())
        steamEdit(J{{"app", steamId(key)}, {"options", edit->text().trimmed()}});
}
void forgetSource(Str key) {
    auto seen = settings["wineSeen"].toArray();
    seen.append(sources.value(key).toObject()["target"]);
    settings["wineSeen"] = seen;
    sources.remove(key);
    QFile::remove(coverFile(key));
    selected.clear();
    commit();
}
struct SourceAction { Str title; std::function<void()> run; bool on = true; Str style{}; };
QList<SourceAction> sourceActions(Str key) {
    QList<SourceAction> list{{t("▶  Oyna", "▶  Play"), [this, key] { playTitle(key); }, true, "primary"}};
    auto cat = category(key);
    if (cat == "Steam") {
        auto app = steamApp(key);
        auto folder = steamFolder(key), place = app["place"].toString();
        list << SourceAction{t("Prefix değiştir", "Change prefix"), [this, key] { prefixMenu(key); }, app["editable"].toBool()}
             << SourceAction{t("Başlatma seçenekleri", "Launch options"), [this, key] { steamOptions(key); }, app["editable"].toBool()}
             << SourceAction{t("Prefix klasörü", "Prefix folder"), [folder] { reveal(folder); }, !folder.isEmpty()}
             << SourceAction{t("Oyun klasörü", "Game folder"), [place] { reveal(place); }, !place.isEmpty()};
    }
    if (cat == "Wine") {
        auto file = sources.value(key).toObject()["target"].toString();
        list << SourceAction{t("Dosya konumu", "Location"), [file] { reveal(QFileInfo(file).absolutePath()); }};
    }
    if (cat != "emu") list << SourceAction{t("Kapak", "Cover"), [this, key] { coverMenu(key); }};
    if (cat == "Wine") list << SourceAction{t("Listeden çıkar", "Remove from list"), [this, key] { forgetSource(key); }, true, "danger"};
    return list;
}
void sourceMenu(Str key) {
    QMenu menu(this);
    for (auto &a : sourceActions(key)) menu.addAction(a.title.remove("▶  "), a.run)->setEnabled(a.on);
    menu.exec(QCursor::pos());
}
Str sourceNote(Str key) const {
    auto app = steamApp(key);
    if (app.isEmpty()) return category(key) == "emu" ? sources.value(key).toObject()["source"].toString() : category(key);
    if (steamPrefix(key) != steamId(key)) return "Prefix · " + prefixTitle(steamPrefix(key));
    return ownsPrefix(steamId(key)) ? t("Kendi prefixi", "Its own prefix") : t("Prefix yok", "No prefix");
}
QWidget *sourceDetails(Str key) {
    auto w = new QWidget;
    w->setObjectName("tools");
    auto l = vbox(w, 13);
    auto head = line();
    head->addWidget(label(sourceName(key), "h3"));
    head->addStretch();
    auto proton = steamApp(key)["proton"].toString();
    head->addWidget(label(sourceNote(key) + (proton.isEmpty() ? "" : "   ·   Proton " + proton), "muted"));
    l->addLayout(head);
    auto row = line();
    for (auto &a : sourceActions(key)) {
        if (a.style == "danger") row->addStretch();
        auto b = button(a.title, a.run, a.style);
        b->setEnabled(a.on);
        row->addWidget(b);
    }
    row->addStretch();
    l->addLayout(row);
    return w;
}
void externalTile(QHBoxLayout *row, Str key) {
    auto tile = new Tile;
    tile->b = key;
    tile->id = key;
    tile->title = sourceName(key);
    tile->subtitle = sourceNote(key);
    tile->origin = badgeText(key);
    tile->art = artFor(key);
    tile->setAccessibleName(tile->title + " · " + filterLabel(category(key)) + " · " + tile->subtitle);
    tile->setToolTip(tile->accessibleName());
    tile->current = selected == key;
    tile->delegated = true;
    auto app = steamId(key);
    tile->movable = !app.isEmpty() && steamApp(key)["editable"].toBool();
    tile->setAcceptDrops(!app.isEmpty());
    tile->dropped = [this, key](Str id) { QTimer::singleShot(0, this, [this, key, id] { if (id != key) shareSteam(id, steamPrefix(key)); }); };
    tile->external = [this](QStringList files) { for (auto &f : files) add(f, {}, false); };
    tile->action = [this, key] { playTitle(key); };
    tile->menu = [this, key] { QTimer::singleShot(0, this, [this, key] { sourceMenu(key); }); };
    tile->pick = [this, key] {
        setFocus();
        if (selected == key) return;
        selected = key;
        refresh();
    };
    row->addWidget(tile);
    tiles << tile;
}
// Steam games that share a prefix stay together under its name. Everything else follows as a grid.
bool sharedPrefix(Str key) const { return sharedNow.contains(steamPrefix(key)) && !steamId(key).isEmpty(); }
QSet<Str> sharedNow;
void countShared() {
    sharedNow.clear();
    for (auto id : sources.keys())
        if (auto app = steamId(id); !app.isEmpty() && steamPrefix(id) != app) sharedNow.insert(steamPrefix(id));
}
void showSources(QVBoxLayout *v, const QStringList &ids) {
    QHBoxLayout *row = nullptr;
    int column = 0;
    Str group;
    bool chosenHere = false;
    auto endRow = [&] {
        if (row) row->addStretch();
        row = nullptr;
        column = 0;
        if (chosenHere) v->addWidget(sourceDetails(selected));
        chosenHere = false;
    };
    for (const auto &id : ids) {
        auto next = sharedPrefix(id) ? steamPrefix(id) : Str();
        if (next != group) {
            endRow();
            group = next;
            if (!next.isEmpty()) {
                int n = std::count_if(ids.begin(), ids.end(), [&](Str x) { return sharedPrefix(x) && steamPrefix(x) == next; });
                auto header = new PrefixHeader;
                header->setObjectName("prefix");
                header->setAcceptDrops(true);
                header->setText("◉    PREFIX     /     " + prefixTitle(next).replace("&", "&&") + "     ·     Steam     ·     " +
                                t("%1 oyun", "%1 games").arg(n));
                header->receive = [this, next](Str key) { QTimer::singleShot(0, this, [this, next, key] { shareSteam(key, next); }); };
                header->addFiles = [this](QStringList files) { for (auto &f : files) add(f, {}, false); };
                v->addWidget(header);
            }
        }
        if (!row) {
            row = line();
            row->setSpacing(18);
            v->addLayout(row);
        }
        externalTile(row, id);
        anchors[id] = tiles.last();
        chosenHere |= id == selected;
        if (++column == cols) endRow();
    }
    endRow();
}
