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
    for (auto k : {"args", "cwd", "env", "wrap"})
        if (obj.contains(k) && !obj[k].isString())
            throw std::runtime_error("Invalid launch text in library.json");
    for (auto k : {"wined3d", "noFsync", "log", "gamescope", "gamemoderun", "mangohud"})
        if (obj.contains(k) && !obj[k].isBool())
            throw std::runtime_error("Invalid launch switch in library.json");
    return obj;
}
// Drop empty values, so an untouched form never counts as an override.
static J compact(J options) {
    for (auto key : options.keys())
        if (options[key].toString().isEmpty() && !options[key].toBool()) options.remove(key);
    return options;
}
// One line as in Steam: NAME=value wrapper %command% arguments. Split like a shell, never given to one.
struct Word { Str text; bool quoted = false, assignment = false; };
static Str splitLine(const Str &line, QList<Word> &words) {
    static const QRegularExpression home(R"(\G(?:\$HOME(?![A-Za-z0-9_])|\$\{HOME\}))"), name(R"(\A[A-Za-z_][A-Za-z0-9_]*\z)");
    Word word;
    bool open = false;
    QChar quote;
    auto push = [&] { if (open) words << word; word = {}; open = false; };
    for (int i = 0; i < line.size(); ++i) {
        auto c = line[i];
        if (quote == '\'') {
            if (c == '\'') quote = {}; else word.text += c;
            continue;
        }
        if (c == '`' || (c == '$' && i + 1 < line.size() && line[i + 1] == '('))
            return t("Komut çalıştıran $( ) ve ` kullanılamaz.", "Commands inside $( ) or ` are not supported.");
        if (c == '$')
            if (auto m = home.match(line, i); m.hasMatch()) {
                word.text += QDir::homePath();
                open = true;
                i += m.capturedLength() - 1;
                continue;
            }
        if (c == '\\' && i + 1 < line.size() && (quote.isNull() || Str("\"\\$`").contains(line[i + 1]))) {
            word.text += line[++i];
            open = word.quoted = true;
            continue;
        }
        if (!quote.isNull()) {
            if (c == quote) quote = {}; else word.text += c;
            continue;
        }
        if (c.isSpace()) { push(); continue; }
        if (c == '"' || c == '\'') { quote = c; open = word.quoted = true; continue; }
        if (Str(";|&<>").contains(c))
            return t("%1 işareti komut sayılır. Metnin parçasıysa tırnak içine al.",
                     "%1 is a shell sign. Put it in quotes if it is part of the text.").arg(c);
        if (c == '=' && !word.quoted && !word.assignment && name.match(word.text).hasMatch()) word.assignment = true;
        if (c == '~' && !open && (i + 1 == line.size() || line[i + 1] == '/')) word.text += QDir::homePath();
        else word.text += c;
        open = true;
    }
    if (!quote.isNull()) return t("Kapanmamış tırnak var.", "A quote is not closed.");
    push();
    return {};
}
static Str readLine(const Str &line, J &options) {
    QList<Word> words;
    if (auto problem = splitLine(line, words); !problem.isEmpty()) return problem;
    int command = -1;
    for (int i = 0; i < words.size(); ++i)
        if (words[i].text == "%command%" && !words[i].quoted) {
            if (command >= 0) return t("%command% yalnızca bir kez yazılabilir.", "Write %command% only once.");
            command = i;
        }
    QStringList vars, wrap, args;
    QMap<Str, int> seen;
    int i = 0;
    if (command != 0 && !words.isEmpty() && words[0].text == "env") ++i;
    for (; i < words.size() && i != command && words[i].assignment; ++i) {
        auto key = words[i].text.section('=', 0, 0);
        if (seen.contains(key)) vars[seen[key]] = words[i].text; // the last one wins, as in a shell
        else { seen[key] = vars.size(); vars << words[i].text; }
    }
    static const QStringList tools{"gamescope", "gamemoderun", "mangohud", "prime-run", "game-performance", "env"};
    if (command < 0 && i < words.size() && tools.contains(words[i].text))
        return t("%1 için satıra %command% da yaz.", "Also write %command% on the line to use %1.").arg(words[i].text);
    for (; i < command; ++i) wrap << words[i].text;
    if (command >= 0) i = command + 1;
    for (; i < words.size(); ++i) if (!words[i].text.isEmpty()) args << words[i].text;
    options["env"] = vars.join('\n');
    options["wrap"] = wrap.join('\n');
    options["args"] = args.join('\n');
    return {};
}
static Str quoteWord(Str word) {
    static const QRegularExpression plain(R"(\A[A-Za-z0-9_@+=:,./-]+\z)");
    return plain.match(word).hasMatch() ? word : "'" + word.replace("'", "'\\''") + "'";
}
static Str writeLine(const J &options) {
    QStringList out;
    for (auto entry : options["env"].toString().split('\n', Qt::SkipEmptyParts)) {
        auto pos = entry.indexOf('=');
        auto value = entry.mid(pos + 1);
        out << entry.left(pos + 1) + (value.isEmpty() ? Str() : quoteWord(value));
    }
    for (auto word : options["wrap"].toString().split('\n', Qt::SkipEmptyParts)) out << quoteWord(word);
    auto args = options["args"].toString().split('\n', Qt::SkipEmptyParts);
    if (!out.isEmpty() || !args.isEmpty()) out << "%command%";
    for (auto word : args) out << quoteWord(word);
    return out.join(' ');
}
Str findTool(Str name) const {
    if (name.contains('/')) {
        QFileInfo file(name);
        return file.isAbsolute() && file.isFile() && file.isExecutable() ? name : Str();
    }
    if (available(name)) return toolPath(name);
#ifdef MIRRORS_TEST
    if (qEnvironmentVariableIsSet("MIRRORS_FIXTURE")) return {};
#endif
    return QStandardPaths::findExecutable(name);
}
Str makePlan(const J &options, LaunchPlan &plan) const {
    plan = {};
    auto args = options["args"].toString(), env = options["env"].toString(), wrap = options["wrap"].toString();
    plan.cwd = options["cwd"].toString();
    if (args.size() > 16384 || env.size() > 16384 || wrap.size() > 16384 || plan.cwd.size() > 4096 ||
        (args + env + wrap + plan.cwd).contains(QChar::Null))
        return t("Başlatma verisi çok uzun veya geçersiz.", "Launch data is too long or invalid.");
    if (!plan.cwd.isEmpty() && (!QDir::isAbsolutePath(plan.cwd) || !QFileInfo(plan.cwd).isDir() ||
                                !QFileInfo(plan.cwd).isExecutable()))
        return t("Erişilebilir bir mutlak klasör yolu seç.", "Choose an accessible absolute directory.");

    // Each nonempty line becomes one argv element.
    plan.args = args.split('\n', Qt::SkipEmptyParts);
    // Mirrors sets these itself. Changing them would leave the prefix or break the runner.
    static const QRegularExpression valid(R"(\A[A-Za-z_][A-Za-z0-9_]*\z)");
    static const QRegularExpression reserved(
        R"(\A(?:WINEPREFIX|WINELOADER|WINESERVER|PROTONPATH|PROTON_VERB|GAMEID|UMU_.*|STEAM_COMPAT_.*|XDG_.*|PYTHON.*|LD_.*|DBUS_.*|HOME|PATH|BASH_ENV|ENV|USER|SHELL|IFS)\z)");
    for (auto line : env.split('\n', Qt::SkipEmptyParts)) {
        auto pos = line.indexOf('=');
        auto key = line.left(pos), value = line.mid(pos + 1);
        if (pos < 1 || !valid.match(key).hasMatch() || plan.vars.contains(key))
            return t("Hatalı veya tekrarlı değişken: %1", "Invalid or repeated variable: %1").arg(line.left(60));
        if (key == "LD_PRELOAD" && value.isEmpty()) { // common Steam overlay fix, harmless
            plan.vars.insert(key, value);
            continue;
        }
        if (reserved.match(key).hasMatch())
            return t("%1 değişkenini Mirrors yönetir, buradan değiştirilemez.",
                     "Mirrors manages %1. It cannot be changed here.").arg(key);
        plan.vars.insert(key, key == "WINEDLLOVERRIDES" ? "winemenubuilder.exe=d;" + value : value);
    }
    if (plan.vars.contains("PROTON_LOG") && !plan.vars.contains("PROTON_LOG_DIR"))
        plan.vars.insert("PROTON_LOG_DIR", root + "/logs");
    if (options["wined3d"].toBool())
        plan.vars.insert("PROTON_USE_WINED3D", "1");
    if (options["noFsync"].toBool())
        plan.vars.insert("PROTON_NO_FSYNC", "1");
    if (options["log"].toBool()) {
        plan.vars.insert("PROTON_LOG", "1");
        plan.vars.insert("PROTON_LOG_DIR", root + "/logs");
    }
    auto typed = wrap.split('\n', Qt::SkipEmptyParts);
    auto addTyped = [&]() -> Str {
        if (typed.isEmpty()) return {};
        auto tool = findTool(typed.first());
        if (tool.isEmpty())
            return t("%1 bulunamadı. Adını kontrol et veya aracı kur.",
                     "%1 was not found. Check its name or install it.").arg(typed.first());
        plan.wrappers << tool << typed.mid(1);
        return {};
    };
    for (Str exe : {"gamescope", "", "gamemoderun", "mangohud"}) {
        if (exe.isEmpty()) {
            if (auto problem = addTyped(); !problem.isEmpty()) return problem;
            continue;
        }
        if (!options[exe].toBool() || typed.contains(exe))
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


void launchEditor(Str id, J *draft = nullptr) {
    if (draft ? (!boxes.contains(id) || busy(id)) : (!games.contains(id) || jobs.contains(id)))
        return;
    QDialog d(this);
    d.setWindowTitle(t("Başlatma seçenekleri · ", "Launch options · ") + (draft ? boxes[id].name : games[id].name));
    d.setMinimumWidth(570);
    auto l = vbox(&d, 16);
    l->setSpacing(9);
    auto original = draft ? *draft : games[id].launchOptions;
    auto inherited = draft ? J{} : compact(boxes.value(games[id].box).defaults);
    l->addWidget(label(draft ? t("Prefix varsayılanı","Prefix default")
        : original.isEmpty() ? t("Prefix ayarları","Prefix settings") : t("EXE ayarları","EXE settings"),"muted"));

    auto command = new QLineEdit;
    command->setObjectName("launchLine");
    command->setPlaceholderText("DXVK_HUD=fps gamemoderun %command% -windowed");
    command->setMaxLength(16000);
    l->addWidget(command);
    auto help = label({}, "muted");
    help->setWordWrap(true);
    l->addWidget(help);
    auto presets = templates(true);
    presets->setItemData(0, draft ? original : effectiveOptions(games[id]));
    auto top = line();
    top->addWidget(label(t("Hazır ayar", "Template")));
    top->addWidget(presets, 1);
    l->addLayout(top);

    QMap<Str, QCheckBox *> fields;
    auto flags = new QGridLayout;
    flags->setHorizontalSpacing(20);
    auto flagField = [&](Str name, Str title) {
        auto field = check(title, false);
        field->setObjectName(name);
        flags->addWidget(field, fields.size() % 3, fields.size() / 3);
        fields[name] = field;
    };
    flagField("wined3d", t("DXVK yerine WineD3D kullan", "Use WineD3D instead of DXVK"));
    flagField("noFsync", t("FSync’i kapat", "Disable FSync"));
    flagField("log", t("Proton günlüğünü logs/ içine yaz", "Write Proton log to logs/"));
    for (Str tool : {"gamescope", "gamemoderun", "mangohud"}) {
        auto title = tool == "gamescope" ? "Gamescope" : tool == "gamemoderun" ? "GameMode" : "MangoHud";
        flagField(tool, Str(title) + (available(tool) ? Str() : "  ·  " + t("Kurulu değil", "Not installed")));
    }
    l->addLayout(flags);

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
    l->addLayout(dir);

    // The form as stored options, or the reason why it cannot be used.
    auto collect = [&](J &o) -> Str {
        o = J{{"cwd", cwd->text().trimmed()}};
        if (auto problem = readLine(command->text(), o); !problem.isEmpty()) return problem;
        for (auto it = fields.begin(); it != fields.end(); ++it)
            if (it.value()->isChecked()) o[it.key()] = true;
        o = compact(o);
        LaunchPlan plan;
        return makePlan(o, plan);
    };
    auto explain = [&] {
        J o;
        auto problem = collect(o);
        help->setText(!problem.isEmpty() ? "⚠  " + problem
            : t("Steam’deki gibi yaz: önce değişkenler, sonra araçlar, %command% ve oyunun argümanları.",
                "Write it as in Steam: variables, then tools, %command% and the game's arguments."));
    };
    auto populate = [&] {
        auto o = presets->currentData().toJsonObject();
        command->setText(writeLine(o));
        command->setCursorPosition(0);
        cwd->setText(o["cwd"].toString());
        for (auto it = fields.begin(); it != fields.end(); ++it) {
            it.value()->setChecked(o[it.key()].toBool());
            auto tool = QStringList{"gamescope", "gamemoderun", "mangohud"}.contains(it.key());
            it.value()->setEnabled(!tool || available(it.key()) || it.value()->isChecked());
        }
        explain();
    };
    connect(presets, &QComboBox::currentIndexChanged, &d, populate);
    connect(command, &QLineEdit::textChanged, &d, explain);
    connect(cwd, &QLineEdit::textChanged, &d, explain);
    for (auto field : fields) connect(field, &QCheckBox::toggled, &d, explain);
    populate();
    auto name = new QLineEdit;
    name->setObjectName("profileName");
    name->setMaxLength(60);
    name->setPlaceholderText(t("İsteğe bağlı · Şablon olarak da kaydetmek için ad ver",
                               "Optional · Name this setup to also save it as a template"));
    if (draft) name->hide();
    l->addWidget(name);
    auto actions = line();
    if (!draft && !original.isEmpty()) actions->addWidget(button(t("Prefix ayarlarını kullan", "Use prefix defaults"), [&] {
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
            J o;
            if (auto problem = collect(o); !problem.isEmpty()) {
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
            // Unchanged prefix settings stay inherited. A cleared form over them is a real choice.
            games[id].launchOptions = original.isEmpty() && o == inherited ? J{}
                : o.isEmpty() && !inherited.isEmpty() ? J{{"args", ""}} : o;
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
