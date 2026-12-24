Str translationJob(Str source) const {
    return root+"/state/diyalog/pending/"+Str::fromLatin1(
        QCryptographicHash::hash(source.toUtf8(),QCryptographicHash::Sha256).toHex());
}
Str undoKey(Str file) const {
    auto folder=QFileInfo(file).absolutePath();
    auto key=QFileInfo(folder).fileName();
    static const QRegularExpression valid("^translation-[a-f0-9]{14}$");
    auto manifest=root+"/state/diyalog/undo/"+key+"/manifest.json";
    return valid.match(key).hasMatch() && folder==root+"/games/"+key &&
        canonical(folder)==folder && canonical(manifest)==manifest?key:Str();
}
void undoTranslation(Str id) {
    auto game=games.value(id);
    auto key=undoKey(game.file);
    if (key.isEmpty() || busy(game.box) || closing || !workers.isEmpty()) return;
    if (diyalogVersion().isEmpty()) {
        error(t("Önce Eklentiler bölümünden Diyalog’u kur.","Install Diyalog under Plugins first."));
        return;
    }
    auto action=t("Çeviriyi geri al","Undo translation");
    if (!confirm(action,t("Yalnızca çevrilen kopyanın dosyaları geri yüklenecek.",
                          "Restore the translated copy’s original files?"),action)) return;
    if (busy(game.box) || undoKey(games.value(id).file)!=key) return;
    auto proc=worker(900000);
    QProgressDialog dialog(action,{},0,0,this);
    dialog.setCancelButton(nullptr);
    dialog.setWindowModality(Qt::ApplicationModal);
    dialog.setWindowFlag(Qt::WindowCloseButtonHint,false);
    dialog.setMinimumDuration(0);
    QEventLoop loop;
    bool restored=false;
    connect(proc,&QProcess::finished,&loop,[&](int code,QProcess::ExitStatus status) {
        restored=!code && status==QProcess::NormalExit;
        loop.quit();
    });
    connect(proc,&QProcess::errorOccurred,&loop,[&](auto error){
        if(error==QProcess::FailedToStart) loop.quit();
    });
    proc->start(diyalogDir()+"/runtime/bin/python3.13",{"-IBS",diyalogDir()+"/main.pyc","--undo",key});
    dialog.show();
    loop.exec();
    dialog.hide();
    if (closing) return;
    if (!restored) {
        error(t("Geri alınamadı. Değiştirilmiş dosyaları ve yedeği kontrol et.",
                "Could not restore. Check modified files and the backup."));
        return;
    }
    if (games.contains(id) && games[id].file==game.file) {
        auto title=game.name;
        title.remove(QRegularExpression(" · (TR|EN|DE|FR|ES|IT|PT|NL|PL|RU|UK|JA|KO|ZH)$"));
        games[id].name=title+t(" · Kopya"," · Copy");
        if (boxes[game.box].name==game.name && std::count_if(games.cbegin(),games.cend(),[&](const auto &g){ return g.box==game.box; })==1) boxes[game.box].name=games[id].name;
        commit();
    }
    note(t("Çeviri geri alındı.","Translation undone."));
}
static bool verifiedCopy(const J &report,Str source,Str dest,Str pair) {
    auto name=QFileInfo(source).fileName();
    auto target=dest+"/"+name;
    if (report["output"]!=dest || report["pair"]!=pair || report["exe"]!=name ||
        report["source"]!=QFileInfo(source).absolutePath() || canonical(dest)!=dest ||
        canonical(target)!=target || canonical(source)!=source) return false;
    struct stat st{};
    if (::lstat(target.toUtf8().constData(),&st)!=0 || !S_ISREG(st.st_mode) || st.st_nlink!=1) return false;
    QFile a(source), b(target);
    if (!a.open(QIODevice::ReadOnly) || !b.open(QIODevice::ReadOnly) || a.size()!=b.size()) return false;
    while (!a.atEnd()) {
        auto data=a.read(256*1024);
        if (data.isEmpty() || data!=b.read(data.size())) return false;
    }
    return b.atEnd();
}
void editPhrases(const Str &source,const Str &pair,QWidget *parent) {
    if(!QRegularExpression("^[a-z]{2}_[a-z]{2}$").match(pair).hasMatch()) return;
    auto dir=root+"/state/diyalog/phrases";
    auto path=dir+"/"+QFileInfo(translationJob(source)).fileName()+"-"+pair+".txt";
    auto failure=[this]{error(t("Sözlük dosyası açılamadı.","Cannot open phrase list."));};
    if(canonical(root+"/state")!=root+"/state" || QFileInfo(root+"/state/diyalog").isSymLink() ||
       !QDir().mkpath(dir) || canonical(dir)!=dir || QFileInfo(path).isSymLink()) {
        failure();
        return;
    }
    QDialog editor(parent);
    editor.setWindowTitle(t("Oyun sözlüğü","Game phrase list")+" · "+pair);
    auto layout=vbox(&editor);
    layout->addWidget(label(t("Her satıra tam bir karşılık yaz.","One exact match per line."),"muted"));
    auto text=new QPlainTextEdit;
    text->setObjectName("phrases");
    text->setMinimumSize(420,190);
    text->setPlaceholderText("New Game = Yeni oyun\nWelcome back! = Tekrar hoş geldin!");
    QFile input(path);
    if (input.exists()) {
        if (!QFileInfo(path).isFile() || !input.open(QIODevice::ReadOnly) || input.size()>65536) {
            failure();
            return;
        }
        text->setPlainText(Str::fromUtf8(input.readAll()));
        input.close();
    }
    layout->addWidget(text);
    auto savePhrases=button(t("Kaydet","Save"),[&]{
        const auto content=text->toPlainText();
        const auto bytes=content.toUtf8();
        if(bytes.size()>65536) {
            error(t("Sözlük sınırı 64 KiB.","Phrase list limit is 64 KiB."));
            return;
        }
        QSet<Str> found;
        int n=0;
        for(const auto &row:content.split('\n')) {
            ++n;
            if(row.trimmed().isEmpty()) continue;
            const auto pos=row.indexOf('=');
            const auto key=row.left(pos).trimmed();
            static const QRegularExpression special(R"([\x00-\x1f\x7f{}<>\[\]\\%$])");
            if(pos<1 || key.isEmpty() || row.mid(pos+1).trimmed().isEmpty() ||
               found.contains(key) || special.match(row).hasMatch()) {
                error(t("Satır %1 geçersiz veya yinelenmiş.","Invalid or duplicate line %1.").arg(n));
                return;
            }
            found.insert(key);
        }
        QSaveFile output(path);
        if (canonical(dir)!=dir || QFileInfo(path).isSymLink() || !output.open(QIODevice::WriteOnly) ||
            !output.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner) ||
            output.write(bytes)!=bytes.size() || !output.commit()) { failure(); return; }
        editor.accept();
    },"primary");
    layout->addWidget(savePhrases);
    editor.exec();
}
void translateGame(Str id) {
    if (!games.contains(id) || busy(games[id].box)) return;
    auto source=games[id].file;
    for(auto proc:workers)
        if (proc->property("translating").toString()==source) return;
    auto job=translationJob(source);
    auto base=root+"/games";
    if (canonical(base)!=base || canonical(source)!=source || !QFileInfo(source).isFile() ||
        inside(base,QFileInfo(source).absolutePath()) || QFileInfo(source).absolutePath()==base) {
        error(t("Ayrı bir oyun klasörü gerekli.","A dedicated game directory is required."));
        return;
    }
    QDialog d(this);
    d.setMinimumWidth(500);
    d.setWindowTitle(t("Oyunu çevir","Translate game"));
    auto l=vbox(&d,24);
    auto name=label(games[id].name,"h2");
    name->setWordWrap(true);
    l->addWidget(name);

    auto from=new QComboBox;
    auto to=new QComboBox;
    from->setObjectName("sourceLanguage");
    to->setObjectName("targetLanguage");
    from->setAccessibleName(t("Oyunun dili","Game language"));
    to->setAccessibleName(t("Çevrilecek dil","Translate to"));
    static const QList<QPair<Str,Str>> languages={{"English","en"},{"Türkçe","tr"},{"Deutsch","de"},{"Français","fr"},
        {"Español","es"},{"Italiano","it"},{"Português","pt"},{"Nederlands","nl"},{"Polski","pl"},{"Русский","ru"},
        {"Українська","uk"},{"日本語","ja"},{"한국어","ko"},{"中文","zh"}};
    for (auto box:{from,to}) for (const auto &[title,code]:languages) box->addItem(title,code);
    auto choose=[](QComboBox *box,Str value,Str fallback){
        auto i=box->findData(value);
        box->setCurrentIndex(i<0?box->findData(fallback):i);
    };
    auto last=settings["translation"].toObject();
    choose(from,last["from"].toString(),"en");
    choose(to,last["to"].toString(),uiLanguage==2?"ja":uiLanguage==3?"ru":uiLanguage==1?"en":"tr");
    if (from->currentIndex()==to->currentIndex()) choose(to,"tr","tr");
    auto lang=line();
    lang->addWidget(from,1);
    lang->addWidget(label("→","muted"));
    lang->addWidget(to,1);
    l->addLayout(lang);

    auto engineRow=line();
    engineRow->addWidget(label(t("Motor","Engine")));
    auto engine=new QComboBox;
    engine->setObjectName("translationProvider");
    engine->addItem(t("Bing · Önerilen","Bing · Recommended"),"bing");
    engine->addItem("Google","google");
    engine->addItem("Yandex","yandex");
    engine->addItem("Reverso","reverso");
    engine->addItem(t("DeepL · Kendi anahtarın","DeepL · Your own key"),"deepl");
    choose(engine,last["engine"].toString(),"bing");
    engineRow->addWidget(engine,1);
    l->addLayout(engineRow);
    auto deepl=new QWidget;
    auto keyRow=new QHBoxLayout(deepl);
    keyRow->setContentsMargins(0,0,0,0);
    auto apiKey=new QLineEdit;
    apiKey->setObjectName("translationKey");
    apiKey->setEchoMode(QLineEdit::Password);
    apiKey->setMaxLength(256);
    apiKey->setPlaceholderText(t("API anahtarı · Kaydedilmez","API key · Never saved"));
    keyRow->addWidget(apiKey,1);
    keyRow->addWidget(button(t("Anahtar al","Get a key"),[]{
        QDesktopServices::openUrl(QUrl("https://www.deepl.com/pro-api"));
    },"bare"));
    l->addWidget(deepl);
    auto showKey=[=]{ deepl->setVisible(engine->currentData()=="deepl"); };
    connect(engine,&QComboBox::currentIndexChanged,&d,showKey);
    showKey();

    auto noteText=label("","muted");
    noteText->setObjectName("translationStatus");
    noteText->setWordWrap(true);
    noteText->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l->addWidget(noteText);
    auto progress=new QProgressBar;
    progress->setObjectName("translationProgress");
    progress->hide();
    l->addWidget(progress);
    noteText->setText(diyalogVersion().isEmpty() || !crowReady()
        ? t("İlk çeviride Diyalog ve Crow Translate otomatik kurulur.","Diyalog and Crow Translate are installed on first use.")
        : t("Oyunun bir kopyası çevrilir. Asıl dosyalar değişmez.","Translates a copy. The original files stay unchanged."));

    J result;
    bool running=false;
    auto dest=base+"/translation-"+uid();
    auto start=button(t("Çevir","Translate"),[]{},"primary");
    auto play=button(t("Oyna","Play"),[] {},"primary");
    play->setObjectName("launchCopy");
    play->hide();
    auto discard=button(t("Baştan başla","Start over"),[]{},"bare");
    discard->setObjectName("discardProgress");
    auto listBtn=button(t("Oyun sözlüğü","Game phrase list"),[&]{
        editPhrases(source,from->currentData().toString()+"_"+to->currentData().toString(),&d);
    },"bare");
    listBtn->setObjectName("phraseList");
    auto close=button(t("Kapat","Close"),[&]{d.reject();});
    auto actions=line();
    actions->addWidget(listBtn);
    actions->addWidget(discard);
    actions->addStretch();
    actions->addWidget(close);
    actions->addWidget(start);
    actions->addWidget(play);
    l->addLayout(actions);

    QFile saved(job+"/job.json");
    bool resume=canonical(job)==job && canonical(saved.fileName())==saved.fileName() && saved.open(QIODevice::ReadOnly);
    if (resume) {
        auto data=QJsonDocument::fromJson(saved.read(512)).object();
        auto pair=data["pair"].toString().split('_');
        resume=engine->findData(data["provider"].toString())>=0 && from->findData(pair.value(0))>=0 && to->findData(pair.value(1))>=0;
        if (resume) {
            choose(engine,data["provider"].toString(),"bing");
            choose(from,pair[0],"en");
            choose(to,pair[1],"tr");
            for(auto box:{from,to,engine}) box->setEnabled(false);
            start->setText(t("Devam et","Resume"));
            noteText->setText(t("Yarım kalan çeviri kaldığı yerden sürer.","Continues the unfinished translation."));
        }
        saved.close();
    }
    discard->setVisible(resume);
    connect(discard,&QPushButton::clicked,&d,[&]{
        if(!confirm(discard->text(),t("Kaydedilen çeviri ilerlemesi silinsin mi?",
                    "Discard saved translation progress?"),discard->text())) return;
        if(canonical(job)!=job || !QDir(job).removeRecursively()) {
            error(t("İlerleme silinemedi.","Could not discard progress."));
            return;
        }
        discard->hide();
        start->setText(t("Çevir","Translate"));
        for(auto box:{from,to,engine}) box->setEnabled(true);
    });
    connect(play,&QPushButton::clicked,&d,[&]{if (!result.isEmpty()) d.accept();});

    auto working=[&](bool on){
        running=on;
        for(auto box:{from,to,engine}) box->setEnabled(!on);
        for(auto b:{listBtn,start}) b->setVisible(!on);
        discard->hide();
        deepl->setEnabled(!on);
        close->setText(on?t("Duraklat","Pause"):t("Kapat","Close"));
    };
    auto stopped=[&](Str reason){
        progress->hide();
        working(false);
        start->setText(QFileInfo::exists(job+"/job.json")?t("Devam et","Resume"):t("Tekrar dene","Try again"));
        noteText->setText(reason);
    };
    auto translate=[&]{
        if (!games.contains(id) || busy(games[id].box) || games[id].file!=source || QFileInfo::exists(dest) || diyalogVersion().isEmpty()) {
            stopped(t("Oyun açıkken çeviri başlatılamaz.","Close the game before translating."));
            return;
        }
        auto pair=from->currentData().toString()+"_"+to->currentData().toString();
        auto stage=QSharedPointer<QTemporaryDir>::create(base+"/.work-XXXXXX");
        if (!stage->isValid()) {
            stopped(t("Yetersiz disk alanı.","Insufficient disk space."));
            return;
        }
        progress->setRange(0,0);
        progress->show();
        noteText->setText(t("Kopya hazırlanıyor…","Preparing a copy…"));
        auto proc=worker(86400000);
        proc->setProperty("translating",source);
        J options{{"engine",engine->currentData().toString()},{"consent",true},
                  {"key",engine->currentData()=="deepl"?apiKey->text().trimmed():Str()}};
        connect(proc,&QProcess::started,&d,[=]{
            proc->write(QJsonDocument(options).toJson(QJsonDocument::Compact)+"\n");
            proc->closeWriteChannel();
        });
        // Keep staging alive through cancellation and clean only this job's private directory.
        connect(proc,&QObject::destroyed,this,[stage]{});
        auto processEnv=QProcessEnvironment::systemEnvironment();
        processEnv.insert("MIRRORS_STAGE",stage->path());
        proc->setProcessEnvironment(processEnv);
        proc->setStandardErrorFile(QProcess::nullDevice());
        auto read=[proc,noteText,progress]{
            while(proc->canReadLine()) {
                auto msg=QJsonDocument::fromJson(proc->readLine()).object();
                if (msg["version"]!=2 || msg["event"]=="error" || proc->property("report").isValid()) {
                    proc->setProperty("failed",true);
                    if (msg["event"]=="error") proc->setProperty("reason",msg["message"].toString().simplified().left(320));
                } else if (msg["event"]=="progress") {
                    auto text=msg["message"].toString().simplified().left(280);
                    static const QRegularExpression step("^(.+) • ([0-9]+)/([0-9]+) • ([0-9]+)$");
                    auto m=step.match(text);
                    if (text=="retry") noteText->setText(t("Çeviri hizmeti yanıt vermedi. Yeniden deneniyor…",
                                                           "The translation service did not answer. Retrying…"));
                    else if (m.hasMatch()) {
                        progress->setRange(0,m.captured(3).toInt());
                        progress->setValue(m.captured(2).toInt()-1);
                        noteText->setText(t("%1 · %2 metin çevrildi","%1 · %2 texts translated").arg(m.captured(1),m.captured(4)));
                    } else if (!text.isEmpty()) noteText->setText(text);
                } else if (msg["event"]=="done") {
                    proc->setProperty("report",msg["report"].toObject());
                }
            }
        };
        connect(proc,&QProcess::readyReadStandardOutput,&d,read);
        connect(&d,&QDialog::finished,proc,[this,proc]{cancelWorker(proc);});
        connect(proc,&QProcess::errorOccurred,&d,[&](auto reason){
            if(reason==QProcess::FailedToStart) stopped(t("Diyalog açılamadı.","Cannot start Diyalog."));
        });
        connect(proc,&QProcess::finished,&d,[&,proc,read,pair](int rc,QProcess::ExitStatus status){
            read();
            if (rc || proc->property("failed").toBool() || status!=QProcess::NormalExit || proc->property("cancelled").toBool() ||
                !verifiedCopy(proc->property("report").toJsonObject(),source,dest,pair)) {
                auto reason=proc->property("reason").toString();
                if (reason=="provider:key" || reason=="provider:quota")
                    reason=t("DeepL anahtarını ve kotanı kontrol et.","Check your DeepL key and quota.");
                else if (reason=="provider:crow")
                    reason=t("Crow Translate eksik.","Crow Translate is missing.");
                else if (reason.startsWith("provider:"))
                    reason=t("Çeviri hizmeti yanıt vermiyor. Biraz sonra devam et veya baştan başlayıp başka motor seç.",
                             "The translation service is not responding. Resume later, or start over with another engine.");
                else if (reason.contains("No editable"))
                    reason=reason.section(" • ",0,0)+" · "+t("Çevrilebilir metin bulunamadı.","No editable text found.");
                else if (reason.startsWith("job:")) reason.clear();
                stopped(!reason.isEmpty()?reason:t("Çeviri tamamlanamadı.","Translation could not be completed."));
                discard->setVisible(QFileInfo::exists(job+"/job.json"));
                if (discard->isVisible()) for(auto box:{from,to,engine}) box->setEnabled(false);
                return;
            }
            result=proc->property("report").toJsonObject();
            working(false);
            for(auto box:{from,to,engine}) box->setEnabled(false);
            start->hide();
            listBtn->hide();
            deepl->hide();
            noteText->setText(t("Hazır · %1 metin çevrildi, %2 atlandı", "Ready · %1 texts translated, %2 skipped")
                              .arg(result["changed"].toInt()).arg(result["skipped"].toInt()));
            progress->setRange(0,100);
            progress->setValue(100);
            progress->show();
            play->show();
            close->setFocus();
        });
        proc->setWorkingDirectory(diyalogDir());
        proc->start(diyalogDir()+"/runtime/bin/python3.13",{"-IBS",diyalogDir()+"/main.pyc","--translate","--input",source,
                    "--source",from->currentData().toString(),"--target",to->currentData().toString(),"--output",dest});
    };
    connect(start,&QPushButton::clicked,&d,[&]{
        if (running) return;
        if (from->currentIndex()==to->currentIndex()) {
            noteText->setText(t("İki farklı dil seç.","Choose two different languages."));
            return;
        }
        if (engine->currentData()=="deepl" && apiKey->text().trimmed().size()<8) {
            noteText->setText(t("DeepL için API anahtarını gir.","Enter your DeepL API key."));
            return;
        }
        if (!settings["translationConsent"].toBool()) {
            if (!confirm(t("İnternet üzerinden çeviri","Online translation"),
                t("Oyundaki metinler, seçtiğin çeviri hizmetine ve Crow’un kullandığı Mozhi sunucularına gönderilir. Oyun dosyaları gönderilmez.",
                  "Game text is sent to the selected translation service and the Mozhi servers used by Crow. Game files are not sent."),
                t("Kabul et ve çevir","Agree and translate"))) return;
            settings["translationConsent"]=true;
        }
        settings["translation"]=J{{"from",from->currentData().toString()},{"to",to->currentData().toString()},
                                  {"engine",engine->currentData().toString()}};
        commit();
        working(true);
        if (!diyalogVersion().isEmpty() && (crowReady() || engine->currentData()=="deepl")) { translate(); return; }
        setupDiyalog(&d,noteText,progress,false,[&](bool ok){
            if (ok) { translate(); return; }
            auto reason=noteText->text();
            stopped(reason);
        });
    });
    bool playNow=d.exec()==QDialog::Accepted;
    if (closing || !games.contains(id) || result.isEmpty()) return;
    auto path=dest+"/"+QFileInfo(source).fileName();
    if (!verifiedCopy(result,source,dest,from->currentData().toString()+"_"+to->currentData().toString())) return;
    auto copy=add(path,games.value(id).box,false);
    if (!copy.isEmpty() && copy!=id) {
        games[copy].name=games.value(id).name+" · "+to->currentData().toString().toUpper();
        commit();
        if (playNow) launch(copy);
    }
}
