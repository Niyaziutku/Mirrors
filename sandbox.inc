// Untrusted programs run through sandbox.py: they see their prefix, their own folder and Proton, nothing else.
// It belongs to the prefix, since programs in one prefix can change each other.
J sandboxFor(Str b) const {
    auto own = boxes.value(b).sandbox, all = settings["sandbox"].toObject();
    auto mode = own["mode"].toString();
    if (mode == "off" || (mode != "on" && !all["all"].toBool())) return {};
    auto &from = mode == "on" ? own : all;
    return J{{"net", from["net"].toBool()}, {"sound", from["sound"].toBool()}};
}
// Without the plugin nothing falls back to opening such a program unprotected.
bool needsSandbox() {
    if (feature("sandbox")) return false;
    error(t("Bu program yalnızca sandbox’ta açılır. Eklentiler’den Sandbox’ı kur.", "This program only opens in a sandbox. Install Sandbox under Plugins."));
    return true;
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
// A sandbox the user made: a prefix that never leaves it. Its programs share one desktop and can run side by side.
bool made(Str b) const { return boxes.value(b).sandbox["made"].toBool(); }
QMap<Str, J> desks; // prefix → the open sandbox: session, size, shares
static Str deskJob(Str b) { return "desk-" + b; }
Str visiblePart(Str file, Str b) const {
    if (inside(file, pref(b))) return {};
    auto folder = programFolder(file);
    return folder.isEmpty() ? file : folder;
}
bool openDesk(Str b) {
    if (jobs.contains(deskJob(b))) return true;
    if (needsSandbox()) return false;
    auto runner = runnerPath(boxes.value(b).runner);
    if (closing || stopping.contains(b) || busy(b) || boxes.value(b).trash) return false;
    if (runner.isEmpty() || canonical(pref(b)) != pref(b)) {
        error(t("Prefix veya Proton bulunamadı. Prefix ayarlarını kontrol et.", "Prefix or Proton missing. Check prefix settings."));
        return false;
    }
    QStringList shares;
    for (auto &id : members(b))
        if (auto part = visiblePart(games[id].file, b); !part.isEmpty() && !shares.contains(part) && QFileInfo::exists(part)) shares << part;
    auto room = screen() ? screen()->availableSize() : QSize(1600, 900);
    auto size = Str("%1x%2").arg(qMax(1024, room.width() * 4 / 5) & ~1).arg(qMax(640, room.height() * 4 / 5) & ~1);
    auto session = uid();
    auto spec = sandboxFor(b);
    spec["id"] = session;
    spec["prefix"] = pref(b);
    spec["proton"] = runner;
    spec["shares"] = QJsonArray::fromStringList(shares);
    spec["cwd"] = pref(b);
    spec["desktop"] = size;
    LaunchPlan plan;
    began[b] = QDateTime::currentMSecsSinceEpoch() / 1000. - 1;
    ran.remove(b);
    desks[b] = J{{"session", session}, {"size", size}, {"shares", spec["shares"]}};
    start(deskJob(b), b, "mirrors-" + b, cleanEnvironment(), root,
          sandboxCommand(spec, plan, {toolPath("umu-run"), "explorer.exe", "/desktop=shell," + size}, false));
    if (!jobs.contains(deskJob(b))) return false;
    jobs[deskJob(b)].sandbox = session;
    refresh();
    note(t("Sandbox’ta açılıyor  ·  ", "Opening in a sandbox  ·  ") + boxes[b].name);
    return true;
}
void launchInDesk(Str id, LaunchPlan plan) {
    auto g = games[id];
    auto part = visiblePart(g.file, g.box);
    if (!openDesk(g.box)) return;
    auto desk = desks[g.box];
    bool seen = part.isEmpty();
    for (auto v : desk["shares"].toArray()) seen |= part == v.toString() || inside(part, v.toString());
    if (!seen) {
        note(t("Bu EXE sandbox açıldıktan sonra eklendi. Sandbox’ı durdurup yeniden aç.",
               "This EXE was added after the sandbox was opened. Stop the sandbox and open it again."));
        return;
    }
    auto at = std::find_if(plan.wrappers.begin(), plan.wrappers.end(), [](const Str &w) { return QFileInfo(w).fileName() == "gamescope"; });
    if (at != plan.wrappers.end()) { // the desktop is the screen here
        int end = plan.wrappers.indexOf("--", at - plan.wrappers.begin());
        plan.wrappers = end < 0 ? QStringList{} : plan.wrappers.mid(end + 1);
    }
    auto drive = pref(g.box) + "/drive_c/";
    auto file = (inside(g.file, pref(g.box) + "/drive_c") ? "C:/" + g.file.mid(drive.size()) : "Z:" + g.file).replace('/', '\\');
    J vars;
    for (auto it = plan.vars.cbegin(); it != plan.vars.cend(); ++it) vars[it.key()] = it.value();
    J order{{"cwd", plan.cwd.isEmpty() ? QFileInfo(g.file).absolutePath() : plan.cwd}, {"vars", vars}};
    ran[g.box] << g.file;
    if (!watching.contains(g.box)) watch(g.box);
    games[id].last = QDateTime::currentMSecsSinceEpoch();
    start(id, g.box, "mirrors-" + g.box, cleanEnvironment(), root,
          QStringList{"/usr/bin/python3", "-IB", root + "/bin/sandbox.py", "join", desk["session"].toString(),
                      Str::fromUtf8(QJsonDocument(order).toJson(QJsonDocument::Compact)), "--"} +
              plan.wrappers + QStringList{toolPath("umu-run"), "explorer.exe", "/desktop=shell," + desk["size"].toString(), file} + plan.args);
    commit();
    note(t("Sandbox’ta açılıyor  ·  ", "Opening in a sandbox  ·  ") + g.name);
}
static Str closeInside() {
    return t("Programı sandbox penceresinden kapat. Hepsini kapatmak için: Sandbox’ı kapat.",
             "Close the program in the sandbox window. To close everything, use Close sandbox.");
}
Str makeSandbox(Str name, bool net = false, bool sound = false) {
    auto b = makeBox(name);
    if (b.isEmpty()) return {};
    boxes[b].sandbox = J{{"mode", "on"}, {"made", true}, {"net", net}, {"sound", sound}};
    focusPrefix(b);
    commit();
    return b;
}
void newSandbox() {
    QDialog d(this);
    d.setWindowTitle(t("Yeni sandbox", "New sandbox"));
    d.setMinimumWidth(560);
    auto l = vbox(&d);
    l->addWidget(label(t("Yeni sandbox", "New sandbox"), "h2"));
    auto intro = label(t("Ayrı bir Windows masaüstü. İçine istediğin kadar EXE ekle, birlikte çalıştır. İşin bitince Yok et ile hepsini sil.",
                         "A Windows desktop of its own. Add as many EXEs as you like and run them together. Destroy deletes it all when you are done."), "muted");
    intro->setWordWrap(true);
    l->addWidget(intro);
    auto name = new QLineEdit("Sandbox");
    name->setMaxLength(80);
    name->selectAll();
    l->addWidget(name);
    auto net = netBox(false), sound = soundBox(false);
    l->addWidget(net);
    l->addWidget(sound);
    auto hint = label(sandboxLimits(), "muted");
    hint->setWordWrap(true);
    l->addWidget(hint);
    l->addWidget(button(t("Oluştur", "Create"), [&] { if (!name->text().simplified().isEmpty()) d.accept(); }, "primary"));
    if (d.exec()) makeSandbox(name->text().simplified(), net->isChecked(), sound->isChecked());
}
// Where a file goes that is added while the sandboxes are shown. Never into an ordinary prefix.
Str sandboxTarget() {
    if (!sandboxView) return {};
    if (made(selected)) return selected;
    QStringList open;
    for (auto &b : boxes) if (made(b.id) && !b.trash) open << b.id;
    return open.size() == 1 ? open.first() : makeSandbox("Sandbox");
}
void destroy(Str b) {
    if (!made(b) || deleting.contains(b)) return;
    auto name = boxes[b].name;
    if (!confirm(t("Yok et", "Destroy"),
                 name + "\n\n" + t("Çalışan programlar kapatılır. İçindeki kurulumlar, kayıtlar ve değişen dosyalar kalıcı olarak silinir. Eklediğin asıl dosyalar kalır.",
                                    "Running programs are closed. Everything installed, saved or changed inside is permanently deleted. The original files you added stay."),
                 t("Yok et", "Destroy"))) return;
    ruin(b);
}
void ruin(Str b, int tries = 0) {
    if (!made(b) || closing) return;
    if (busy(b) || stopping.contains(b)) {
        if (!tries) stop(b);
        if (tries < 60) QTimer::singleShot(250, this, [=, this] { ruin(b, tries + 1); });
        else note(t("Sandbox kapanmadı, silinmedi. Yeniden dene.", "The sandbox did not close and was not deleted. Try again."));
        return;
    }
    if (!steamUsers(b).isEmpty()) { note(t("Prefix silinemedi.", "Cannot delete prefix.")); return; }
    auto name = boxes[b].name;
    for (auto &id : games.keys())
        if (games[id].box == b || inside(QDir::cleanPath(games[id].file), pref(b))) {
            games.remove(id);
            QFile::remove(root + "/logs/" + id + ".log");
        }
    QFile::remove(root + "/logs/" + deskJob(b) + ".log");
    boxes[b].trash = true; // if deleting fails or Mirrors ends now, it can still be removed there
    commit();
    hotkeys();
    deleting.insert(b);
    QEventLoop loop;
    bool gone = false;
    auto task = QThread::create([&gone, b] { gone = removePrefixFiles(b); });
    connect(task, &QThread::finished, &loop, &QEventLoop::quit);
    task->start();
    loop.exec();
    task->wait();
    delete task;
    deleting.remove(b);
    if (gone || prefixState(b) == PrefixState::Missing) boxes.remove(b);
    chosen.remove(b);
    if (selected == b) selected.clear();
    commit();
    note(gone ? t("%1 yok edildi.", "%1 was destroyed.").arg(name)
              : t("%1 tam silinemedi, Çöp’te duruyor.", "%1 could not be deleted completely and is in the trash.").arg(name));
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
static Str sandboxLimits() {
    return t("Sandbox sanal makine değildir. Linux çekirdeğindeki veya ekran kartı sürücüsündeki bir açığı kullanan zararlıyı durdurmaz.",
             "A sandbox is not a virtual machine. It does not stop malware that uses a flaw in the Linux kernel or graphics driver.");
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
    auto hint = label(sandboxHint() + "\n" + sandboxLimits(), "muted");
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
    if (closing || needsSandbox()) return;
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
