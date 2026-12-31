void fetchCover(Str id, bool automatic = false, Str name = {}, Str appId = {}) {
    if (!games.contains(id) && !sources.contains(id)) return;
    if (loadingCovers.contains(id)) {
        if (!automatic) note(t("Kapak zaten aranıyor.", "Already looking for this cover."));
        return;
    }
    if (name.isEmpty()) name = sourceName(id);
    if (appId.isEmpty() && !steamId(id).isEmpty()) appId = steamId(id);
    auto file = games.contains(id) ? games[id].file : category(id) == "Wine" ? sources[id].toObject()["target"].toString() : Str();
    // "Game.exe" says nothing, its folder usually does.
    auto hint = file.isEmpty() ? Str() : QFileInfo(QFileInfo(file).absolutePath()).fileName();
    loadingCovers.insert(id);
    if (!automatic) note(t("Kapak aranıyor…", "Looking for a cover…"));
    auto p = worker(60000);
    connect(p, &QProcess::finished, this, [=, this](int code) {
        auto bytes = p->readAllStandardOutput();
        loadingCovers.remove(id);
        if (closing || p->property("cancelled").toBool() || (!games.contains(id) && !sources.contains(id)))
            return;
        if (automatic) QTimer::singleShot(700, this, [this] { nextCover(); });
        if (!code && bytes.startsWith('{')) {
            auto choices = QJsonDocument::fromJson(bytes).object();
            QStringList labels;
            for (auto key : choices.keys())
                labels << choices.value(key).toString() + "  ·  Steam " + key;
            bool ok = false;
            auto choice = QInputDialog::getItem(this, "Steam", t("Kapağı seç", "Choose cover"),
                                                labels, 0, false, &ok);
            if (ok && labels.contains(choice))
                fetchCover(id, false, name, choices.keys().at(labels.indexOf(choice)));
            return;
        }
        auto art = QImage::fromData(bytes);
        if (code || art.isNull()) {
            if (!automatic) {
                note(t("Kapak bulunamadı. Adı düzelt veya yerel görsel seç.",
                       "No cover found. Correct the title or choose a local picture."));
            } else if (code == 3) { // searched, but the store has nothing under this title
                auto missed = settings["coverMiss"].toObject();
                missed[id] = name;
                settings["coverMiss"] = missed;
                save();
            } else coversPaused.start(); // offline, try again later
            return;
        }
        art.scaled(650, 900, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(coverFile(id), "JPG", 91);
        refresh();
        if (!automatic)
            note(t("Kapak kaydedildi.", "Cover saved."));
    });
    p->setStandardErrorFile(QProcess::nullDevice());
    p->start("/usr/bin/python3",
             {"-IB", root + "/bin/worker.py", "cover", automatic ? "auto" : "pick", name, appId, hint});
}
QElapsedTimer coversPaused;
bool acceptKey(QKeySequence key, Str previous) {
    if (key.isEmpty() || key == QKeySequence(previous) || testing)
        return true;
    if (key[0].keyboardModifiers() == Qt::NoModifier || !KGlobalAccel::isGlobalShortcutAvailable(key)) {
        error(t("Bu kısayol kullanımda veya değiştirici tuş eksik.",
                "Shortcut taken or missing a modifier."));
        return false;
    }
    return true;
}
void hotkeys() {
    if (testing)
        return;
    QMap<Str, Str> wanted;
    wanted["toggle"] = opt("hot", "Meta+Alt+M");
    for (auto &g : games)
        if (!g.hot.isEmpty())
            wanted[g.id] = g.hot;
    for (auto k : bindings.keys())
        if (!wanted.contains(k) || wanted[k].isEmpty() || bindings[k]->data().toString() != wanted[k]) {
            auto a = bindings.take(k);
            KGlobalAccel::self()->removeAllShortcuts(a);
            a->deleteLater();
        }
    for (auto k : wanted.keys()) {
        if (wanted[k].isEmpty() || bindings.contains(k))
            continue;
        auto a = new QAction(k == "toggle" ? "Mirrors" : games.value(k).name, this);
        a->setObjectName("mirrors-" + k);
        a->setProperty("componentName", "mirrors");
        a->setProperty("componentDisplayName", "Mirrors");
        connect(a, &QAction::triggered, this, [=, this] {
            if (k == "toggle")
                toggle();
            else
                launch(k);
        });
        auto key = QKeySequence(wanted[k]);
        a->setData(wanted[k]);
        bindings[k] = a;
        if (!KGlobalAccel::self()->setShortcut(a, {key}, KGlobalAccel::NoAutoloading) ||
            !KGlobalAccel::self()->shortcut(a).contains(key))
            note(t("KDE kısayolu atanamadı: ", "KDE shortcut unavailable: ") + wanted[k]);
    }
}
void setupGamepad() {
    if (!flag("pad", true) || testing) {
        padTimer.stop();
        if (pad) {
            SDL_CloseGamepad(pad);
            pad = nullptr;
        }
        if (sdlReady) {
            SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
            sdlReady = false;
        }
        return;
    }
    if (!sdlReady) {
        for (auto name : {SDL_HINT_JOYSTICK_HIDAPI_PS3, SDL_HINT_JOYSTICK_HIDAPI_PS4,
                          SDL_HINT_JOYSTICK_HIDAPI_PS5, SDL_HINT_JOYSTICK_HIDAPI_SWITCH,
                          SDL_HINT_JOYSTICK_HIDAPI_JOY_CONS})
            SDL_SetHintWithPriority(name, "1", SDL_HINT_DEFAULT);
        if (flag("wiiHid")) SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_HIDAPI_WII,"1",SDL_HINT_DEFAULT);
        sdlReady = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    }
    if (sdlReady) {
        padTimer.start(45);
        padClock.start();
        rescan.start();
    }
}
QElapsedTimer rescan;
void pollPad() {
    SDL_UpdateGamepads();
    if (!pad || !SDL_GamepadConnected(pad) || rescan.elapsed() >= 2000) {
        chooseController();
        rescan.restart();
        if(!pad) return;
    }
    if (!isActiveWindow() || QApplication::activeModalWidget())
        return;
    auto down = [&](auto key) { return SDL_GetGamepadButton(pad, key); };
    if (down(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) || down(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) {
        if((tv ? panel<0 : pages->currentIndex()==0 && !trash && !hiddenView) && padClock.elapsed()>240) {
            cycleFilter(down(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)?-1:1);
            padClock.restart();
        }
        return;
    }
    if (tv) {
        auto key = padAction();
        bool repeat = key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down;
        if (key && ((!held && padClock.elapsed()>80) || (repeat && padClock.elapsed()>repeatDelay()))) {
            tvKey(key);
            padClock.restart();
        }
        held = key;
        return;
    }
    if (padClock.elapsed() < 195) return;
    if (down(SDL_GAMEPAD_BUTTON_BACK)) {
        held = true;
        enterTV();
        padClock.restart();
        return;
    }
    if (pages->currentIndex()!=0) return;
    if (down(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) || down(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) {
        cycleFilter(down(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) ? -1 : 1);
        padClock.restart();
        return;
    }
    if (shown.isEmpty()) return;
    int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX),
        y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    int step = (down(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || x < -18000)   ? -1
               : (down(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || x > 18000) ? 1
               : (down(SDL_GAMEPAD_BUTTON_DPAD_UP) || y < -18000)   ? (boxes.contains(selected) ? -1 : -cols)
               : (down(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || y > 18000)  ? (boxes.contains(selected) ? 1 : cols) : 0;
    if (step) {
        navigate(step);
    } else if (down(nintendoPad() ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH))
        activateSelected();
    else if (down(nintendoPad() ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST)) {
        selected.clear();
        refresh();
    } else if (down(SDL_GAMEPAD_BUTTON_WEST))
        cycleGame();
    else if (down(SDL_GAMEPAD_BUTTON_START))
        settingsPanel();
    else
        return;
    padClock.restart();
}
void settingsPanel() {
    QDialog d(this);
    d.setWindowTitle("Mirrors");
    d.resize(680, 590);
    auto l = vbox(&d);
    l->addWidget(label(t("Ayarlar", "Settings"), "h2"));
    auto tabs = new QTabWidget;
    l->addWidget(tabs);
    auto general = new QWidget;
    auto gl = vbox(general, 16);
    tabs->addTab(general, t("Genel", "General"));
    auto form = new QFormLayout;
    form->setVerticalSpacing(13);
    gl->addLayout(form);
    auto lang = new QComboBox;
    lang->addItem(t("Sistem dili", "System language"), -1);
    lang->addItem("Türkçe", 0);
    lang->addItem("English", 1);
    lang->addItem("日本語", 2);
    lang->addItem("Русский", 3);
    lang->setCurrentIndex(qMax(0,lang->findData(settings.value("lang").toInt(-1))));
    form->addRow(t("Dil", "Language"), lang);
    auto hue = new QComboBox;
    hue->addItems({t("Nane", "Mint"), t("Lavanta", "Lavender"), t("Kehribar", "Amber"),
                   t("Buz mavisi", "Ice blue"), t("Mercan", "Coral")});
    hue->setCurrentIndex(settings.value("color").toInt());
    form->addRow(t("Tema rengi", "Accent"), hue);
    auto key = new QKeySequenceEdit(QKeySequence(opt("hot", "Meta+Alt+M")));
    key->setMaximumSequenceLength(1);
    key->setClearButtonEnabled(true);
    form->addRow(t("Kütüphaneyi göster / gizle", "Show / hide library"), key);
    auto padOpt = check(t("Oyun kumandasıyla gezin", "Gamepad navigation"), flag("pad", true));
    gl->addWidget(padOpt);
    auto wii=check(t("Wii HIDAPI · Yeniden başlatınca etkinleşir, DolphinBar ile kullanma",
                     "Wii HIDAPI · Restart required, avoid with DolphinBar"),flag("wiiHid"));
    gl->addWidget(wii);

    auto covers =
        check(t("Eksik kapakları otomatik bul", "Find missing covers automatically"),
              flag("covers", true));
    gl->addWidget(covers);
    covers->setToolTip(t("Oyun adı Steam’e gönderilir.", "Sends the title to Steam."));
    gl->addStretch();
    auto proton = new QWidget;
    auto pl = vbox(proton, 16);
    tabs->addTab(proton, "Proton");
    auto def = new QComboBox;
    def->addItems(runners());
    def->setCurrentText(standard());
    pl->addWidget(label(t("Yeni prefixler için varsayılan", "Default for new prefixes")));
    pl->addWidget(def);

    auto filter = new QComboBox;
    filter->addItems({t("Tümü", "All"), "Valve", "UMU", "GE", "CachyOS"});
    auto sync = button(t("Listeyi yenile", "Refresh"), [] {});
    auto sources = line();
    sources->addWidget(label(t("Sürüm kataloğu", "Release catalog"), "h3"));
    sources->addStretch();
    sources->addWidget(filter);
    sources->addWidget(sync);
    pl->addLayout(sources);
    auto list = new QComboBox;
    list->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    list->setMinimumContentsLength(26);
    list->setMaxVisibleItems(18);
    auto install = button(t("İndir", "Download"), [] {}, "primary");
    install->setObjectName("installRunner");
    install->setEnabled(false);
    auto row = line();
    row->addWidget(list, 1);
    row->addWidget(install);
    pl->addLayout(row);
    auto progress = new QProgressBar;
    progress->hide();
    pl->addWidget(progress);
    auto cancel = button(t("İşlemi iptal et", "Cancel operation"), [] {});
    cancel->setObjectName("cancelOperation");
    cancel->hide();
    pl->addWidget(cancel);
    auto track = [=,this,&d](QProcess *proc) {
        cancel->show();
        connect(cancel,&QPushButton::clicked,proc,[this,proc]{cancelWorker(proc);});
        connect(&d,&QDialog::finished,proc,[this,proc]{cancelWorker(proc);});
        connect(proc,&QProcess::finished,cancel,&QPushButton::hide);
        connect(proc,&QProcess::errorOccurred,&d,[=](auto error){
            if (error != QProcess::FailedToStart) return;
            cancel->hide();
            sync->setEnabled(true);
            list->setEnabled(true);
            filter->setEnabled(true);
            progress->hide();
        });
    };
    auto status = label("", "muted");
    status->setWordWrap(true);
    pl->addWidget(status);
    auto updates = check(t("UMU çalışma ortamını açılışta güncelle", "Update UMU runtime on launch"),
                         flag("runtimeUpdates"));
    pl->addWidget(updates);
    pl->addStretch();
    auto cleanup = new QWidget;
    auto cl = vbox(cleanup, 16);
    tabs->addTab(cleanup, t("Kaldırma", "Removal"));
    cl->addWidget(label(t("Kaldırırken ilk seçimler", "Default removal options"), "h3"));
    auto delGame =
        check(t("Prefix içindeki oyun dosyalarını da kaldır", "Also remove game files inside the prefix"),
              flag("deleteGame"));
    auto delPrefix =
        check(t("Paylaşılmayan prefixi kalıcı olarak sil", "Permanently erase unshared prefixes"),
              flag("deletePrefix"));
    cl->addWidget(delGame);
    cl->addWidget(delPrefix);
    auto warn =
        label(t("Dışarıdaki EXE için her seferinde ayrıca seçim gerekir. Başka oyuna bağlı prefixler "
                "korunur. Silinmeyen boş prefixleri Çöp sekmesinden geri yükleyebilirsin.",
                "External EXEs always require a separate choice. Shared prefixes are protected. Restore "
                "unused prefixes from Trash."),
              "muted");
    warn->setWordWrap(true);
    cl->addWidget(warn);
    cl->addStretch();
    auto closed = new QWidget(&d);
    auto sl = vbox(closed, 16);
    if (feature("sandbox")) tabs->addTab(closed, "Sandbox");
    else closed->hide();
    auto now = settings["sandbox"].toObject();
    auto allClosed = check(t("Tüm Mirrors oyunlarını sandbox’ta aç", "Run all Mirrors games in a sandbox"), now["all"].toBool());
    allClosed->setProperty("part", "sandboxAll");
    auto net = netBox(now["net"].toBool()), sound = soundBox(now["sound"].toBool());
    sl->addWidget(allClosed);
    sl->addWidget(net);
    sl->addWidget(sound);
    for (auto c : {net, sound}) {
        c->setEnabled(allClosed->isChecked());
        connect(allClosed, &QCheckBox::toggled, c, &QWidget::setEnabled);
    }
    auto closedHint = label(sandboxHint() + "\n\n" +
        t("Tek bir prefix için Prefix ayarları → Sandbox. Steam ve diğer istemcilerin oyunları bu ayardan etkilenmez.",
          "For a single prefix use Prefix settings → Sandbox. Games of Steam and other clients are not affected."), "muted");
    closedHint->setWordWrap(true);
    sl->addWidget(closedHint);
    sl->addStretch();
    auto actions = line();
    actions->addWidget(button(t("Mirrors klasörü", "Mirrors folder"), [] { reveal(root); }));
    actions->addStretch();
    auto back = button(t("Vazgeç", "Cancel"), [&] { d.reject(); });
    actions->addWidget(back);
    auto ok = button(
        t("Kaydet", "Save"),
        [&] {
            if (!acceptKey(key->keySequence(), opt("hot", "Meta+Alt+M")))
                return;
            // Other keys belong to translation and the friend bridge.
            const J chosen{{"lang", lang->currentData().toInt()},           {"color", hue->currentIndex()},
                         {"covers", covers->isChecked()},          {"pad", padOpt->isChecked()}, {"wiiHid", wii->isChecked()},
                         {"runtimeUpdates", updates->isChecked()}, {"default", def->currentText()},
                         {"hot", key->keySequence().toString()},   {"deleteGame", delGame->isChecked()},
                         {"deletePrefix", delPrefix->isChecked()},
                         {"sandbox", J{{"all", allClosed->isChecked()}, {"net", net->isChecked()}, {"sound", sound->isChecked()}}}};
            for (auto it = chosen.begin(); it != chosen.end(); ++it) settings[it.key()] = it.value();
            d.accept();
            save();
            QTimer::singleShot(0, this, [this] {
                build();
                hotkeys();
                setupGamepad();
            });
        },
        "primary");
    actions->addWidget(ok);
    l->addLayout(actions);
    auto available = [=, this] {
        auto item = list->currentData().toJsonObject();
        auto kind = item["source"].toString();
        bool local = kind == "local", anonymous = kind == "anonymous";
        bool exists = runners().contains(item["key"].toString());
        install->setEnabled(!item.isEmpty() && !exists && !installer && sync->isEnabled());
        install->setText(exists      ? t("Kurulu", "Installed")
                         : local     ? t("Kopyala", "Copy")
                         : anonymous ? t("İndir / güncelle", "Get / update")
                                     : t("İndir", "Download"));
    };
    auto fill = [=, this] {
        QSignalBlocker guard(list);
        auto old = list->currentData().toJsonObject()["key"].toString();
        list->clear();
        auto items = list->property("catalog").toJsonArray();
        auto current = runners();
        for (auto v : items) {
            auto item = v.toObject();
            auto key = item["key"].toString();
            if (filter->currentIndex() && !key.startsWith(filter->currentText() + "-"))
                continue;
            auto source = item["source"].toString();
            QString text = key;
            if (source == "anonymous")
                text = t("Valve Experimental · Çevrimiçi (SteamCMD)",
                         "Valve Experimental · Online (SteamCMD)");
            else if (current.contains(key))
                text += t("  ·  Kurulu", "  ·  Installed");
            else if (item["state"] == "update")
                text += t("  ·  Güncelleme var", "  ·  Update available");
            else if (item["state"] == "unknown")
                text += t("  ·  Eski derleme bilinmiyor, ayrı kopya", "  ·  Unknown old build, separate copy");
            else if (source == "local")
                text += t("  ·  Yerel Steam", "  ·  Local Steam");
            else
                text += "  ·  " + Str::number(item["size"].toInteger() / 1048576) + " MB";
            list->addItem(text, item);
            if (key == old)
                list->setCurrentIndex(list->count() - 1);
        }
        available();
    };
    connect(list, &QComboBox::currentIndexChanged, &d, available);
    connect(filter, &QComboBox::currentIndexChanged, &d, fill);
    connect(sync, &QPushButton::clicked, &d, [=, this, &d] {
        sync->setEnabled(false);
        install->setEnabled(false);
        progress->hide();
        status->setText(
            t("Yerel Steam, Pacman ve GitHub taranıyor…", "Checking local Steam, Pacman and GitHub…"));
        auto proc = worker(90000);
        track(proc);
        list->setProperty("catalog", QJsonArray{});
        fill();
        auto readCatalog = [=] {
            while (proc->canReadLine()) {
                auto doc = QJsonDocument::fromJson(proc->readLine());
                if (doc.isArray()) {
                    list->setProperty("catalog", doc.array());
                    fill();
                }
            }
        };
        connect(proc, &QProcess::readyReadStandardOutput, &d, readCatalog);
        connect(proc, &QProcess::finished, proc, &QObject::deleteLater);
        connect(proc, &QProcess::finished, &d, [=, this](int rc) {
            readCatalog();
            sync->setEnabled(true);
            if (proc->property("cancelled").toBool()) {
                available();
                status->setText(t("Yenileme iptal edildi.", "Refresh cancelled."));
                return;
            }
            available();
            status->setText(
                rc ? t("Bazı kaynaklara ulaşılamadı. Yerel sürümler kullanılabilir.",
                       "Some sources are offline. Local builds are available.")
                   : t("Yerel sürümler kopyalanır. Experimental, SteamCMD ile oturum açmadan "
                       "indirilebilir.",
                       "Local builds are copied. Experimental can be downloaded with anonymous SteamCMD."));
        });
        proc->start("/usr/bin/python3", {"-I", root + "/bin/worker.py", "catalog"});
    });
    connect(tabs, &QTabWidget::currentChanged, &d, [=](int i) {
        if (i == 1 && !list->count() && sync->isEnabled())
            sync->click();
    });
    connect(install, &QPushButton::clicked, &d, [=, this, &d] {
        if (installer)
            return;
        auto item = list->currentData().toJsonObject();
        auto kind = item["source"].toString();
        auto proc = worker(3 * 3600 * 1000);
        track(proc);
        installer = proc;
        proc->setProperty("key", item["key"].toString());
        progress->show();
        progress->setValue(0);
        sync->setEnabled(false);
        list->setEnabled(false);
        install->setEnabled(false);
        filter->setEnabled(false);
        status->setText(kind == "local" ? t("Bağımsız kopya hazırlanıyor…", "Creating a private copy…")
                        : kind == "anonymous" ? t("Yalıtılmış SteamCMD ile Experimental alınıyor…",
                                                  "Downloading Experimental with isolated SteamCMD…")
                                              : t("İndiriliyor…", "Downloading…"));
        connect(proc, &QProcess::readyReadStandardOutput, proc, [proc] {
            while (proc->canReadLine()) {
                auto data = proc->readLine().trimmed();
                if (data.startsWith("installed:"))
                    proc->setProperty("key", Str::fromUtf8(data.mid(10)));
                else
                    proc->setProperty("percent", data.toInt());
            }
        });
        connect(proc, &QProcess::readyReadStandardOutput, &d, [=] {
            int p = proc->property("percent").toInt();
            progress->setValue(p);
            if (p >= 92)
                status->setText(t("Doğrulanıyor ve hazırlanıyor…", "Verifying and preparing…"));
        });
        connect(proc, &QProcess::finished, this, [=, this](int rc) {
            if (proc->property("cancelled").toBool()) return;
            note(rc ? t("Kurulum başarısız.", "Install failed.")
                    : proc->property("key").toString() + t(" hazır.", " ready."));
        });
        connect(proc, &QProcess::finished, &d, [=, this](int rc) {
            sync->setEnabled(true);
            list->setEnabled(true);
            filter->setEnabled(true);
            fill();
            Str runner = proc->property("key").toString();
            if (proc->property("cancelled").toBool()) {
                progress->hide();
                status->setText(t("İptal edildi. Önceki sürüm korundu.", "Cancelled. Previous version kept."));
            } else if (!rc && runners().contains(runner)) {
                progress->setValue(100);
                def->clear();
                def->addItems(runners());
                def->setCurrentText(runner);
                status->setText(runner + t(" hazır. Varsayılan yapmak için Kaydet.",
                                           " ready. Save to set as default."));
            } else
                status->setText(t("Kurulum başarısız. ", "Installation failed. ") +
                                Str::fromUtf8(proc->readAllStandardError()).right(145));
        });
        proc->start("/usr/bin/python3",
                    {"-I", root + "/bin/worker.py", "install",
                     Str::fromUtf8(QJsonDocument(item).toJson(QJsonDocument::Compact))});
    });
    d.exec();
}
