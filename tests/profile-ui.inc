// Run through the same modal widgets used by the context menu.
if (qEnvironmentVariableIsSet("MIRRORS_FIXTURE")) {
    if (qEnvironmentVariableIsSet("MIRRORS_TRANSLATE")) {
        auto original=h.games.value("legacy");
        if (h.diyalogVersion()!="2.0.0") qFatal("Missing embedded plugin");
        bool decline=qEnvironmentVariableIsSet("MIRRORS_DECLINE");
        bool entered=false, sawProgress=false, finished=false;
        QTimer monitor;
        QObject::connect(&monitor,&QTimer::timeout,&h,[&]{
            auto d=qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!d) return;
            auto bar=d->findChild<QProgressBar *>("translationProgress");
            auto label=d->findChild<QLabel *>("translationStatus");
            if (entered && qobject_cast<QMessageBox *>(d)) return;
            if (!bar || !label) qFatal("Translation controls");
            if (!entered) {
                entered=true;
                auto from=d->findChild<QComboBox *>("sourceLanguage");
                auto to=d->findChild<QComboBox *>("targetLanguage");
                from->setCurrentIndex(from->findData("en"));
                to->setCurrentIndex(to->findData("tr"));
                auto engine=d->findChild<QComboBox *>("translationProvider");
                if (auto shot=qEnvironmentVariable("MIRRORS_TRANSLATE_SHOT"); !shot.isEmpty()) d->grab().save(shot+(h.settings["lang"].toInt()?"-en.png":".png"));
                from->setCurrentIndex(from->findData("ja"));
                engine->setCurrentIndex(engine->findData("deepl"));
                auto start=d->findChild<QPushButton *>("primary");
                start->click();
                if (bar->isVisible()) qFatal("Started without a key");
                d->findChild<QLineEdit *>("translationKey")->setText("fixture-only:fx");
                QTimer::singleShot(10,d,[]{
                    auto box=qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                    if (box) for(auto b:box->buttons()) if(box->buttonRole(b)==QMessageBox::AcceptRole) b->click();
                });
                start->click();
            }
            if (bar->isVisible() && bar->maximum()==0 && label->text()=="Fixture 2/3")
                sawProgress=true;
            auto launch=d->findChild<QPushButton *>("launchCopy");
            if (launch->isVisible()) {
                if (!sawProgress || bar->value()!=100 || !h.jobs.isEmpty() || h.games.size()!=1)
                    qFatal("Progress or premature launch");
                finished=true;
                if (decline) d->reject();
                else launch->click();
            }
        });
        monitor.start(15);
        QTimer::singleShot(35,&h,[]{
            auto menu=qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu) qFatal("Card context");
            auto rootMenu=menu;
            for (auto part:{t("Oyunu çevir","Translate game")}) {
                if (!menu) qFatal("Missing submenu");
                QAction *match=nullptr;
                for (auto action:menu->actions()) if (action->text()==part) match=action;
                if (!match) qFatal("Missing translation command");
                if (match->menu()) menu=match->menu();
                else match->trigger();
            }
            rootMenu->close();
        });
        h.context(original.box,"legacy");
        monitor.stop();
        if (!finished) qFatal("Translation did not finish");
        if (decline) {
            if (!h.jobs.isEmpty() || h.games.size()!=2 || h.boxes.size()!=1) qFatal("Copy kept without launch");
            h.close();
            return;
        }
        if (h.jobs.size()!=1 || h.games.size()!=2 || h.games["legacy"].file!=original.file ||
            h.games["legacy"].box!=original.box) qFatal("Translated launch");
        auto copy=h.games.value(h.jobs.firstKey());
        if (h.boxes.size()!=1 || copy.box!=original.box || h.boxes[original.box].name!="Old" || !inside(copy.file,root+"/games")) qFatal("Translated prefix");
        QFile modified(copy.file);
        if (!modified.open(QIODevice::Append)) qFatal("Fixture");
        modified.write("tampered");
        modified.close();
        auto dir=QFileInfo(copy.file).absolutePath();
        J report{{"output",dir},{"source",QFileInfo(original.file).absolutePath()},
                 {"pair","ja_tr"},{"exe",QFileInfo(copy.file).fileName()}};
        if (h.verifiedCopy(report,original.file,dir,"ja_tr")) qFatal("Modified EXE");
        QTimer::singleShot(600,&h,[&h]{if(!h.jobs.isEmpty()) qFatal("Translated worker"); h.close();});
        return;
    }
    if (qEnvironmentVariableIsSet("MIRRORS_HANG")) {
        Str other;
        for (auto g : h.games) if (g.file.endsWith("/Other.exe")) other=g.id;
        auto second = h.games.value(other).box;
        h.launch("legacy");
        h.launch(other);
        QTimer::singleShot(300, &h, [&h]{
            auto d = QApplication::activeModalWidget();
            d->findChild<QTabWidget *>()->setCurrentIndex(1);
            QTimer::singleShot(400,d,[d,&h]{
                auto install=d->findChild<QPushButton *>("installRunner");
                if(!install->isEnabled()) qFatal("Catalog not ready");
                install->click();
                QTimer::singleShot(350,d,[d,&h]{
                    if (!h.installer || h.jobs.size()!=2) qFatal("Expected two games plus worker");
                    d->findChild<QPushButton *>("cancelOperation")->click();
                    h.stop("old");
                });
            });
            QTimer::singleShot(5800,d,[d]{d->close();});
        });
        h.settingsPanel();
        if (h.installer || !h.workers.isEmpty() || h.jobs.size()!=1 || !h.jobs.contains(other))
            qFatal("Worker or game shutdown not scoped");
        h.stop(second);
        fprintf(stderr,"PASS stuck download cancellation, timed stop and unrelated game survival\n");
        QTimer::singleShot(1600,&h,[&h]{
            if (!h.jobs.isEmpty()) qFatal("Second game still running");
            auto worker = h.worker(10000);
            worker->start("/usr/bin/python3",{"-I",root+"/bin/worker.py","install"});
            QTimer::singleShot(200,&h,&QWidget::close);
        });
        return;
    }
    auto legacy = h.games.value("legacy");
    if (legacy.seconds != 123 || !legacy.launchOptions.isEmpty() || !h.profiles.isEmpty())
        qFatal("Legacy data");
    auto path = root + "/samples/Other.exe";
    auto other = h.add(path, {}, false);
    h.games[other].name = "İzmir.  Oyun-1, ’Test’";
    h.search->setText("IZMIR oyun  1.test");
    if (h.shown.size()!=1 || h.shown.first()!=h.games[other].box ||
        searchKey("Èté") != searchKey("Été")) qFatal("Unicode search");
    h.search->clear();
    auto form = [&](bool create) {
        QTimer::singleShot(30, &h, [&, create] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto menu = d->findChild<QComboBox *>("templates");
            if (create) {
                if (menu->count() != 5)
                    qFatal("Built-ins");
                menu->setCurrentIndex(3);
            } else {
                if (menu->count() != 6)
                    qFatal("Missing saved profile");
                menu->setCurrentIndex(5);
            }
            if (!d->findChild<QCheckBox *>("wined3d")->isChecked())
                qFatal("Apply");
            if (create) {
                d->findChild<QLineEdit *>("profileName")->setText("My profile");
                d->findChild<QLineEdit *>("cwd")->setText(root + "/test dir");
                d->findChild<QLineEdit *>("launchLine")->setText(
                    "GAME_TEST=one='two three' DXVK_HUD=fps %command% -a \"Player One\" '$HOME' '$(touch BAD)' '; touch BAD' '%command%'");
                d->findChild<QCheckBox *>("noFsync")->setChecked(true);
            }
            d->findChild<QPushButton *>("primary")->click();
        });
        h.launchEditor(create ? other : "legacy");
    };
    form(true);
    form(false);
    auto opts = h.games["legacy"].launchOptions;
    if (opts.isEmpty() || opts != h.games[other].launchOptions ||
        opts != h.profiles["My profile"].toObject())
        qFatal("Snapshots");
    QTimer::singleShot(30, &h, [&] {
        auto d = QApplication::activeModalWidget();
        d->findChild<QLineEdit *>()->setText("New prefix");
        d->findChild<QComboBox *>("templates")->setCurrentIndex(4);
        d->findChild<QPushButton *>("primary")->click();
    });
    h.newBox();
    auto third = h.add(root + "/samples/Third.exe", h.selected, false);
    if (h.effectiveOptions(h.games[third]) != opts)
        qFatal("Prefix seed");
    auto file = h.games[third].file;
    if (!h.moveGame(third, legacy.box) || !h.effectiveOptions(h.games[third]).isEmpty() ||
        h.games[third].file != file || !QFileInfo::exists(file)) qFatal("Move");
    QTimer::singleShot(30, &h, [&] {
        auto d = QApplication::activeModalWidget();
        QTimer::singleShot(20, &h, [&] {
            auto options = QApplication::activeModalWidget();
            options->findChild<QLineEdit *>("launchLine")->setText("GAME_TEST=prefix %command% '-prefix test'");
            options->findChild<QPushButton *>("primary")->click();
        });
        d->findChild<QPushButton *>("prefixLaunch")->click();
        d->findChild<QPushButton *>("primary")->click();
    });
    h.editBox(legacy.box);
    if (h.effectiveOptions(h.games[third])["args"] != "-prefix test" ||
        h.effectiveOptions(h.games["legacy"]) != opts) qFatal("Prefix precedence");
    Hub::LaunchPlan plan;
    for (auto bad : {"WINEPREFIX=/bad", "PROTONPATH=/bad", "LD_PRELOAD=/bad", "GAME_X",
                     "GAME_X=1\nGAME_X=2", "BASH_ENV=file", "PATH=/bad", "HOME=/bad"})
        if (h.makePlan(J{{"env", bad}}, plan).isEmpty())
            qFatal("Reserved environment");
    for (auto dir : {"relative", "/no/such/mirrors-test-directory"})
        if (h.makePlan(J{{"cwd", dir}}, plan).isEmpty())
            qFatal("Bad cwd");
    J parsed;
    for (auto bad : {"a; b", "a | b", "$(id)", "`id`", "'open", "%command% %command%", "gamemoderun -x", "A=1 mangohud"})
        if (Hub::readLine(bad, parsed).isEmpty()) qFatal("Unsafe line %s", bad);
    if (!Hub::readLine("env WINEDLLOVERRIDES=\"d3d11=n,b\" A=1 A=$HOME/x gamescope -W 1280 -- %command% ~/y a\\ b '' -w", parsed).isEmpty() ||
        parsed["env"] != "WINEDLLOVERRIDES=d3d11=n,b\nA=" + QDir::homePath() + "/x" ||
        parsed["wrap"] != "gamescope\n-W\n1280\n--" || parsed["args"] != QDir::homePath() + "/y\na b\n-w" ||
        !h.makePlan(parsed, plan).isEmpty() || plan.vars["WINEDLLOVERRIDES"] != "winemenubuilder.exe=d;d3d11=n,b" ||
        plan.wrappers != QStringList{h.toolPath("gamescope"), "-W", "1280", "--"}) qFatal("Steam line");
    J again;
    if (!Hub::readLine(Hub::writeLine(parsed), again).isEmpty() || again != parsed) qFatal("Line round trip");
    if (!Hub::readLine("-windowed -w 1280", parsed).isEmpty() || parsed["args"] != "-windowed\n-w\n1280") qFatal("Plain arguments");
    if (h.makePlan(J{{"wrap", "no-such-tool"}}, plan).isEmpty()) qFatal("Missing typed tool");
    // An untouched form keeps following its prefix. A cleared one is an override.
    auto keep = h.games[third].launchOptions;
    for (bool clear : {false, true}) {
        QTimer::singleShot(30, &h, [clear] {
            auto d = QApplication::activeModalWidget();
            if (clear) d->findChild<QLineEdit *>("launchLine")->clear();
            d->findChild<QPushButton *>("primary")->click();
        });
        h.launchEditor(third);
        if (clear ? !Hub::compact(h.effectiveOptions(h.games[third])).isEmpty() : !h.games[third].launchOptions.isEmpty())
            qFatal("Inheritance");
    }
    h.games[third].launchOptions = keep;
    if (h.makePlan(J{{"gamemoderun", true}}, plan).isEmpty())
        qFatal("Missing wrapper");
    if (!h.makePlan(J{{"gamescope", true}, {"mangohud", true}}, plan).isEmpty() ||
        plan.wrappers != QStringList{h.toolPath("gamescope"), "--", h.toolPath("mangohud")})
        qFatal("Wrapper order");
    try {
        Hub::readOptions(J{{"args", 123}});
        qFatal("Malformed settings");
    } catch (const std::runtime_error &) {
    }
    h.close();
    return;
}
