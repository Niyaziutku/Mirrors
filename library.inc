void editGame(Str id) {
    if (!games.contains(id) || jobs.contains(id))
        return;
    Game g = games[id];
    QDialog d(this);
    d.setWindowTitle(t("Oyunu düzenle", "Edit game"));
    d.setMinimumWidth(500);
    auto l = vbox(&d);
    auto name = new QLineEdit(g.name);
    name->setMaxLength(90);
    l->addWidget(label(t("Oyun adı", "Game title")));
    l->addWidget(name);
    auto f = new QLineEdit(g.file);
    f->setReadOnly(true);
    auto a = line();
    a->addWidget(f);
    a->addWidget(button(t("Bul", "Browse"), [&] {
        auto path =
            QFileDialog::getOpenFileName(&d, "EXE", QFileInfo(g.file).absolutePath(), "EXE (*.exe *.EXE)");
        if (!path.isEmpty())
            f->setText(canonical(path));
    }));
    l->addLayout(a);
    auto key = new QKeySequenceEdit(QKeySequence(g.hot));
    key->setMaximumSequenceLength(1);
    key->setClearButtonEnabled(true);
    l->addWidget(label(t("KDE başlatma kısayolu", "KDE launch shortcut")));
    l->addWidget(key);
    auto art = line();
    art->addWidget(button(t("Kapak bul", "Find cover"), [&] { fetchCover(id, false, name->text()); }));
    art->addWidget(button(t("Görsel seç", "From file"), [&] { pickCover(id); }));
    art->addWidget(button(t("Kapağı kaldır", "Clear cover"), [&] { clearCover(id); }));
    l->addLayout(art);
    auto hint = label(t("Kapak araması yalnızca oyun adını Steam mağazasına gönderir.",
                        "Cover lookup sends only the title to the Steam store."),
                      "muted");
    hint->setWordWrap(true);
    l->addWidget(hint);
    l->addWidget(button(t("Başlatma seçenekleri…", "Launch options…"), [&, id] { launchEditor(id); }));
    l->addWidget(button(
        t("Kaydet", "Save"),
        [&] {
            auto path = f->text();
            if (name->text().simplified().isEmpty())
                return;
            if (path != g.file) {
                if (inside(path, root) && !inside(path, pref(g.box))) {
                    error(t("Bu dosya başka bir ortama ait.", "File belongs to a different environment."));
                    return;
                }
                for (auto &other : games)
                    if (other.file == path) {
                        error(t("Bu dosya zaten ekli.", "Already in library."));
                        return;
                    }
            }
            if (!acceptKey(key->keySequence(), g.hot))
                return;
            if (!games.contains(id))
                return;
            games[id].hot = key->keySequence().toString();
            games[id].name = name->text().simplified();
            games[id].file = path;
            if (members(g.box).size() == 1 && boxes[g.box].name == g.name)
                boxes[g.box].name = games[id].name;
            d.accept();
            hotkeys();
            commit();
        },
        "primary"));
    d.exec();
}
Str leavingSandbox() const {
    return t("Bundan sonra program sandbox dışında açılacak ve dosyalarını görebilecek. Güvenmiyorsan yapma.",
             "From now on the program runs outside the sandbox and can see your files. Do not do this if you do not trust it.");
}
void editBox(Str b) {
    if (!boxes.contains(b))
        return;
    QDialog d(this);
    d.setMinimumWidth(460);
    d.setWindowTitle(t("Prefix ayarları", "Prefix settings"));
    auto l = vbox(&d);
    auto name = new QLineEdit(boxes[b].name);
    name->setMaxLength(90);
    l->addWidget(label(t("Prefix adı", "Prefix name")));
    l->addWidget(name);
    auto run = new QComboBox;
    run->addItems(runners());
    run->setCurrentText(boxes[b].runner);
    run->setEnabled(!busy(b));
    l->addWidget(label(t("Bu prefixin Proton sürümü", "Proton for this prefix")));
    l->addWidget(run);
    auto seed = templates(true);
    seed->setItemData(0, boxes[b].defaults);
    seed->setEnabled(!busy(b));
    l->addWidget(label(t("Prefix varsayılanı · Özel EXE ayarları önceliklidir", "Prefix default · EXE overrides take priority")));
    l->addWidget(seed);
    auto custom = button(t("Başlatma seçenekleri…", "Launch options…"), [&] {
        auto draft = seed->currentData().toJsonObject();
        launchEditor(b, &draft);
        if (draft != seed->currentData().toJsonObject()) {
            seed->setItemData(0, draft);
            seed->setItemText(0, t("Özel ayarlar", "Custom settings"));
            seed->setCurrentIndex(0);
        }
    });
    custom->setObjectName("prefixLaunch");
    custom->setEnabled(!busy(b));
    l->addWidget(custom);

    auto closed = new QComboBox;
    closed->setProperty("part", "sandboxMode");
    closed->addItem(t("Genel ayar", "General setting") + "  ·  " + (settings["sandbox"].toObject()["all"].toBool() ? t("Açık", "On") : t("Kapalı", "Off")), "");
    closed->addItem(t("Açık", "On"), "on");
    closed->addItem(t("Kapalı", "Off"), "off");
    closed->setCurrentIndex(qMax(0, closed->findData(boxes[b].sandbox["mode"].toString())));
    auto net = netBox(boxes[b].sandbox["net"].toBool()), sound = soundBox(boxes[b].sandbox["sound"].toBool());
    auto open = line();
    open->addWidget(net);
    open->addWidget(sound);
    open->addStretch();
    auto closedHint = label(sandboxHint(), "muted");
    closedHint->setWordWrap(true);
    auto sandboxPart = new QWidget;
    auto sandboxRows = vbox(sandboxPart, 0);
    sandboxRows->addWidget(label("Sandbox"));
    if (made(b)) closed->hide();
    sandboxRows->addWidget(closed);
    sandboxRows->addLayout(open);
    sandboxRows->addWidget(closedHint);
    l->addWidget(sandboxPart);
    sandboxPart->setVisible(feature("sandbox") || sandboxed(b));
    auto showClosed = [=] {
        bool on = closed->currentData() == "on";
        net->setVisible(on);
        sound->setVisible(on);
        closedHint->setVisible(on);
    };
    connect(closed, &QComboBox::currentIndexChanged, &d, showClosed);
    showClosed();
    for (QWidget *w : {static_cast<QWidget *>(closed), static_cast<QWidget *>(net), static_cast<QWidget *>(sound)}) w->setEnabled(!busy(b));

    auto hidePrefix=check(t("Prefixi gizle","Hide prefix"),boxes[b].hidden);
    hidePrefix->setObjectName("hidePrefix");
    l->addWidget(hidePrefix);
    hidePrefix->setVisible(!made(b));
    auto loc = label(pref(b), "muted");
    loc->setWordWrap(true);
    loc->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->addWidget(loc);
    auto a = line();
    a->addWidget(button(t("Klasörü aç", "Open folder"), [b] { reveal(pref(b)); }));
    a->addWidget(button("Winecfg", [&] {
        d.accept();
        launch({}, b);
    }));
    auto search = button(t("Kurulu programları bul", "Find installed programs"), [&] {
        d.accept();
        detect(b, true);
    });
    search->setEnabled(!busy(b));
    a->addWidget(search);
    a->addWidget(button(t("EXE ekle", "Add EXE"), [&] {
        d.accept();
        chooseFile(b);
    }));
    l->addLayout(a);
    l->addWidget(button(
        t("Kaydet", "Save"),
        [&] {
            if (name->text().trimmed().isEmpty() || !boxes.contains(b))
                return;
            auto prior = boxes[b];
            if (!busy(b)) {
                auto defaults = seed->currentData().toJsonObject();
                LaunchPlan plan;
                auto problem = makePlan(defaults, plan);
                if (!problem.isEmpty()) {
                    error(problem);
                    return;
                }
                boxes[b].defaults = defaults;
                bool before = sandboxed(b);
                auto mode = closed->currentData().toString();
                boxes[b].sandbox = made(b) ? J{{"mode", "on"}, {"made", true}, {"net", net->isChecked()}, {"sound", sound->isChecked()}}
                                 : mode == "on" ? J{{"mode", mode}, {"net", net->isChecked()}, {"sound", sound->isChecked()}}
                                 : mode.isEmpty() ? J{} : J{{"mode", mode}};
                if (before && !sandboxed(b) && !confirm("Sandbox", leavingSandbox(), t("Kapat", "Turn off"))) {
                    boxes[b] = prior;
                    return;
                }
            }
            boxes[b].name = name->text().simplified();
            boxes[b].hidden = hidePrefix->isChecked();
            if (!busy(b) && !run->currentText().isEmpty())
                boxes[b].runner = run->currentText();
            if (!save()) { boxes[b] = prior; return; }
            if (prior.hidden!=boxes[b].hidden && selected==b) selected.clear();
            d.accept();
            refresh();
        },
        "primary"));
    d.exec();
}
void chooseFile(Str b = {}) {
    bool sandbox = sandboxView && b.isEmpty();
    auto path = QFileDialog::getOpenFileName(this, t("Uygulama ekle", "Add an application"),
                                             b.isEmpty() || made(b) ? QDir::homePath() : pref(b) + "/drive_c",
                                             "EXE (*.exe *.EXE)");
    if (path.isEmpty()) return;
    if (sandbox && (b = sandboxTarget()).isEmpty()) return;
    add(path, b, false);
}
void newBox() {
    QDialog d(this);
    d.setWindowTitle(t("Boş prefix", "Empty prefix"));
    d.setMinimumWidth(455);
    auto layout = vbox(&d);
    auto name = new QLineEdit;
    name->setPlaceholderText(t("Prefix adı", "Prefix name"));
    name->setMaxLength(80);
    layout->addWidget(name);
    auto seed = templates();
    layout->addWidget(seed);

    layout->addWidget(button(t("Oluştur", "Create"), [&] {
        if (name->text().simplified().isEmpty())
            return;
        auto b = makeBox(name->text().simplified(), seed->currentData().toJsonObject());
        if (b.isEmpty())
            return;
        selected = b;
        d.accept();
    }, "primary"));
    if (d.exec() == QDialog::Accepted) {
        focusPrefix(selected);
        commit();
    }
}
Str appFolder(const Game &g) {
    const Str base = pref(g.box) + "/drive_c";
    if (!inside(g.file, base) || canonical(g.file) != g.file)
        return {};
    auto parts = g.file.mid(base.size() + 1).split('/');
    if (parts.size() < 2)
        return {};
    int depth = 1;
    auto head = parts.first().toLower();
    if (head == "windows" || head == "programdata")
        return {};
    if (head == "program files" || head == "program files (x86)" || head == "games" || head == "mirrors")
        depth = 2;
    if (head == "users") {
        if (parts.size() < 6 || parts[2].toLower() != "appdata" ||
            !QStringList{"local", "roaming", "locallow"}.contains(parts[3].toLower()))
            return {};
        depth = parts[4].toLower() == "programs" ? 6 : 5;
    }
    if (parts.size() <= depth)
        return {};
    Str dir = base + "/" + parts.mid(0, depth).join('/');
    if (canonical(dir) != dir || !inside(dir, base) || QFileInfo(dir).isSymLink())
        return {};
    for (auto &other : games)
        if (g.id != other.id && inside(other.file, dir))
            return {};
    return dir;
}
// Translated copies are created by Mirrors in their own directory, so they can be removed as a whole.
Str translatedCopy(const Game &g) const {
    static const QRegularExpression name("^translation-[a-f0-9]{14}$");
    QFileInfo folder(QFileInfo(g.file).absolutePath());
    auto path = folder.filePath();
    if (!name.match(folder.fileName()).hasMatch() || path != root + "/games/" + folder.fileName() ||
        canonical(path) != path)
        return {};
    for (auto &other : games)
        if (g.id != other.id && inside(other.file, path))
            return {};
    return path;
}
bool moveGame(Str id, Str b) {
    if (!games.contains(id) || !boxes.contains(b) || boxes[b].trash)
        return false;
    auto g = games[id];
    if (g.box == b || busy(b) || busy(g.box))
        return false;
    Str next = g.file, from, to;
    if (inside(g.file, pref(g.box))) {
        from = appFolder(g);
        if (from.isEmpty()) {
            error(t("Ortak veya sistem klasörü taşınamaz. Hedef prefixte kurulumu yeniden çalıştır.",
                    "Shared or system directory. Run the installer in the target prefix."));
            return false;
        }
        Str base = pref(b) + "/drive_c";
        if (canonical(pref(b)) != pref(b) || QFileInfo(base).isSymLink() || !QDir().mkpath(base) ||
            canonical(base) != base)
            return false;
        to = base + from.mid((pref(g.box) + "/drive_c").size());
        Str parent = QFileInfo(to).absolutePath();
        Str current = base;
        for (auto part : parent.mid(base.size()).split('/', Qt::SkipEmptyParts)) {
            current += "/" + part;
            if (QFileInfo(current).isSymLink() || !QDir().mkpath(current) || canonical(current) != current)
                return false;
        }
        if (QFileInfo::exists(to) || QFileInfo(to).isSymLink() || !QDir().rename(from, to)) {
            error(t("Hedef klasör dolu veya taşıma başarısız. Üzerine yazılmadı.",
                    "Destination occupied or move failed. Nothing overwritten."));
            return false;
        }
        next = to + g.file.mid(from.size());
    }
    if (!from.isEmpty()) {
        auto cwd = g.launchOptions["cwd"].toString();
        if (cwd == from || inside(cwd, from))
            games[id].launchOptions["cwd"] = to + cwd.mid(from.size());
    }
    games[id].file = next;
    games[id].box = b;
    if (!save()) {
        games[id] = g;
        if (!from.isEmpty())
            QDir().rename(to, from);
        return false;
    }
    focusPrefix(b);
    chosen[b] = id;
    return true;
}
void move(Str id, Str b) {
    if (!games.contains(id) || !boxes.contains(b) || games[id].box == b)
        return;
    auto g = games[id];
    if (busy(b) || busy(g.box)) {
        error(t("Önce iki prefixteki uygulamaları da kapat.", "Stop both prefixes first."));
        return;
    }
    Str text = g.name + "  →  " + boxes[b].name + "\n\n";
    if (inside(g.file, pref(g.box)))
        text += t("Uygulama klasörü taşınacak. Kayıt defteri ve ayrı kayıt dosyaları aktarılmaz. Bazı "
                  "oyunlar yeniden kurulum isteyebilir.",
                  "Moves the app directory. Registry and separate save files stay behind. Some games need "
                  "reinstallation.");
    else
        text +=
            t("EXE yerinde kalacak. Bundan sonra hedef prefixin ayarlarını ve Proton sürümünü kullanacak.",
              "The EXE stays in place and will use the target prefix and Proton version.");
    if (sandboxed(g.box) && !sandboxed(b))
        text += "\n\n" + leavingSandbox();
    if (!g.launchOptions.isEmpty())
        text += t("\nEXE’ye özel başlatma seçenekleri korunacak.", "\nEXE overrides will be preserved.");
    if (!confirm(t("Prefix değiştir", "Move to prefix"), text, t("Taşı", "Move")) || !moveGame(id, b))
        return;
    if (members(g.box).isEmpty() && steamUsers(g.box).isEmpty() &&
        confirm("Mirrors",
                t("Eski prefix boşaldı. Çöpe taşınsın mı? Kayıtları geri yükleyebilirsin.",
                  "The old prefix is empty. Move it to trash? Its data can be restored."),
                t("Çöpe taşı", "Move to trash")))
        boxes[g.box].trash = true;
    commit();
}
void chooseBox(Str id) {
    if (!games.contains(id))
        return;
    QMenu menu(this);
    for (auto b : boxes)
        if (!b.trash && (!b.hidden || hiddenView) && b.id != games[id].box)
            menu.addAction((made(b.id) ? "Sandbox  ·  " : "") + b.name + "   ·   " + b.id.right(5), [=, this] { move(id, b.id); });
    menu.addAction(t("Yeni prefix…", "New prefix…"), [this, id] {
        auto b = makeBox(games[id].name);
        if (!b.isEmpty()) {
            move(id, b);
            commit();
        }
    });
    menu.exec(QCursor::pos());
}
bool canPurge(const Str &b) const {
    if (!boxes.contains(b) || !validId(b) || busy(b) || stopping.contains(b) || !steamUsers(b).isEmpty()) return false;
    for (const auto &g:games)
        if (g.box==b || inside(QDir::cleanPath(g.file),pref(b))) return false;
    return true;
}
enum class PrefixState { Present, Missing, Blocked };
static PrefixState prefixState(const Str &id) {
    const auto parent=root+"/prefixes";
    if (!validId(id) || canonical(parent)!=parent) return PrefixState::Blocked;
    // Only ENOENT for the final component means a missing folder. Never follow a dangling link.
    int fd=::open(QFile::encodeName(parent).constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd<0) return PrefixState::Blocked;
    struct stat st{};
    int result=::fstatat(fd,QFile::encodeName(id).constData(),&st,AT_SYMLINK_NOFOLLOW);
    int reason=errno;
    ::close(fd);
    if (result==0) return S_ISDIR(st.st_mode)?PrefixState::Present:PrefixState::Blocked;
    return reason==ENOENT?PrefixState::Missing:PrefixState::Blocked;
}
Str trashAction(PrefixState state) const {
    return state==PrefixState::Missing ? t("Kaydı kaldır","Remove entry") :
                                        t("Kalıcı sil","Delete permanently");
}
Str folderStatus(PrefixState state) const {
    return state==PrefixState::Missing ? t("Klasör yok","Folder missing") :
           state==PrefixState::Blocked ? t("Klasöre erişilemiyor","Folder unavailable") : Str();
}
static bool removePrefixFiles(const Str &b) {
    auto path = pref(b);
    if (prefixState(b)!=PrefixState::Present || canonical(path)!=path)
        return false;
    QFile mounts("/proc/self/mountinfo");
    if (!mounts.open(QIODevice::ReadOnly))
        return false;
    for (auto ln : mounts.readAll().split('\n')) {
        auto mount = QString::fromUtf8(ln.split(' ').value(4)).replace("\\040", " ");
        if (mount == path || inside(mount, path))
            return false;
    }
    // A program may have locked its folders. Links are left alone.
    std::function<void(const Str &)> unlock = [&](const Str &dir) {
        ::chmod(QFile::encodeName(dir).constData(), 0700);
        for (auto &sub : QDir(dir).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System | QDir::NoSymLinks)) unlock(sub.filePath());
    };
    return QDir(path).removeRecursively() || (unlock(path), QDir(path).removeRecursively());
}
bool purge(Str b) {
    if (!canPurge(b) || !removePrefixFiles(b)) return false;
    boxes.remove(b);
    return true;
}
void emptyTrash() {
    if (closing || !deleting.isEmpty()) return;
    QStringList batch, missing, removed;
    int total=0;
    for (const auto &b:std::as_const(boxes)) {
        if (!b.trash) continue;
        ++total;
        if (!canPurge(b.id)) continue;
        auto state=prefixState(b.id);
        if (state==PrefixState::Present) batch<<b.id;
        if (state==PrefixState::Missing) missing<<b.id;
    }
    if (batch.isEmpty() && missing.isEmpty()) {
        note(t("Silinebilecek kayıt yok.","No eligible entries."));
        return;
    }
    auto title=t("Çöpü boşalt","Empty trash");
    QStringList lines;
    if (!batch.isEmpty()) lines<<t("Mirrors çöpündeki %1 prefix, içlerindeki kayıtlar dahil kalıcı olarak silinsin mi?",
                                   "Permanently delete all %1 prefixes in Mirrors trash, including their saves?").arg(batch.size());
    if (!missing.isEmpty()) lines<<t("Klasörü bulunamayan %1 kayıt yalnızca listeden kaldırılacak.",
                                     "%1 entries with missing folders will only be removed from the list.").arg(missing.size());
    if (!confirm(title,lines.join("\n"),title)) return;

    // Never upgrade a missing-entry confirmation into permission to delete a directory.
    for (const auto &id:batch)
        if (boxes.value(id).trash && canPurge(id)) deleting.insert(id);
    if (!deleting.isEmpty()) {
        QProgressDialog progress(title,{},0,0,this);
        progress.setWindowModality(Qt::ApplicationModal);
        progress.setCancelButton(nullptr);
        progress.setWindowFlag(Qt::WindowCloseButtonHint,false);
        progress.setMinimumDuration(0);
        QEventLoop loop;
        auto task=QThread::create([ids=deleting,&removed] {
            for (const auto &id:ids)
                if (removePrefixFiles(id)) removed<<id;
        });
        connect(task,&QThread::finished,&loop,&QEventLoop::quit);
        progress.show();
        task->start();
        loop.exec();
        task->wait();
        delete task;
        deleting.clear();
    }
    for (const auto &id:missing)
        if (boxes.value(id).trash && canPurge(id) && prefixState(id)==PrefixState::Missing)
            removed<<id;
    if (!removed.isEmpty()) {
        for (const auto &id:removed) {
            boxes.remove(id);
            chosen.remove(id);
            if (selected==id) selected.clear();
        }
        commit();
    }
    note(t("%1 kayıt kaldırıldı · %2 atlandı","%1 entries removed · %2 skipped")
         .arg(removed.size()).arg(total-removed.size()));
}
void emptyAction(Str b) {
    if (!boxes.contains(b) || busy(b) || !members(b).isEmpty())
        return;
    if (!boxes[b].trash) {
        if (auto users = steamUsers(b); !users.isEmpty()) {
            note(t("Bu prefixi %1 kullanıyor. Önce onun prefixini değiştir.", "%1 uses this prefix. Change its prefix first.").arg(users.join(", ")));
            return;
        }
        boxes[b].trash = true;
        selected.clear();
        commit();
        return;
    }
    auto state=prefixState(b);
    if (state==PrefixState::Blocked || !canPurge(b)) return;
    auto action=trashAction(state);
    bool missing=state==PrefixState::Missing;
    auto message=missing ? t("Klasör yok. Yalnızca listeden kaldırılsın mı?",
                             "Folder missing. Remove only the list entry?") :
                           t("Kayıtlar dahil tüm prefix kalıcı olarak silinecek.",
                             "This permanently deletes all prefix contents including saves.");
    if (!confirm(action,pref(b)+"\n\n"+message,action)) return;
    if (!boxes.value(b).trash || !canPurge(b) || prefixState(b)!=state) {
        refresh();
        return;
    }
    if (missing) boxes.remove(b);
    else if (!purge(b)) {
        error(t("Prefix silinemedi.", "Cannot delete prefix."));
        return;
    }
    chosen.remove(b);
    if (selected==b) selected.clear();
    commit();
}
void removeGame(Str id) {
    if (!games.contains(id))
        return;
    Game g = games[id];
    Str b = g.box;
    if (busy(b)) {
        error(t("Önce prefixi durdur.", "Stop the prefix first."));
        return;
    }
    const bool shared = members(b).size() > 1 || !steamUsers(b).isEmpty();
    const Str copy = translatedCopy(g);
    Str folder = copy.isEmpty() ? appFolder(g) : copy;
    bool internal = inside(g.file, pref(b));
    QDialog d(this);
    d.setWindowTitle(t("Kaldır", "Remove"));
    d.setFixedWidth(530);
    auto l = vbox(&d);
    l->addWidget(label(g.name, "h2"));
    auto blurb = label(t("Kütüphane kaydı kaldırılacak. Dosya işlemlerini seç.",
                         "The entry will be removed. Choose what happens to the files."),
                       "muted");
    blurb->setWordWrap(true);
    l->addWidget(blurb);
    auto del =
        check(!copy.isEmpty() ? t("Çevrilmiş kopyayı sistem çöpüne taşı", "Move translated copy to system trash")
              : folder.isEmpty() ? t("EXE dosyasını sistem çöpüne taşı", "Move EXE to system trash")
                               : t("Oyun klasörünü sistem çöpüne taşı", "Move game folder to system trash"),
              flag("deleteGame") && (internal || !copy.isEmpty()));
    del->setObjectName("trashFiles");
    Str target = folder.isEmpty() ? g.file : folder;
    auto path = label(target, "muted");
    path->setWordWrap(true);
    l->addWidget(del);
    l->addWidget(path);
    Str parent = QFileInfo(target).absolutePath();
    auto whole = check(
        t("EXE yerine tüm oyun klasörünü çöpe taşı", "Move the whole game folder to trash instead"), false);
    bool safeFolder = !internal && inside(parent, QDir::homePath()) &&
                      !parent.startsWith(QDir::homePath() + "/.") &&
                      QFileInfo(parent).absolutePath() != QDir::homePath() &&
                      !parent.contains("/steamapps/", Qt::CaseInsensitive) &&
                      !parent.contains("/prefixes/", Qt::CaseInsensitive) &&
                      !parent.contains("/compatdata/") && !QFileInfo::exists(parent + "/system.reg");
    for (auto &other : games)
        if (other.id != id && inside(other.file, parent))
            safeFolder = false;
    if (safeFolder) {
        l->addWidget(whole);
        whole->setEnabled(del->isChecked());
        connect(del, &QCheckBox::toggled, whole, &QCheckBox::setEnabled);
        connect(whole, &QCheckBox::toggled, &d, [=](bool on) { path->setText(on ? parent : target); });
    } else
        whole->setParent(&d);
    if (!safeFolder)
        whole->hide();
    auto dp =
        check(t("Prefixi ve içindeki tüm verileri kalıcı sil", "Permanently erase prefix and all its data"),
              !shared && flag("deletePrefix"));
    dp->setEnabled(!shared);
    l->addWidget(dp);
    auto info = label(shared ? t("Paylaşılan prefix korunur.", "Shared prefix is preserved.")
                             : t("İşaretlemezsen boş prefix Mirrors çöpünde saklanır.",
                                 "Otherwise the empty prefix stays in Mirrors trash."),
                      "muted");
    info->setWordWrap(true);
    l->addWidget(info);
    if (internal) {
        auto updateChoice = [=] {
            del->setEnabled(!dp->isChecked());
            if (dp->isChecked())
                del->setChecked(true);
        };
        connect(dp, &QCheckBox::toggled, &d, updateChoice);
        updateChoice();
    }
    auto actions = line();
    actions->addStretch();
    actions->addWidget(button(t("Vazgeç", "Cancel"), [&] { d.reject(); }));
    auto removeBtn = button(t("Kaldır", "Remove"), [&] { d.accept(); }, "danger");
    actions->addWidget(removeBtn);
    l->addLayout(actions);
    if (!d.exec() || !games.contains(id) || busy(b))
        return;
    if (dp->isChecked() &&
        (members(b).size() != 1 || !confirm("Mirrors",
                                            pref(b) + "\n" +
                                                t("Geri alınamaz. Kayıtlar da silinecek.",
                                                  "This also deletes saves. Cannot be undone."),
                                            t("Kalıcı sil", "Erase"))))
        return;
    if (del->isChecked() && whole->isChecked() && safeFolder) {
        if (!confirm("Mirrors",
                     parent + "\n\n" +
                         t("Bu klasör, tüm alt klasörler ve dosyalar sistem çöpüne taşınacak. Yalnızca bu "
                           "oyuna ait olduğundan emin misin?",
                           "This moves the entire folder and its contents to trash. Is it dedicated to "
                           "this game?"),
                     t("Klasörü çöpe taşı", "Trash folder")))
            return;
        for (auto &other : games)
            if (other.id != id && inside(other.file, parent))
                return;
        target = parent;
    }
    if (del->isChecked() && !(dp->isChecked() && internal) && QFileInfo::exists(target)) {
        if (canonical(target) != target || translatedCopy(g) != copy ||
            (!internal && copy.isEmpty() && (!inside(target, QDir::homePath()) || inside(target, root) ||
                           target.startsWith(QDir::homePath() + "/.") || target.contains("/.wine/") ||
                           target.contains("/.steam/") || target.contains("/steamapps/") ||
                           target.contains("/.local/share/Steam/"))) ||
            !QFile::moveToTrash(target)) {
            error(t("Dosya korumalı veya çöp kutusuna taşınamadı. İşlem durdu.",
                    "Protected file or trash unavailable. Removal cancelled."));
            return;
        }
        // The undo record is useless without its copy. The original game keeps its own files.
        auto undo = root + "/state/diyalog/undo/" + QFileInfo(copy).fileName();
        if (!copy.isEmpty() && canonical(undo) == undo)
            QFile::moveToTrash(undo);
    }
    games.remove(id);
    QFile::remove(coverFile(id));
    chosen.remove(b);
    if (members(b).isEmpty() && steamUsers(b).isEmpty() && (!made(b) || dp->isChecked())) {
        boxes[b].trash = true;
        if (dp->isChecked() && !purge(b))
            error(t("Prefix silinemedi, çöpte tutuluyor.", "Prefix retained in trash."));
    }
    hotkeys();
    selected.clear();
    commit();
}
