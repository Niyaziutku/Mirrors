// Empty EXE options inherit the current prefix. Explicit options replace the whole plan.
J effectiveOptions(const Game &game) const {
    return game.launchOptions.isEmpty() ? boxes.value(game.box).defaults : game.launchOptions;
}
struct LaunchPlan {
    QStringList args, wrappers;
    QMap<Str, Str> vars;
    Str cwd;
};

Str toolPath(Str name) const {
#ifdef MIRRORS_TEST
    if (qEnvironmentVariableIsSet("MIRRORS_FIXTURE"))
        return root + "/tools/" + name;
#endif
    return "/usr/bin/" + name;
}
bool available(Str name) const {
    QFileInfo file(toolPath(name));
    return file.isFile() && file.isExecutable();
}
static J readOptions(QJsonValue value) {
    if (value.isUndefined())
        return {};
    if (!value.isObject())
        throw std::runtime_error("Invalid launch settings in library.json");
    auto obj = value.toObject();
    for (auto k : {"args", "cwd", "env"})
        if (obj.contains(k) && !obj[k].isString())
            throw std::runtime_error("Invalid launch text in library.json");
    for (auto k : {"wined3d", "noFsync", "log", "gamescope", "gamemoderun", "mangohud"})
        if (obj.contains(k) && !obj[k].isBool())
            throw std::runtime_error("Invalid launch switch in library.json");
    return obj;
}
Str makePlan(const J &options, LaunchPlan &plan) const {
    plan = {};
    auto args = options["args"].toString(), env = options["env"].toString();
    plan.cwd = options["cwd"].toString();
    if (args.size() > 16384 || env.size() > 16384 || plan.cwd.size() > 4096 || args.contains(QChar::Null) ||
        env.contains(QChar::Null) || plan.cwd.contains(QChar::Null))
        return t("Başlatma verisi çok uzun veya geçersiz.", "Launch data is too long or invalid.");
    if (!plan.cwd.isEmpty() && (!QDir::isAbsolutePath(plan.cwd) || !QFileInfo(plan.cwd).isDir() ||
                                !QFileInfo(plan.cwd).isExecutable()))
        return t("Erişilebilir bir mutlak klasör yolu seç.", "Choose an accessible absolute directory.");

    // No shell parsing or quote removal. Each nonempty line becomes one argv element.
    plan.args = args.split('\n', Qt::SkipEmptyParts);
    // Do not let profiles redirect UMU, inject a loader, or configure a wrapper's interpreter.
    static const QRegularExpression allowed(
        R"(\A(?:(?:GAME|APP)_[A-Z0-9_]+|DXVK_(?:HUD|FRAME_RATE|LOG_LEVEL|STATE_CACHE)|VKD3D_DEBUG|WINEDEBUG|SDL_(?:AUDIODRIVER|VIDEODRIVER)|LANG|LC_ALL|TZ|MESA_VK_WSI_PRESENT_MODE|vblank_mode)\z)");
    for (auto line : env.split('\n', Qt::SkipEmptyParts)) {
        auto pos = line.indexOf('=');
        auto key = line.left(pos);
        if (pos < 1 || !allowed.match(key).hasMatch() || plan.vars.contains(key))
            return t("Ortam satırını kontrol et. Ad desteklenmiyor, tekrarlı veya = eksik.",
                     "Check environment lines. Unsupported or duplicate name, or missing =.");
        plan.vars.insert(key, line.mid(pos + 1));
    }
    if (options["wined3d"].toBool())
        plan.vars.insert("PROTON_USE_WINED3D", "1");
    if (options["noFsync"].toBool())
        plan.vars.insert("PROTON_NO_FSYNC", "1");
    if (options["log"].toBool()) {
        plan.vars.insert("PROTON_LOG", "1");
        plan.vars.insert("PROTON_LOG_DIR", root + "/logs");
    }
    for (Str exe : {"gamescope", "gamemoderun", "mangohud"}) {
        if (!options[exe].toBool())
            continue;
        if (!available(exe))
            return exe + t(" bulunamadı. Aracı kur veya seçimi kaldır.",
                           " unavailable. Install it or clear its checkbox.");
        plan.wrappers << toolPath(exe);
        if (exe == "gamescope")
            plan.wrappers << "--";
    }
    return {};
}

