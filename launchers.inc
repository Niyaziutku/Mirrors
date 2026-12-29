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
    oldSteam = result["left"].toArray();
    if (manual || hasClients()) {
        // Programs the player added to Steam by hand have no manifest, only this list.
        for (auto id : sources.keys()) if (addedToSteam(steamId(id))) sources.remove(id);
        for (auto it = steamApps.constBegin(); it != steamApps.constEnd(); ++it) {
            auto o = it.value().toObject();
            if (addedToSteam(it.key())) rememberTitle(sources, "Steam", it.key(), o["name"].toString(), o["flatpak"].toBool());
            auto key = sourceKey("Steam", it.key());
            if (!sources.contains(key)) continue;
            auto row = sources[key].toObject();
            if (o["native"].toBool()) row["native"] = true;
            else row.remove("native");
            sources[key] = row;
        }
        const QStringList owned{"Lutris", "Amazon", "Heroic"};
        for (auto id : sources.keys()) if (owned.contains(category(id))) sources.remove(id);
        for (auto v : result["games"].toArray()) {
            auto o = v.toObject();
            if (owned.contains(o["source"].toString()))
                rememberTitle(sources, o["source"].toString(), o["target"].toString(), o["name"].toString(), o["flatpak"].toBool(), o["native"].toBool());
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

// Steam prefixes. Steam's own files are only read. A prefix or Proton chosen here is kept in
// settings["steamRuns"] and handed to the game when Mirrors starts it.
QJsonArray oldSteam; // prefixes whose game is no longer installed
bool oldOpen = false;
static Str boxOf(const Str &prefix) { return prefix.startsWith("box:") ? prefix.mid(4) : Str(); }
Str steamId(Str key) const {
    auto row = sources.value(key).toObject();
    return row["source"] == "Steam" ? row["target"].toString() : Str();
}
static bool addedToSteam(const Str &app) { return app.toLongLong() >= 1LL << 31; }
J steamApp(Str key) const { return steamApps.value(steamId(key)).toObject(); }
J steamRun(Str key) const {
    auto app = steamId(key);
    if (app.isEmpty()) return {};
    auto run = settings["steamRuns"].toObject()[app].toObject();
    auto box = boxOf(run["prefix"].toString());
    if (!box.isEmpty() && (!boxes.contains(box) || boxes[box].trash)) run.remove("prefix");
    if (run["prefix"].toString().isEmpty() && run["proton"].toString().isEmpty()) return {};
    // Steam replaced the Windows build with the Linux one: the choice waits until Proton is back.
    if (auto app = steamApp(key); app["flatpak"].toBool() || (app["native"].toBool() && app["exe"].toString().isEmpty())) return {};
    return run;
}
void setSteamRun(Str key, Str field, Str value) {
    auto all = settings["steamRuns"].toObject();
    auto run = all[steamId(key)].toObject();
    if (value.isEmpty()) run.remove(field);
    else run[field] = value;
    if (run.isEmpty()) all.remove(steamId(key));
    else all[steamId(key)] = run;
    settings["steamRuns"] = all;
    commit();
}
// The Linux build runs without a prefix, unless the player asked Mirrors for Proton.
bool isNative(Str key) const { return sources.value(key).toObject()["native"].toBool() && steamRun(key).isEmpty(); }
Str steamChoice(Str key) const { return steamApp(key)["prefix"].toString(steamId(key)); } // what Steam itself uses
Str steamPrefix(Str key) const {
    auto mine = steamRun(key)["prefix"].toString();
    return mine.isEmpty() ? steamChoice(key) : mine;
}
J oldPrefix(Str id) const {
    for (auto v : oldSteam) if (v.toObject()["id"] == id) return v.toObject();
    return {};
}
Str prefixTitle(Str prefix) const {
    if (auto box = boxOf(prefix); !box.isEmpty()) return boxes.value(box).name;
    if (prefix.startsWith('/')) return QFileInfo(prefix).fileName();
    auto key = sourceKey("Steam", prefix);
    auto name = sources.contains(key) ? sourceName(key) : oldPrefix(prefix)["name"].toString();
    return name.isEmpty() ? "Steam " + prefix : name;
}
Str prefixFolder(Str prefix) const {
    if (prefix.isEmpty()) return {};
    if (auto box = boxOf(prefix); !box.isEmpty()) return pref(box);
    if (prefix.startsWith('/')) return prefix;
    auto own = steamApps.value(prefix).toObject()["folder"].toString();
    return own.isEmpty() ? oldPrefix(prefix)["folder"].toString() : own;
}
bool ownsPrefix(Str app) const { return !prefixFolder(app).isEmpty(); }
Str steamFolder(Str key) const { return prefixFolder(steamPrefix(key)); }
// The Proton that looks after a prefix: that of its Mirrors box, else the one Steam uses for its game.
Str prefixProton(Str prefix) const {
    if (auto box = boxOf(prefix); !box.isEmpty()) return boxes.value(box).runner;
    return steamApps.value(prefix).toObject()["proton"].toString();
}
Str steamProton(Str key) const {
    auto mine = steamRun(key)["proton"].toString();
    if (!mine.isEmpty()) return mine;
    auto shared = prefixProton(steamPrefix(key));
    return shared.isEmpty() ? steamApp(key)["proton"].toString() : shared;
}
QStringList steamUsers(Str box) const {
    QStringList names;
    auto all = settings["steamRuns"].toObject();
    for (auto id : sources.keys())
        if (auto app = steamId(id); !app.isEmpty() && all[app].toObject()["prefix"] == "box:" + box) names << sourceName(id);
    return names;
}
void steamPage(Str key) {
    auto app = steamId(key);
    if (addedToSteam(app)) app = clientArgs("Steam", app).value(0).section('/', -1);
    bool flat = sources.value(key).toObject()["flatpak"].toBool();
    QStringList args{"steam://gameproperties/" + app};
    if (flat) args = QStringList{"run", "com.valvesoftware.Steam"} + args;
    if (!dispatch(toolPath(flat ? "flatpak" : "steam"), args)) error(t("Steam açılamadı.", "Could not open Steam."));
}
// Says why Mirrors cannot start this game itself, so that a choice is never silently ignored.
bool steamReady(Str key) {
    auto app = steamApp(key);
    if (jobs.contains(key)) {
        note(t("Önce açık oyunu durdur.", "Stop the running game first."));
        return false;
    }
    if (app["flatpak"].toBool()) {
        note(t("Flatpak Steam oyunlarında prefix ve Proton yalnızca Steam’den seçilebilir.",
               "For Flatpak Steam, prefix and Proton can only be chosen in Steam."));
        return false;
    }
    if (!app["exe"].toString().isEmpty()) return true;
    if (!app["native"].toBool()) {
        note(t("Oyunun EXE dosyası bulunamadı. Oyunu Steam’de bir kez aç, sonra yenile.",
               "The game's EXE was not found. Start it once in Steam, then refresh."));
        return false;
    }
    if (confirm(sourceName(key), t("Bu oyunun Linux sürümü kurulu, bu yüzden Proton ve prefix kullanmıyor.\n\nProton ile oynamak istersen "
                                   "Steam → Özellikler → Uyumluluk bölümünden bir Proton seç. Steam Windows sürümünü indirir.",
                                   "The Linux version of this game is installed, so it uses no Proton and no prefix.\n\nTo play with Proton, "
                                   "choose one under Steam → Properties → Compatibility. Steam then downloads the Windows version."),
                t("Steam’de aç", "Open in Steam"))) steamPage(key);
    return false;
}
void shareSteam(Str key, Str prefix) {
    auto app = steamId(key);
    if (app.isEmpty()) {
        note(t("Steam prefixine yalnızca Steam oyunu bırakılabilir.", "Only Steam games can be dropped on a Steam prefix."));
        return;
    }
    if (steamPrefix(key) == prefix || !steamReady(key)) return;
    if (prefix == steamChoice(key)) { // back to what Steam does
        setSteamRun(key, "prefix", {});
        note(t("%1 yeniden Steam’deki prefixini kullanacak.", "%1 uses its prefix from Steam again.").arg(sourceName(key)));
        return;
    }
    bool own = prefix == app;
    if (!own && !QFileInfo(prefixFolder(prefix)).isDir()) {
        note(t("%1 henüz Proton ile açılmamış, prefixi yok.", "%1 has not run with Proton yet, so it has no prefix.").arg(prefixTitle(prefix)));
        return;
    }
    auto text = t("%1, Mirrors’tan açıldığında %2 prefixini kullanacak.", "When started from Mirrors, %1 will use the prefix of %2.")
                    .arg(sourceName(key), prefixTitle(prefix));
    text += "\n\n" + t("Steam’deki ayarlar değişmez. Steam’den açarsan oyun eski prefixinde çalışır. Kayıtlar prefixte duruyorsa oyun yeni "
                       "prefixteki kayıtları görür, eskileri silinmez.",
                       "Nothing changes in Steam. Started from Steam, the game still uses its old prefix. Saves kept inside a prefix do not "
                       "move: the game sees those of the new one and the old ones stay.");
    if (confirm(t("Steam prefixi", "Steam prefix"), text, t("Uygula", "Apply"))) setSteamRun(key, "prefix", prefix);
}
void prefixMenu(Str key) {
    if (!steamReady(key)) return;
    QMenu menu(this);
    auto app = steamId(key), now = steamPrefix(key), usual = steamChoice(key);
    auto add = [&](Str title, Str prefix) {
        auto a = menu.addAction(title.replace("&", "&&"), [this, key, prefix] { shareSteam(key, prefix); });
        a->setCheckable(true);
        a->setChecked(prefix == now);
    };
    add(t("Steam’deki gibi", "As in Steam") + (usual == app ? Str() : " · " + prefixTitle(usual)), usual);
    if (usual != app) add(t("Kendi prefixi", "Its own prefix"), app);
    QMap<Str, Str> steam, mine;
    for (auto id : steamApps.keys())
        if (id != app && id != usual && ownsPrefix(id) && sources.contains(sourceKey("Steam", id))) steam[prefixTitle(id).toLower() + id] = id;
    for (auto v : oldSteam)
        if (auto id = v.toObject()["id"].toString(); id != usual && id == now) steam[prefixTitle(id).toLower() + id] = id;
    for (auto &b : boxes) if (!b.trash && !b.hidden) mine[b.name.toLower() + b.id] = "box:" + b.id;
    if (!steam.isEmpty()) menu.addSection("Steam");
    for (auto id : steam) add(prefixTitle(id), id);
    if (!mine.isEmpty()) menu.addSection("Mirrors");
    for (auto id : mine) add(prefixTitle(id), id);
    menu.exec(QCursor::pos());
}
void protonMenu(Str key) {
    if (!steamReady(key)) return;
    QMenu menu(this);
    auto now = steamRun(key)["proton"].toString();
    auto add = [&](Str title, Str runner) {
        auto a = menu.addAction(title.replace("&", "&&"), [this, key, runner] {
            setSteamRun(key, "proton", runner);
            note(runner.isEmpty() ? t("%1 yeniden Steam’deki Proton ile açılacak.", "%1 uses the Proton from Steam again.").arg(sourceName(key))
                                  : t("%1, Mirrors’tan %2 ile açılacak. Steam ayarı değişmedi.", "%1 will run with %2 from Mirrors. Steam is unchanged.")
                                        .arg(sourceName(key), runner));
        });
        a->setCheckable(true);
        a->setChecked(runner == now);
    };
    auto usual = steamApp(key)["proton"].toString();
    add(t("Steam’deki gibi", "As in Steam") + (usual.isEmpty() ? Str() : " · " + usual), {});
    menu.addSeparator();
    for (auto &r : runners()) add(r, r);
    menu.exec(QCursor::pos());
}
// Starts the Windows game the way Steam does, only with the prefix and Proton chosen here.
void launchSteam(Str key) {
    auto app = steamId(key), prefix = steamPrefix(key), box = boxOf(prefix);
    if (closing || jobs.contains(key) || stopping.contains(key)) return;
    if (!steamReady(key)) return;
    auto folder = prefixFolder(prefix);
    if (!folder.isEmpty() && !QFileInfo(folder).isDir()) folder.clear();
    if (folder.isEmpty() && prefix != app) {
        error(t("Seçilen prefix artık yok. Prefix değiştir ile yenisini seç.", "The chosen prefix is gone. Pick another with Change prefix."));
        return;
    }
    if (!box.isEmpty() && sandboxed(box)) {
        error(t("Bu prefix sandbox’ta açılıyor, Steam oyunu Steam’e ulaşamaz. Başka bir prefix seç.",
                "This prefix runs in a sandbox, where a Steam game cannot reach Steam. Choose another prefix."));
        return;
    }
    if (!box.isEmpty() && busy(box)) {
        note(t("Önce açık işlemi durdur.", "Stop the active session first."));
        return;
    }
    auto name = steamRun(key)["proton"].toString();
    if (name.isEmpty() && !box.isEmpty()) name = boxes[box].runner;
    auto proton = name.isEmpty() ? steamApps.value(prefix).toObject()["tool"].toString() : runnerPath(name);
    if (!name.isEmpty() && proton.isEmpty()) {
        error(t("Seçilen Proton artık yok. Proton seç ile yenisini belirle.", "The chosen Proton is gone. Pick another with Choose Proton."));
        return;
    }
    // Steam's launch options still apply. The prefix in them is replaced by the one chosen here.
    J options;
    LaunchPlan plan;
    auto problem = readLine(steamApp(key)["options"].toString(), options);
    static const QRegularExpression data(R"((?:^|\n)STEAM_COMPAT_DATA_PATH=[^\n]*)");
    options["env"] = options["env"].toString().remove(data).trimmed();
    if (problem.isEmpty()) problem = makePlan(options, plan);
    if (!problem.isEmpty()) plan = {};
    auto env = cleanEnvironment();
    env.insert("WINEDLLOVERRIDES", "winemenubuilder.exe=d");
    for (auto it = plan.vars.cbegin(); it != plan.vars.cend(); ++it) env.insert(it.key(), it.value());
    QStringList command = plan.wrappers;
    command << "/usr/bin/python3" << "-IB" << root + "/bin/clients.py" << "run" << app << folder << proton << plan.args;
    start(key, box.isEmpty() ? key : box, "mirrors-steam-" + app, env, QDir::homePath(), command);
    commit();
    note(t("Başlatılıyor  ·  ", "Launching  ·  ") + sourceName(key) + "   /   " + prefixTitle(prefix) +
         (problem.isEmpty() ? Str() : "\n" + t("Steam’deki başlatma seçenekleri uygulanamadı: ", "Steam's launch options were skipped: ") + problem));
}
Str steamProblem(Str key) const {
    QFile log(root + "/logs/" + key + ".log");
    if (steamId(key).isEmpty() || !log.open(QIODevice::ReadOnly)) return {};
    static const QRegularExpression why(R"(^Mirrors: (exe|proton|prefix|runtime)\b ?(.*)$)", QRegularExpression::MultilineOption);
    auto m = why.match(Str::fromUtf8(log.read(1 << 16)));
    if (!m.hasMatch() || m.captured(2).startsWith("/")) return {};
    auto kind = m.captured(1);
    return kind == "runtime" ? t("%1 eksik. Steam → Kütüphane → Araçlar bölümünden kur.", "%1 is missing. Install it under Steam → Library → Tools.").arg(m.captured(2))
         : kind == "proton" ? t("Proton bulunamadı. Proton seç ile bir sürüm belirle.", "No Proton found. Pick one with Choose Proton.")
         : kind == "exe" ? t("Oyunun EXE dosyası bulunamadı.", "The game's EXE was not found.")
                         : t("Seçilen prefix açılamadı.", "Could not open the chosen prefix.");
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
    bool on = jobs.contains(key);
    QList<SourceAction> list{{on ? t("■  Durdur", "■  Stop") : t("▶  Oyna", "▶  Play"), [this, key] { playOrStop(key); }, true, "primary"}};
    auto cat = category(key);
    if (cat == "Steam") {
        auto folder = steamFolder(key), place = steamApp(key)["place"].toString();
        list << SourceAction{t("Prefix değiştir", "Change prefix"), [this, key] { prefixMenu(key); }, !on}
             << SourceAction{t("Proton seç", "Choose Proton"), [this, key] { protonMenu(key); }, !on}
             << SourceAction{t("Steam özellikleri", "Steam properties"), [this, key] { steamPage(key); }}
             << SourceAction{t("Prefix klasörü", "Prefix folder"), [folder] { reveal(folder); }, !folder.isEmpty() && !isNative(key)}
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
void playOrStop(Str key) {
    if (jobs.contains(key)) stop(jobs[key].box);
    else playTitle(key);
}
void sourceMenu(Str key) {
    QMenu menu(this);
    for (auto &a : sourceActions(key)) menu.addAction(a.title.remove("▶  ").remove("■  "), a.run)->setEnabled(a.on);
    menu.exec(QCursor::pos());
}
Str sourceNote(Str key) const {
    if (isNative(key)) return t("Linux sürümü", "Linux version");
    auto app = steamApp(key);
    if (app.isEmpty()) return category(key) == "emu" ? sources.value(key).toObject()["source"].toString() : category(key);
    if (steamPrefix(key) != steamId(key)) return "Prefix · " + prefixTitle(steamPrefix(key));
    return ownsPrefix(steamId(key)) ? t("Kendi prefixi", "Its own prefix") : t("Prefix henüz yok", "No prefix yet");
}
QWidget *sourceDetails(Str key) {
    auto w = new QWidget;
    w->setObjectName("tools");
    auto l = vbox(w, 13);
    auto head = line();
    head->addWidget(label(sourceName(key), "h3"));
    head->addStretch();
    auto proton = isNative(key) || steamId(key).isEmpty() ? Str() : steamProton(key);
    head->addWidget(label(sourceNote(key) + (proton.isEmpty() ? "" : "   ·   " + proton), "muted"));
    l->addLayout(head);
    auto row = line();
    int used = 0;
    for (auto &a : sourceActions(key)) {
        if (a.style == "danger") row->addStretch();
        auto b = button(a.title, a.run, a.style);
        b->setEnabled(a.on);
        b->ensurePolished();
        used += b->sizeHint().width() + row->spacing();
        if (used > width() - 300 && row->count()) { // a narrow window gets a second line
            row->addStretch();
            l->addLayout(row);
            row = line();
            used = b->sizeHint().width();
        }
        row->addWidget(b);
    }
    row->addStretch();
    l->addLayout(row);
    if (!steamRun(key).isEmpty())
        l->addWidget(label(t("Bu seçim yalnızca Mirrors’tan açarken geçerli. Steam’deki ayarlar aynı kalır.",
                             "This choice only applies when started from Mirrors. Your Steam settings stay as they are."), "muted"));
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
    tile->setAccessibleName(tile->title + " · " + filterLabel(category(key)) + (isNative(key) ? " · Linux" : "") + " · " + tile->subtitle);
    tile->setToolTip(tile->accessibleName());
    tile->current = selected == key;
    tile->delegated = true;
    auto app = steamId(key);
    tile->native = isNative(key);
    tile->active = jobs.contains(key);
    if (tile->active) tile->badge = t("●  Çalışıyor", "●  Running");
    tile->movable = !app.isEmpty();
    tile->setAcceptDrops(!app.isEmpty());
    tile->dropped = [this, key](Str id) { QTimer::singleShot(0, this, [this, key, id] { if (id != key) shareSteam(id, steamPrefix(key)); }); };
    tile->external = [this](QStringList files) { for (auto &f : files) add(f, {}, false); };
    tile->action = [this, key] { playOrStop(key); };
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
// Steam prefixes look like the ones of Mirrors: a header that opens to its games. Games without one follow as cards.
bool headed(Str key) const { return !steamId(key).isEmpty() && !isNative(key) && !steamFolder(key).isEmpty(); }
PrefixHeader *steamHeader(Str title, Str prefix, bool open) {
    auto header = new PrefixHeader;
    header->setObjectName("prefix");
    header->setCheckable(true);
    header->setChecked(open);
    header->setCursor(Qt::PointingHandCursor);
    header->setAcceptDrops(true);
    header->setText((open ? "▾    " : "▸    ") + header->fontMetrics().elidedText(title, Qt::ElideRight, width() - 225).replace("&", "&&"));
    header->setAccessibleName(title);
    header->setToolTip(title);
    header->addFiles = [this, prefix](QStringList files) {
        auto box = boxOf(prefix);
        for (auto &f : files) add(f, box, false);
    };
    header->receive = [this, prefix](Str key) {
        QTimer::singleShot(0, this, [this, prefix, key] {
            if (auto box = boxOf(prefix); games.contains(key) && !box.isEmpty()) move(key, box);
            else shareSteam(key, prefix);
        });
    };
    auto folder = prefixFolder(prefix);
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(header, &QWidget::customContextMenuRequested, this, [this, folder] {
        QMenu menu(this);
        menu.addAction(t("Prefix klasörü", "Prefix folder"), [folder] { reveal(folder); })->setEnabled(!folder.isEmpty());
        menu.exec(QCursor::pos());
    });
    return header;
}
void showSources(QVBoxLayout *v, const QStringList &ids) {
    QHBoxLayout *row = nullptr;
    int column = 0;
    bool chosenHere = false;
    auto endRow = [&] {
        if (row) row->addStretch();
        row = nullptr;
        column = 0;
        if (chosenHere) v->addWidget(sourceDetails(selected));
        chosenHere = false;
    };
    auto card = [&](Str id) {
        if (!row) {
            row = line();
            row->setSpacing(18);
            v->addLayout(row);
        }
        externalTile(row, id);
        anchors[id] = tiles.last();
        chosenHere |= id == selected;
        if (++column == cols) endRow();
    };
    for (int i = 0; i < ids.size();) {
        if (!headed(ids[i])) { card(ids[i++]); continue; }
        auto prefix = steamPrefix(ids[i]);
        QStringList group;
        for (; i < ids.size() && headed(ids[i]) && steamPrefix(ids[i]) == prefix; ++i) group << ids[i];
        bool open = group.contains(selected) || !query.isEmpty();
        auto box = boxOf(prefix), proton = prefixProton(prefix);
        if (proton.isEmpty()) proton = steamProton(group.first());
        auto title = "PREFIX     /     " + prefixTitle(prefix) + "     ·     " + (box.isEmpty() ? "Steam" : "Mirrors") + "     ·     " +
                     (group.size() == 1 ? t("1 oyun", "1 game") : t("%1 oyun", "%1 games").arg(group.size())) + (proton.isEmpty() ? Str() : "     ·     " + proton);
        for (auto &id : group) if (jobs.contains(id)) { title += t("     ●  Çalışıyor", "     ●  Running"); break; }
        auto header = steamHeader(title, prefix, open);
        connect(header, &QPushButton::clicked, this, [this, group] {
            selected = group.contains(selected) ? Str() : group.first();
            setFocus();
            refresh();
        });
        v->addWidget(header);
        for (auto &id : group) {
            if (open) card(id);
            else anchors[id] = header;
        }
        endRow();
    }
    endRow();
    showOldPrefixes(v);
}
// Steam keeps the prefix of a removed game. They are listed so that nothing looks lost, and never deleted here.
void showOldPrefixes(QVBoxLayout *v) {
    if (trash || hiddenView || oldSteam.isEmpty() || !QStringList{"all", "Steam"}.contains(filterId())) return;
    QSet<Str> used;
    for (auto &id : shown) if (headed(id)) used.insert(steamPrefix(id));
    const auto needle = searchKey(query);
    QList<J> rows;
    for (auto item : oldSteam) {
        auto o = item.toObject();
        if (!used.contains(o["id"].toString()) && searchKey(prefixTitle(o["id"].toString())).contains(needle)) rows << o;
    }
    if (rows.isEmpty()) return;
    bool open = oldOpen || !needle.isEmpty();
    auto head = button((open ? "▾    " : "▸    ") + t("Oyunu kaldırılmış Steam prefixleri", "Steam prefixes of removed games") + "  ·  " + Str::number(rows.size()),
                       [this] { oldOpen = !oldOpen; refresh(); }, "bare");
    head->setProperty("part", "oldPrefixes");
    auto place = line();
    place->addWidget(head);
    place->addStretch();
    v->addLayout(place);
    if (!open) return;
    std::sort(rows.begin(), rows.end(), [this](auto &a, auto &b) {
        return prefixTitle(a["id"].toString()).localeAwareCompare(prefixTitle(b["id"].toString())) < 0;
    });
    for (auto &o : rows) {
        auto id = o["id"].toString();
        auto header = steamHeader("PREFIX     /     " + prefixTitle(id) + "     ·     Steam " + id, id, false);
        header->setToolTip(t("Klasörü açar. Üstüne Steam oyunu bırakabilirsin.", "Opens the folder. You can drop a Steam game here."));
        connect(header, &QPushButton::clicked, this, [header, folder = o["folder"].toString()] {
            header->setChecked(false);
            reveal(folder);
        });
        v->addWidget(header);
    }
}
