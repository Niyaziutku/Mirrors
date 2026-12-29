// Untrusted programs run through sandbox.py: they see their prefix, their own folder and Proton, nothing else.
// It belongs to the prefix, since programs in one prefix can change each other.
J sandboxFor(Str b) const {
    auto own = boxes.value(b).sandbox, all = settings["sandbox"].toObject();
    auto mode = own["mode"].toString();
    if (mode == "off" || (mode != "on" && !all["all"].toBool())) return {};
    auto &from = mode == "on" ? own : all;
    return J{{"net", from["net"].toBool()}, {"sound", from["sound"].toBool()}};
}
bool sandboxed(Str b) const { return !sandboxFor(b).isEmpty(); }
// The folder a program may see. Empty when it lies among other files: then only the EXE is shown.
static Str programFolder(Str file) {
    static const QStringList inner{"bin", "binaries", "win64", "win32", "x64", "x86", "win", "windows", "release", "retail", "system", "exe", "build", "shipping"};
    const auto home = canonical(QDir::homePath());
    auto general = [&](Str dir) {
        if (dir.count('/') < 2 || inside(home + "/", dir) || dir == home || QFileInfo(dir).absolutePath() == home) return true;
        for (auto place : {QStandardPaths::DesktopLocation, QStandardPaths::DocumentsLocation, QStandardPaths::DownloadLocation,
                           QStandardPaths::MusicLocation, QStandardPaths::PicturesLocation, QStandardPaths::MoviesLocation, QStandardPaths::TempLocation})
            if (canonical(QStandardPaths::writableLocation(place)) == dir) return true;
        for (auto &disk : QStorageInfo::mountedVolumes()) if (disk.rootPath() == dir) return true;
        return dir == root || inside(root + "/", dir) || (inside(dir, root) && !inside(dir, root + "/games"));
    };
    auto dir = QFileInfo(file).absolutePath();
    while (inner.contains(QFileInfo(dir).fileName().toLower()) && !general(QFileInfo(dir).absolutePath())) dir = QFileInfo(dir).absolutePath();
    return general(dir) ? Str() : dir;
}
// spec: prefix, share, net, sound, throwaway. The screen of the program is a gamescope window of its own.
QStringList sandboxCommand(J spec, LaunchPlan &plan, QStringList inner, bool full) {
    auto at = std::find_if(plan.wrappers.begin(), plan.wrappers.end(), [](const Str &w) { return QFileInfo(w).fileName() == "gamescope"; });
    if (at != plan.wrappers.end()) { // the user's own gamescope settings stay outside, where the desktop is
        int end = plan.wrappers.indexOf("--", at - plan.wrappers.begin());
        spec["gamescope"] = QJsonArray::fromStringList(plan.wrappers.mid(0, end));
        plan.wrappers = end < 0 ? QStringList{} : plan.wrappers.mid(end + 1);
    } else if (available("gamescope")) {
        auto size = (full && screen() ? screen()->size() * screen()->devicePixelRatio() : QSize(1280, 800));
        QStringList args{toolPath("gamescope"), "-W", Str::number(size.width()), "-H", Str::number(size.height())};
        if (full) args << "-f";
        spec["gamescope"] = QJsonArray::fromStringList(args);
    } else spec["direct"] = true;
    J vars;
    for (auto it = plan.vars.cbegin(); it != plan.vars.cend(); ++it) vars[it.key()] = it.value();
    spec["vars"] = vars;
    return QStringList{"/usr/bin/python3", "-IB", root + "/bin/sandbox.py", "run", Str::fromUtf8(QJsonDocument(spec).toJson(QJsonDocument::Compact)), "--"} +
           plan.wrappers + inner + plan.args;
}
Str sandboxProblem(Str id) const {
    QFile log(root + "/logs/" + id + ".log");
    if (!log.open(QIODevice::ReadOnly)) return {};
    if (log.size() > 1 << 16) log.seek(log.size() - (1 << 16));
    static const QRegularExpression why(R"(^Mirrors: sandbox (\w+))", QRegularExpression::MultilineOption);
    auto kind = why.match(Str::fromUtf8(log.readAll())).captured(1);
    if (kind.isEmpty()) return {};
    return kind == "kernel" ? t("İnternetli sandbox için Linux 6.12 veya yenisi gerekir. İnterneti kapatıp dene.",
                                "A sandbox with internet needs Linux 6.12 or newer. Try it without internet.")
         : kind == "runtime" ? t("Proton çalışma ortamı indirilemedi. İnternetini kontrol et.", "Could not download the Proton runtime. Check your connection.")
         : kind == "folder" ? t("Bu klasör sandbox’a açılamaz, kişisel dosya içerebilir.", "This folder cannot be shared with a sandbox, it may hold personal files.")
                            : t("Sandbox başlatılamadı, program açılmadı.", "Could not start the sandbox. The program was not opened.");
}
void cleanSandbox(Str session = {}) {
    QStringList args{"-IB", root + "/bin/sandbox.py", "clean"};
    if (!session.isEmpty()) args << session;
    if (QFileInfo::exists(root + "/sandbox")) dispatch("/usr/bin/python3", args);
}
struct Trial { Str name, key; };
QMap<Str, Trial> trials; // session → a program that is thrown away afterwards
static Str trialJob(Str session) { return "sandbox-" + session; }
Str sandboxHint() const {
    return available("gamescope")
        ? t("Program yalnızca kendi klasörünü, prefixini ve Proton’u görür. Ekranı, diğer pencereleri ve dosyalarını göremez.",
            "The program only sees its own folder, its prefix and Proton. Your files, screen and other windows stay hidden.")
        : t("⚠  gamescope kurulu değil. Program dosyalarını göremez, ama diğer pencereleri ve bastığın tuşları görebilir.",
            "⚠  gamescope is not installed. The program cannot see your files, but it can see other windows and your key presses.");
}
static QCheckBox *netBox(bool on) {
    auto c = check(t("İnternet  ·  Yerel ağını da görür", "Internet  ·  Also reaches your local network"), on);
    c->setProperty("part", "sandboxNet");
    return c;
}
static QCheckBox *soundBox(bool on) {
    auto c = check(t("Ses  ·  Mikrofonu da duyabilir", "Sound  ·  Can also hear the microphone"), on);
    c->setProperty("part", "sandboxSound");
    return c;
}
// Opens a program once. Everything it installs or changes disappears when it closes.
void tryProgram(Str file = {}, Str b = {}) {
    QDialog d(this);
    d.setWindowTitle(t("Tek kullanımlık sandbox", "Throwaway sandbox"));
    d.setMinimumWidth(600);
    auto l = vbox(&d);
    l->addWidget(label(t("Güvenmediğin programı aç", "Open a program you do not trust"), "h2"));
    auto intro = label(t("Program kapanınca kurduğu ve değiştirdiği her şey silinir. Asıl dosyaların değişmez.",
                         "When the program closes, everything it installed or changed is deleted. The original files do not change."), "muted");
    intro->setWordWrap(true);
    l->addWidget(intro);
    for (auto it = trials.cbegin(); it != trials.cend(); ++it) {
        auto row = line();
        row->addWidget(label("●  " + it->name));
        row->addStretch();
        row->addWidget(button(t("Durdur ve sil", "Stop and delete"), [&, key = it->key] { stop(key); d.reject(); }, "danger"));
        l->addLayout(row);
    }
    auto path = new QLineEdit(file);
    path->setReadOnly(true);
    path->setPlaceholderText("EXE");
    auto pick = line();
    pick->addWidget(path);
    auto folder = new QCheckBox;
    folder->setProperty("part", "sandboxFolder");
    auto show = [&] {
        auto place = inside(path->text(), pref(b)) ? Str() : programFolder(path->text());
        folder->setProperty("place", place);
        folder->setText(place.isEmpty() ? t("Yalnızca EXE’yi görür", "Sees only the EXE")
                                        : t("Klasörünü görsün: ", "May see its folder: ") + Str(place).replace(QDir::homePath(), "~"));
        folder->setEnabled(!place.isEmpty());
        folder->setChecked(!place.isEmpty());
        folder->setVisible(!path->text().isEmpty());
    };
    if (b.isEmpty()) pick->addWidget(button(t("Seç", "Choose"), [&] {
        auto next = QFileDialog::getOpenFileName(&d, "EXE", QStandardPaths::writableLocation(QStandardPaths::DownloadLocation), "EXE (*.exe *.EXE)");
        if (next.isEmpty()) return;
        path->setText(canonical(next));
        show();
    }));
    l->addLayout(pick);
    l->addWidget(folder);
    auto net = netBox(false), sound = soundBox(false);
    l->addWidget(net);
    l->addWidget(sound);
    auto hint = label(sandboxHint() + "\n" + t("Sandbox sanal makine değildir. Linux çekirdeğindeki veya ekran kartı sürücüsündeki bir açığı kullanan zararlıyı durdurmaz.",
                                               "A sandbox is not a virtual machine. It does not stop malware that uses a flaw in the Linux kernel or graphics driver."), "muted");
    hint->setWordWrap(true);
    l->addWidget(hint);
    auto bar = line();
    bar->addStretch();
    bar->addWidget(button(t("Vazgeç", "Cancel"), [&] { d.reject(); }));
    bar->addWidget(button(t("Sandbox’ta aç", "Open in sandbox"), [&] { if (!path->text().isEmpty()) d.accept(); }, "primary"));
    l->addLayout(bar);
    show();
    if (!d.exec()) return;
    startTrial(path->text(), b, folder->isChecked() ? folder->property("place").toString() : path->text(), net->isChecked(), sound->isChecked());
}
void startTrial(Str file, Str b, Str share, bool net, bool sound) {
    if (closing) return;
    if (!QFileInfo(file).isFile() || !file.endsWith(".exe", Qt::CaseInsensitive)) { error(t("Geçerli bir EXE seç.", "Select a valid EXE.")); return; }
    auto runner = runnerPath(b.isEmpty() ? standard() : boxes.value(b).runner);
    if (runner.isEmpty()) {
        error(t("Prefix veya Proton bulunamadı. Prefix ayarlarını kontrol et.", "Prefix or Proton missing. Check prefix settings."));
        return;
    }
    if (!b.isEmpty() && busy(b)) { note(t("Önce açık işlemi durdur.", "Stop the active session first.")); return; }
    if (!b.isEmpty() && inside(file, pref(b))) share.clear();
    LaunchPlan plan;
    if (!b.isEmpty())
        for (auto &g : games)
            if (g.file == file) if (auto problem = makePlan(effectiveOptions(g), plan); !problem.isEmpty()) { error(problem); return; }
    auto session = uid(), job = trialJob(session);
    J spec{{"id", session}, {"prefix", b.isEmpty() ? Str() : pref(b)}, {"proton", runner}, {"share", share}, {"cwd", QFileInfo(file).absolutePath()},
           {"net", net}, {"sound", sound}, {"throwaway", true}};
    auto command = sandboxCommand(spec, plan, {toolPath("umu-run"), file}, false);
    // While it runs, the prefix below its layer must not change.
    auto key = b.isEmpty() ? job : b;
    trials[session] = {titleFor(file), key};
    start(job, key, "mirrors-sandbox", cleanEnvironment(), root, command);
    jobs[job].sandbox = session;
    refresh();
    note(t("Sandbox’ta açılıyor  ·  ", "Opening in a sandbox  ·  ") + titleFor(file));
}
void endTrial(Str session, Str problem) {
    auto name = trials.take(session).name;
    if (closing) return; // removed at the next start
    if (!problem.isEmpty()) {
        front();
        note(problem);
        cleanSandbox(session);
        return;
    }
    auto p = worker(30000);
    connect(p, &QProcess::finished, this, [=, this] {
        if (closing) return;
        auto rows = QJsonDocument::fromJson(p->readAllStandardOutput()).array();
        if (rows.isEmpty()) {
            cleanSandbox(session);
            note(t("%1 kapandı, sandbox silindi.", "%1 closed and its sandbox was deleted.").arg(name));
        } else offerFiles(session, name, rows);
    });
    p->setStandardErrorFile(QProcess::nullDevice());
    p->start("/usr/bin/python3", {"-IB", root + "/bin/sandbox.py", "made", session});
}
void offerFiles(Str session, Str name, QJsonArray rows) {
    front();
    QDialog d(this);
    d.setWindowTitle(name);
    d.resize(600, 380);
    auto l = vbox(&d);
    l->addWidget(label(t("Program dosya bıraktı", "The program left files"), "h2"));
    auto text = label(t("Kendi klasöründe bunları oluşturdu veya değiştirdi. Saklarsan bunlar da zararlı olabilir.",
                        "It created or changed these in its own folder. If you keep them, they may be harmful too."), "muted");
    text->setWordWrap(true);
    l->addWidget(text);
    auto list = new QListWidget;
    l->addWidget(list);
    for (auto v : rows) {
        auto o = v.toObject();
        list->addItem(o["file"].toString() + "   ·   " + locale().formattedDataSize(o["size"].toInteger()));
    }
    auto bar = line();
    bar->addStretch();
    bar->addWidget(button(t("Dosyaları sakla…", "Keep the files…"), [&] {
        auto target = QFileDialog::getExistingDirectory(&d, t("Klasör", "Folder"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        if (target.isEmpty()) return;
        QProcess p;
        p.start("/usr/bin/python3", {"-IB", root + "/bin/sandbox.py", "keep", session, target});
        QApplication::setOverrideCursor(Qt::WaitCursor);
        p.waitForFinished(120000);
        QApplication::restoreOverrideCursor();
        if (p.state() != QProcess::NotRunning || p.exitCode()) { error(t("Dosyalar kopyalanamadı. Sandbox henüz silinmedi.", "Could not copy the files. The sandbox is still there.")); return; }
        reveal(Str::fromUtf8(p.readAllStandardOutput()).trimmed());
        d.accept();
    }));
    bar->addWidget(button(t("Hepsini sil", "Delete all"), [&] { d.accept(); }, "primary"));
    l->addLayout(bar);
    d.exec();
    cleanSandbox(session);
    note(t("%1 kapandı, sandbox silindi.", "%1 closed and its sandbox was deleted.").arg(name));
}