QComboBox *templates(bool current = false) {
    auto list = new QComboBox;
    list->setObjectName("templates");
    if (current)
        list->addItem(t("Mevcut ayarlar", "Current settings"));
    list->addItem(t("Varsayılan · Ek seçenek yok", "Default · No extra options"), J{});
    list->addItem(t("Oyun · DXVK FPS göstergesi", "Game · DXVK FPS counter"), J{{"env", "DXVK_HUD=fps"}});
    list->addItem(t("Eski oyun · WineD3D / OpenGL", "Legacy game · WineD3D / OpenGL"),
                  J{{"wined3d", true}});
    list->addItem(t("Uygulama · DXVK 30 FPS sınırı", "Application · DXVK 30 FPS cap"),
                  J{{"env", "DXVK_FRAME_RATE=30"}});
    for (auto it = profiles.constBegin(); it != profiles.constEnd(); ++it)
        list->addItem("★ " + it.key(), it.value().toObject());
    return list;
}
QLabel *templateHint() {
    auto hint = label(t("Şablonlar yalnızca başlatma ayarlarını kopyalar. Bağımlılık kurmaz.",
                        "Templates only copy launch settings. They install no dependencies."),
                      "muted");
    hint->setWordWrap(true);
    return hint;
}

void launchEditor(Str id, J *draft = nullptr) {
    if (draft ? (!boxes.contains(id) || busy(id)) : (!games.contains(id) || jobs.contains(id)))
        return;
    QDialog d(this);
    d.setWindowTitle(t("Başlatma seçenekleri · ", "Launch options · ") + (draft ? boxes[id].name : games[id].name));
    d.setMinimumWidth(570);
    auto l = vbox(&d, 16);
    l->setSpacing(9);
    auto presets = templates(true);
    auto original = draft ? *draft : games[id].launchOptions;
    presets->setItemData(0, draft ? original : effectiveOptions(games[id]));
    auto scope = label(draft ? t("Prefix varsayılanı · EXE ayarları önceliklidir.", "Prefix default · EXE settings take priority.")
                             : original.isEmpty() ? t("Prefix kullanılıyor. Kaydet bu EXE’ye özel ayar oluşturur.", "Inheriting prefix. Save creates an EXE override.")
                                                  : t("Bu EXE kendi ayarlarını kullanıyor.", "This EXE uses its own options."), "muted");
    l->addWidget(scope);
    auto top = line();
    top->addWidget(presets, 1);
    auto apply = button(t("Uygula", "Apply"), [] {});
    top->addWidget(apply);
    l->addLayout(top);
    l->addWidget(templateHint());
    auto tabs = new QTabWidget;
    auto basic = new QWidget;
    auto flags = new QWidget;
    auto layout = vbox(basic, 14);
    auto switches = vbox(flags, 14);
    tabs->addTab(basic, t("Argümanlar ve ortam", "Arguments and environment"));
    tabs->addTab(flags, t("Proton ve araçlar", "Proton and tools"));
    l->addWidget(tabs);
    auto args = new QPlainTextEdit;
    args->setObjectName("args");
    auto env = new QPlainTextEdit;
    env->setObjectName("env");
    for (auto edit : {args, env}) {
        edit->setLineWrapMode(QPlainTextEdit::NoWrap);
        edit->setFixedHeight(84);
    }
    args->setPlaceholderText("-windowed\n-profile\nPlayer One");
    env->setPlaceholderText("DXVK_HUD=fps\nGAME_MODE=practice");
    layout->addWidget(label(t("Her satıra bir argüman yaz. Tırnak ve %command% gerekmez.",
                              "One argument per line. No quotes or %command% needed.")));
    layout->addWidget(args);
    auto dir = line();
    auto cwd = new QLineEdit;
    cwd->setObjectName("cwd");
    cwd->setPlaceholderText(
        t("Çalışma dizini · Varsayılan EXE klasörü", "Working directory · Defaults to EXE folder"));
    cwd->setClearButtonEnabled(true);
    dir->addWidget(cwd);
    dir->addWidget(button(t("Göz at", "Browse"), [&] {
        auto p = QFileDialog::getExistingDirectory(&d, t("Klasör", "Folder"), cwd->text());
        if (!p.isEmpty())
            cwd->setText(p);
    }));
    layout->addLayout(dir);
    layout->addWidget(label(t("Ortam · Satır başına AD=değer. Gizli bilgi yazma.",
                              "Environment · One NAME=value per line. Do not enter secrets.")));
    layout->addWidget(env);
    auto names = label(t("GAME_*, APP_*, DXVK_HUD, DXVK_FRAME_RATE ve kılavuzdaki diğer izinli adlar.",
                         "GAME_*, APP_*, DXVK_HUD, DXVK_FRAME_RATE and other names in the guide."),
                       "muted");
    names->setWordWrap(true);
    layout->addWidget(names);
    layout->addStretch();

    QMap<Str, QCheckBox *> fields;
    auto flagField = [&](Str name, Str title) {
        auto field = check(title, false);
        fields[name] = field;
        field->setObjectName(name);
        switches->addWidget(field);
    };
    flagField("wined3d", t("DXVK yerine WineD3D kullan", "Use WineD3D instead of DXVK"));
    flagField("noFsync", t("FSync’i kapat", "Disable FSync"));
    flagField("log", t("Proton günlüğünü logs/ içine yaz", "Write Proton log to logs/"));
    switches->addWidget(label(t("İsteğe bağlı araçlar", "Optional tools"), "h3"));
    for (Str tool : {"gamescope", "gamemoderun", "mangohud"}) {
        auto title = tool == "gamescope" ? "Gamescope" : tool == "gamemoderun" ? "GameMode" : "MangoHud";
        flagField(tool, Str(title) + "  ·  " +
                            (available(tool) ? t("Bulundu", "Found") : t("Eksik · ", "Missing · ") + tool));
    }
    auto toolHint = label(
        t("Eksik araç seçiliyse başlatma durur. Araçların çalışması ekran sürücüsüne ve oturuma bağlıdır.",
          "A missing selected tool blocks launch. Tools depend on graphics drivers and session support."),
        "muted");
    toolHint->setWordWrap(true);
    switches->addWidget(toolHint);
    switches->addStretch();

    auto populate = [&] {
        auto o = presets->currentData().toJsonObject();
        args->setPlainText(o["args"].toString());
        env->setPlainText(o["env"].toString());
        cwd->setText(o["cwd"].toString());
        for (auto it = fields.begin(); it != fields.end(); ++it)
            it.value()->setChecked(o[it.key()].toBool());
    };
    connect(apply, &QPushButton::clicked, &d, populate);
    populate();
    auto name = new QLineEdit;
    name->setObjectName("profileName");
    name->setMaxLength(60);
    name->setPlaceholderText(t("İsteğe bağlı · Şablon olarak da kaydetmek için ad ver",
                               "Optional · Name this setup to also save it as a template"));
    if (draft) name->hide();
    l->addWidget(name);
    auto actions = line();
    if (!draft) actions->addWidget(button(t("Prefix ayarlarını kullan", "Use prefix defaults"), [&] {
        if (!games.contains(id) || jobs.contains(id)) return;
        games[id].launchOptions = {};
        if (save()) d.accept();
        else games[id].launchOptions = original;
    }));
    actions->addStretch();
    actions->addWidget(button(t("Vazgeç", "Cancel"), [&] { d.reject(); }));
    actions->addWidget(button(
        t("Kaydet", "Save"),
        [&] {
            J o{{"args", args->toPlainText()}, {"env", env->toPlainText()}, {"cwd", cwd->text()}};
            for (auto it = fields.begin(); it != fields.end(); ++it)
                if (it.value()->isChecked())
                    o[it.key()] = true;
            LaunchPlan plan;
            auto problem = makePlan(o, plan);
            if (!problem.isEmpty()) {
                error(problem);
                return;
            }
            if (draft) {
                *draft = o;
                d.accept();
                return;
            }
            auto key = name->text().simplified();
            if (!key.isEmpty() && profiles.contains(key) &&
                !confirm(t("Şablonu değiştir", "Replace template"), key, t("Değiştir", "Replace")))
                return;
            if (!games.contains(id) || jobs.contains(id))
                return;
            auto previous = profiles;
            if (!key.isEmpty())
                profiles[key] = o;
            games[id].launchOptions = o;
            if (!save()) {
                profiles = previous;
                games[id].launchOptions = original;
                return;
            }
            d.accept();
            refresh();
        },
        "primary"));
    l->addLayout(actions);
    d.exec();
}
