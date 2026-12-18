J emulators;

static bool romType(Str platform, Str path) {
    auto suffix = QFileInfo(path).suffix().toLower();
    return platform == "GBA" ? suffix == "gba"
                             : platform == "Switch" && (suffix == "xci" || suffix == "nsp");
}
bool emulatorBinary(Str platform, Str path) const {
    QFileInfo f(path);
    if (!f.isAbsolute() || !f.isFile() || !f.isExecutable())
        return false;
    auto name = f.fileName().toLower();
    if (platform == "GBA")
        return name == "mgba-qt" || name == "mgba";
    return platform == "Switch" &&
           (name == "ryujinx" || name == "ryujinx.ava" || name == "ryujinx.appimage");
}
bool scanRoms(Str platform, Str folder, Str program) {
    if (!emulatorBinary(platform, program) || !QFileInfo(folder).isDir() ||
        !QFileInfo(folder).isReadable() || !QFileInfo(folder).isAbsolute())
        return false;
    folder = canonical(folder);
    if (folder.isEmpty() || folder == "/")
        return false;
    J next = sources;
    for (auto id : next.keys())
        if (next[id].toObject()["source"] == platform)
            next.remove(id);
    QDirIterator files(folder, QDir::Files | QDir::NoSymLinks | QDir::Readable);
    while (files.hasNext()) {
        auto path = files.next();
        if (!romType(platform, path))
            continue;
        next[sourceKey(platform, path)] =
            J{{"source", platform}, {"name", QFileInfo(path).completeBaseName()}, {"target", path}};
    }
    sources = next;
    emulators[platform] = J{{"folder", folder}, {"program", program}};
    return true;
}
bool playRom(Str platform, Str path) {
    auto config = emulators[platform].toObject();
    auto program = config["program"].toString();
    QFileInfo f(path);
    return emulatorBinary(platform, program) && romType(platform, path) && f.isFile() && f.isReadable() &&
           f.isAbsolute() && !f.isSymLink() && canonical(path) == path &&
           f.absolutePath() == config["folder"].toString() && dispatch(program, {path});
}
// Optional user-entered locations are checked only for existence and never persisted.
static bool localResource(Str path) {
    QFileInfo f(path);
    return f.isAbsolute() && f.isFile() && f.isReadable() && !f.isSymLink();
}
void emulatorPanel(QWidget *parent) {
    QDialog d(parent);
    d.setWindowTitle(t("Emülatörler", "Emulators"));
    d.setMinimumWidth(620);
    auto l = vbox(&d);
    auto tabs = new QTabWidget;
    l->addWidget(tabs);
    for (Str type : {"GBA", "Switch"}) {
        auto page = new QWidget;
        tabs->addTab(page, type);
        auto layout = vbox(page);
        auto config = emulators[type].toObject();
        auto program = new QLineEdit(config["program"].toString());
        if (program->text().isEmpty() && type == "GBA" && available("mgba-qt"))
            program->setText(toolPath("mgba-qt"));
        auto folder = new QLineEdit(config["folder"].toString());
        auto row = line();
        row->addWidget(program);
        row->addWidget(button(type == "GBA" ? "mGBA…" : "Ryujinx…", [&, program] {
            auto path = QFileDialog::getOpenFileName(
                &d, t("Güvendiğin emülatörü seç", "Choose a trusted emulator"));
            if (!path.isEmpty())
                program->setText(path);
        }));
        layout->addLayout(row);
        auto dir = line();
        dir->addWidget(folder);
        dir->addWidget(button(t("Oyun klasörü…", "Game folder…"), [&, folder] {
            auto path = QFileDialog::getExistingDirectory(&d, t("Oyun klasörü", "Game folder"));
            if (!path.isEmpty())
                folder->setText(path);
        }));
        layout->addLayout(dir);
        layout->addWidget(label(type == "GBA" ? "mGBA · .gba" : "Ryujinx · .xci / .nsp", "muted"));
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
        auto hint = label(t("Oyun içi tuş atamalarını emülatörün giriş ayarlarında yap. Mirrors yalnızca "
                            "oyun dosyasının yolunu iletir.",
                            "Configure in-game controls in the emulator’s input settings. Mirrors passes "
                            "only the game path."),
                          "muted");
        hint->setWordWrap(true);
        layout->addWidget(hint);
        layout->addStretch();
        layout->addWidget(button(t("Ayarlar için emülatörü aç", "Open emulator for settings"), [=, this] {
            if (!emulatorBinary(type, program->text()) || !dispatch(program->text(), {}))
                error(t("Emülatörü kontrol et.", "Check the emulator executable."));
        }));
        layout->addWidget(button(
            t("Tara ve kaydet", "Scan and save"),
            [&, type, folder, program] {
                if (!scanRoms(type, folder->text(), program->text())) {
                    error(t("Klasör veya emülatör geçersiz.", "Invalid folder or emulator."));
                    return;
                }
                if (save())
                    d.accept();
            },
            "primary"));
    }
    d.exec();
}
