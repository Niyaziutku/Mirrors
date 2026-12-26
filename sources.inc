// Delegated titles have no Mirrors prefix, process scope, file deletion or credentials.
J sources;
Str sourceKey(Str provider, Str id) const {
    return "@" + provider + "-" + QCryptographicHash::hash(id.toUtf8(), QCryptographicHash::Sha256).toHex();
}
Str sourceName(Str id) const {
    return sources.contains(id) ? sources[id].toObject()["name"].toString() : games.value(id).name;
}
static QByteArray metadata(const Str &path) {
    QFileInfo info(path);
    QFile f(path);
    if (!info.isFile() || info.isSymLink() || info.size() > 16 * 1024 * 1024 ||
        !f.open(QIODevice::ReadOnly))
        return {};
    return f.read(16 * 1024 * 1024);
}
QMap<Str, QStringList> detectedTools;
void rememberTitle(J &next, Str provider, Str id, Str title, bool flatpak, bool native = false) {
    auto args = clientArgs(provider, id);
    if (args.isEmpty())
        return;
    auto key = sourceKey(provider, id);
    if (next.contains(key))
        return;
    if (title.simplified().isEmpty())
        title = provider + " " + id;
    next[key] = J{
        {"source", provider}, {"target", id}, {"name", title.simplified().left(120)}, {"flatpak", flatpak}};
    if (native) {
        auto row = next[key].toObject();
        row["native"] = true;
        next[key] = row;
    }
}
void readSteam(J &next, Str base, bool flatpak) {
    Str apps = base + "/steamapps";
    if (!QDir(apps).exists())
        return;
    QStringList libraries{apps};
    auto vdf = QString::fromUtf8(metadata(apps + "/libraryfolders.vdf"));
    static const QRegularExpression pathRx(R"v("path"\s+"(/[^"\r\n]+)")v");
    auto iter = pathRx.globalMatch(vdf);
    while (iter.hasNext())
        libraries << iter.next().captured(1) + "/steamapps";
    libraries.removeDuplicates();
    for (auto folder : libraries) {
        QDir dir(folder);
        for (auto file : dir.entryList({"appmanifest_*.acf"}, QDir::Files | QDir::NoSymLinks)) {
            auto data = QString::fromUtf8(metadata(dir.filePath(file)));
            auto field = [&](Str n) {
                return QRegularExpression("\"" + n + "\"\\s+\"([^\"\\r\\n]+)\"",
                                          QRegularExpression::CaseInsensitiveOption)
                    .match(data)
                    .captured(1);
            };
            auto id = field("appid"), title = field("name");
            if (file != "appmanifest_" + id + ".acf" || !(field("StateFlags").toInt() & 4) ||
                title.isEmpty())
                continue;
            if (title.startsWith("Proton ") || title.startsWith("Steam Linux Runtime") ||
                title.startsWith("Steamworks Common Redistributables"))
                continue;
            // Whether the Linux build is installed comes from the scan. Keep the last answer until then.
            rememberTitle(next, "Steam", id, title, flatpak, sources.value(sourceKey("Steam", id)).toObject()["native"].toBool());
        }
        auto &tools = detectedTools["Steam"];
        tools << QDir(dir.filePath("common")).entryList({"Proton*"}, QDir::Dirs | QDir::NoSymLinks);
        tools.removeDuplicates();
    }
}
void readGog(J &next, Str base, bool flatpak) {
    auto data = QJsonDocument::fromJson(metadata(base + "/gog_store/installed.json")).object();
    for (auto item : data["installed"].toArray()) {
        auto obj = item.toObject();
        // Heroic keeps GOG titles elsewhere. The install folder is a readable fallback.
        auto title = obj["title"].toString();
        if (title.isEmpty()) title = QFileInfo(QDir::cleanPath(obj["install_path"].toString())).fileName();
        rememberTitle(next, "GOG", obj["appName"].toVariant().toString(), title, flatpak, obj["platform"] == "linux");
    }
}
void readEpic(J &next, Str base, bool flatpak) {
    auto data =
        QJsonDocument::fromJson(metadata(base + "/legendaryConfig/legendary/installed.json")).object();
    for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
        auto obj = it.value().toObject();
        if (!obj.isEmpty() && !obj["is_dlc"].toBool())
            rememberTitle(next, "Epic", it.key(), obj["title"].toString(), flatpak);
    }
}
void discoverClients() {
    J next;
    detectedTools.clear();
    auto home = QDir::homePath() + "/";
    readSteam(next, home + ".local/share/Steam", false);
    readSteam(next, home + ".steam/steam", false);
    readSteam(next, home + ".var/app/com.valvesoftware.Steam/.local/share/Steam", true);
    for (auto flat : {false, true}) {
        auto base = home + (flat ? ".var/app/com.heroicgameslauncher.hgl/config/heroic" : ".config/heroic");
        readGog(next, base, flat);
        readEpic(next, base, flat);
        for (Str dir : {"wine", "proton"}) {
            auto tools = QDir(base + "/tools/" + dir)
                             .entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
            for (Str provider : {"Epic", "GOG"}) {
                detectedTools[provider] << tools;
                detectedTools[provider].removeDuplicates();
            }
        }
    }
    for (auto it = sources.constBegin(); it != sources.constEnd(); ++it) {
        auto provider = it.value().toObject()["source"].toString();
        if ((provider != "Steam" || addedToSteam(it.value().toObject()["target"].toString())) && provider != "Epic" && provider != "GOG")
            next[it.key()] = it.value();
    }
    sources = next;
}
// Titles installed or removed in Steam and Heroic appear by themselves once the user has loaded them.
void followClients() {
    if (!hasClients()) return;
    auto before = sources;
    discoverClients();
    if (sources != before) commit();
    scanLaunchers(false);
}
bool dispatch(Str program, QStringList args) {
    QProcess proc;
    proc.setProgram(program);
    proc.setArguments(args);
    proc.setStandardInputFile(QProcess::nullDevice());
    proc.setStandardOutputFile(QProcess::nullDevice());
    proc.setStandardErrorFile(QProcess::nullDevice());
    return proc.startDetached();
}
bool delegate(const J &item) {
    Str provider = item["source"].toString();
    auto args = clientArgs(provider, item["target"].toString());
    if (args.isEmpty())
        return false;
    Str exe = provider == "Steam" ? "steam" : provider == "Lutris" ? "lutris" : "heroic";
    if (item["flatpak"].toBool()) {
        exe = "flatpak";
        args = QStringList{"run", provider == "Steam" ? "com.valvesoftware.Steam" : provider == "Lutris" ? "net.lutris.Lutris"
                                                                : "com.heroicgameslauncher.hgl"} + args;
    }
    return available(exe) && dispatch(toolPath(exe), args);
}
void playTitle(Str id) {
    if (games.contains(id)) {
        launch(id);
        return;
    }
    auto row = sources.value(id).toObject();
    auto provider = row["source"].toString();
    if (adapter(provider)) {
        if (!emulatorBinary(provider,emulators.value(provider).toObject()["program"].toString())) {
            if (confirm(t("Emülatör bulunamadı","Emulator missing"),provider,t("Yeniden bağla","Repair binding")))
                emulatorPanel(this,provider);
            return;
        }
        if (!playRom(provider, row["target"].toString()))
            error(t("Oyun dosyası, çekirdek veya başlatma seçeneğini kontrol et.",
                    "Check the game file, core and launch options."));
        return;
    }
    if (provider == "Wine") {
        if (launchWine(row)) note(t("Başlatılıyor  ·  ", "Launching  ·  ") + sourceName(id));
        else error(t("Dosya bulunamadı veya wine kurulu değil.", "File missing or wine is not installed."));
        return;
    }
    if (!steamRun(id).isEmpty()) { launchSteam(id); return; }
    if (!delegate(row))
        error(t("İstemci bulunamadı veya oyun kimliği geçersiz. İstemcide oturum açıp listeyi yenile.",
                "Client missing or invalid game ID. Sign in through the client and refresh."));
}
void sourcePanel() {
    QDialog d(this);
    d.setWindowTitle(t("Kaynaklar", "Sources"));
    d.resize(740, 530);
    auto layout = vbox(&d);
    auto summary = label("", "muted");
    summary->setWordWrap(true);
    layout->addWidget(summary);
    auto list = new QListWidget;
    layout->addWidget(list);

    auto populate = [&] {
        QStringList counts;
        list->clear();
        QStringList providers = clientNames();
        for (const auto &a:adapters()) providers<<a.system;
        int offline=0;
        for (auto provider:providers) {
            int n = 0;
            for (auto it = sources.constBegin(); it != sources.constEnd(); ++it) {
                auto obj = it.value().toObject();
                if (obj["source"] != provider)
                    continue;
                ++n;
                auto row = new QListWidgetItem("[" + provider + "]    " + obj["name"].toString(), list);
                row->setData(Qt::UserRole, it.key());
            }
            if(adapter(provider)) {offline+=n;continue;}
            if (!n && !QStringList{"Steam", "GOG", "Epic"}.contains(provider)) continue;
            auto status = n ? Str::number(n) : t("Kurulum bulunamadı", "No installation detected");
            auto tools = detectedTools.value(provider);
            counts << provider + "   ·   " + status +
                          (tools.isEmpty() ? "" : "    /    " + tools.mid(0, 4).join(", "));
        }
        counts<<t("Emülatör oyunları · ","Emulator titles · ")+Str::number(offline);
        list->sortItems();
        summary->setText(counts.join("\n"));
        if (list->count())
            list->setCurrentRow(0);
    };
    populate();
    auto bar = line();
    bar->addWidget(button(t("Yerel oyunları yenile", "Refresh local games"), [&] {
        populate();
        scanLaunchers(true, [guard = QPointer<QDialog>(&d), &populate] { if (guard) populate(); });
    }));
    bar->addWidget(button(t("Emülatörler", "Emulators"), [&] {
        emulatorPanel(&d);
        populate();
    }));
    bar->addWidget(button(t("Tuşlar", "Controls"), [&]{ controlPanel(&d); }));
    bar->addStretch();
    auto play = [&] {
        if (auto row = list->currentItem())
            playTitle(row->data(Qt::UserRole).toString());
    };
    bar->addWidget(button(t("Oyna", "Play"), play, "primary"));
    bar->addWidget(button(t("Kapat", "Close"), [&] { d.accept(); }));
    connect(list, &QListWidget::itemActivated, &d, [&](auto) { play(); });
    layout->addLayout(bar);
    d.exec();
}
