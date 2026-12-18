J emulators;
// Optional user-entered locations are checked only for existence and never persisted.
static bool localResource(Str path) {
    QFileInfo f(path);
    return f.isAbsolute() && f.isFile() && f.isReadable() && !f.isSymLink();
}
Str lastSystem;
void emulatorPanel(QWidget *parent,Str initial={}) {
    lastSystem=initial;
    QDialog d(parent);
    d.setWindowTitle(t("Emülatörler", "Emulators"));
    d.setMinimumWidth(620);
    auto l = vbox(&d);
    auto selector = new QComboBox;
    selector->setObjectName("system");
    l->addWidget(label(t("Önce sistemi seç. ISO ve CHD gibi biçimlerde seçimin belirleyicidir.",
                         "Choose the system first. Your choice determines how ISO and CHD files launch."),
                       "muted"));
    l->addWidget(selector);
    auto formPages = new QStackedWidget;
    l->addWidget(formPages);
    for (const auto &a : adapters()) {
        auto type = a.system;
        selector->addItem(type + "  ·  " + a.label +
                          (type == "PS4" ? t(" · Deneysel", " · Experimental") : ""));
        auto page = new QWidget;
        formPages->addWidget(page);
        auto layout = vbox(page);
        auto config = emulators[type].toObject();
        auto program = new QLineEdit(config["program"].toString());
        program->setObjectName("program");
        program->setPlaceholderText(t("Yerel emülatör yolu", "Local emulator path"));
        for (const auto &exe : a.binaries)
            if (program->text().isEmpty() && available(exe))
                program->setText(toolPath(exe));
        auto folder = new QLineEdit(config["folder"].toString());
        folder->setObjectName("folder");
        auto row = line();
        row->addWidget(program);
        row->addWidget(button(a.label + "…", [&, program] {
            auto path = QFileDialog::getOpenFileName(
                &d, t("Güvendiğin emülatörü seç", "Choose a trusted emulator"));
            if (!path.isEmpty())
                program->setText(path);
        }));
        layout->addLayout(row);
        if(type=="NDS"){
            auto packages=line();
            packages->addWidget(button(t("Linux x64 · melonDS 1.1 kur","Install melonDS 1.1 · Linux x64"),
                                   [&,program]{installNds(&d,"appimage",program);}));
            layout->addLayout(packages);
            if(program->text().isEmpty() && trustedPackage(managedPath("appimage")))
                program->setText(managedPath("appimage"));
        }
        auto dir = line();
        dir->addWidget(folder);
        dir->addWidget(button(t("Oyun klasörü…", "Game folder…"), [&, folder] {
            auto path = QFileDialog::getExistingDirectory(&d, t("Oyun klasörü", "Game folder"));
            if (!path.isEmpty())
                folder->setText(path);
        }));
        layout->addLayout(dir);
        auto formats = a.bootFiles.isEmpty() ? "." + a.extensions.join("  .") : a.bootFiles.join("  /  ");
        layout->addWidget(label(type + "  ·  " + formats, "muted"));
        if (!a.core.isEmpty())
            layout->addWidget(label((coreReady(a) ? t("Çekirdek bulundu · ", "Core found · ")
                                                  : t("Çekirdek eksik · ", "Missing core · ")) +
                                        coreFile(a),
                                    "muted"));
        if (type == "Switch") {
            auto hint = label(t("Yerel dosyalar isteğe bağlıdır. Yalnızca yol kontrol edilir. Kurulum "
                                "durumu emülatörde doğrulanır.",
                                "Optional local paths. Only file presence is checked. Verify installation "
                                "in the emulator."),
                              "muted");
            hint->setWordWrap(true);
            layout->addWidget(hint);
            for (Str what : {"Keys", "Firmware"}) {
                auto res = line();
                auto path = new QLineEdit;
                path->setPlaceholderText(what);
                auto status = label(t("Seçilmedi", "Not selected"), "muted");
                connect(path, &QLineEdit::textChanged, &d, [status](Str text) {
                    status->setText(localResource(text) ? t("Dosya var", "File present")
                                                        : t("Doğrulanmadı", "Unverified"));
                });
                res->addWidget(path);
                res->addWidget(button(t("Seç", "Choose"), [&, path, what] {
                    auto selected = QFileDialog::getOpenFileName(&d, what);
                    if (!selected.isEmpty())
                        path->setText(selected);
                }));
                res->addWidget(status);
                layout->addLayout(res);
            }
        }
        auto hint = label(t("Oyun içi tuş atamalarını emülatörün giriş ayarlarında yap. Ek seçenekler "
                            "emülatör sürümüne bağlıdır.",
                            "Configure in-game controls in the emulator’s input settings. Options depend on "
                            "the emulator version."),
                          "muted");
        hint->setWordWrap(true);
        layout->addWidget(hint);
        layout->addStretch();
        layout->addWidget(button(t("Ayarlar için emülatörü aç", "Open emulator for settings"), [=, this] {
            if (!emulatorBinary(type, program->text()) || !runEmulator(program->text(), {}))
                error(t("Emülatörü kontrol et.", "Check the emulator executable."));
        }));
        layout->addWidget(button(
            t("Tara ve kaydet", "Scan and save"),
            [&, type, folder, program] {
                auto oldSources = sources, oldSettings = emulators;
                if (!scanRoms(type, folder->text(), program->text())) {
                    error(t(
                        "Eşleşen oyun bulunamadı. Sistem, klasör, çekirdek ve emülatör yolunu kontrol et.",
                        "No matching game. Check the system, folder, core and emulator path."));
                    return;
                }
                if (save()) {lastSystem=type; d.accept();}
                else {
                    sources = oldSources;
                    emulators = oldSettings;
                }
            },
            "primary"));
    }
    connect(selector, &QComboBox::currentIndexChanged, formPages, &QStackedWidget::setCurrentIndex);
    if(!initial.isEmpty())selector->setCurrentIndex(qMax(0,selector->findText(initial+"  ·",Qt::MatchStartsWith)));
    if(d.exec()==QDialog::Accepted) refresh();
}
