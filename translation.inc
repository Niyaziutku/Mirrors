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
        canonical(folder)==folder && canonical(manifest)==manifest && !patchVersion().isEmpty()?key:Str();
}
void undoTranslation(Str id) {
    auto game=games.value(id);
    auto key=undoKey(game.file);
    if (key.isEmpty() || busy(game.box) || closing || !workers.isEmpty()) return;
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
    proc->start(diyalogDir()+"/runtime/bin/python3.13",{"-IBS",translationEntry(),"--undo",key});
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
        title.remove(QRegularExpression(" · (TR|EN|JA|RU)$"));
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
    if(!QRegularExpression("^(en|ja|ru|tr)_(en|ja|ru|tr)$").match(pair).hasMatch()) return;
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
    bool enhanced=!patchVersion().isEmpty() && formatsReady();
    auto base=root+"/games";
    if (canonical(base)!=base || canonical(source)!=source || !QFileInfo(source).isFile() ||
        inside(base,QFileInfo(source).absolutePath()) || QFileInfo(source).absolutePath()==base) {
        error(t("Ayrı bir oyun klasörü gerekli.","A dedicated game directory is required."));
        return;
    }
    QDialog d(this);
    d.setMinimumWidth(520);
    d.setWindowTitle(t("Diyalog ile çevir","Translate with Diyalog"));
    auto l=vbox(&d);
    auto noteText=label(QFileInfo(source).completeBaseName(),"muted");
    noteText->setTextFormat(Qt::PlainText);
    noteText->setObjectName("translationStatus");
    noteText->setWordWrap(true);
    l->addWidget(noteText);
    auto from=new QComboBox;
    auto to=new QComboBox;
    from->setObjectName("sourceLanguage");
    to->setObjectName("targetLanguage");
    for (auto box:{from,to}) {
        box->addItem("English","en");
        box->addItem("Türkçe","tr");
        box->addItem("Русский","ru");
        box->addItem("日本語","ja");
    }
    to->setCurrentIndex(uiLanguage==2 ? 3 : uiLanguage==3 ? 2 : 1);
    auto mode=new QComboBox;
    mode->addItem(t("Hızlı","Fast"),"fast");
    mode->addItem(t("Kalite","Quality"),"quality");
    mode->setAccessibleName(t("Çeviri kalitesi","Translation quality"));
    auto lang=line();
    lang->addWidget(label(t("Kaynak","From")));
    lang->addWidget(from);
    lang->addWidget(label(t("Hedef","To")));
    lang->addWidget(to);
    lang->addWidget(mode);
    l->addLayout(lang);
    const bool supported = enhanced && QVersionNumber::fromString(patchVersion())>=QVersionNumber(1,3,0);
    auto provider=new QComboBox;
    provider->setObjectName("translationProvider");
    provider->addItem(t("Diyalog · Çevrimdışı","Diyalog · Offline"),"offline");
    provider->addItem("Google Cloud Translation","google");
    provider->addItem("DeepL API Free","deepl-free");
    provider->addItem("DeepL API Pro","deepl-pro");
    provider->addItem("Crow · Mozhi · Google","crow-google");
    provider->addItem("Crow · Mozhi · DeepL","crow-deepl");
    provider->addItem("Crow · Mozhi · Bing","crow-bing");
    provider->setVisible(supported);
    auto serviceRow=line();
    serviceRow->addWidget(provider,1);
    auto listBtn=button(t("Oyun sözlüğü","Game phrase list"),[&]{
        editPhrases(source,from->currentData().toString()+"_"+to->currentData().toString(),&d);
    });
    listBtn->setObjectName("phraseList");
    serviceRow->addWidget(listBtn);
    l->addLayout(serviceRow);
    const bool hasList=supported && QVersionNumber::fromString(patchVersion())>=QVersionNumber(1,4,0);
    auto online=new QWidget;
    auto opts=vbox(online);
    opts->setContentsMargins(0,0,0,0);
    auto apiKey=new QLineEdit;
    apiKey->setObjectName("translationKey");
    apiKey->setEchoMode(QLineEdit::Password);
    apiKey->setMaxLength(256);
    apiKey->setPlaceholderText(t("API anahtarı · Kaydedilmez","API key · Never saved"));
    opts->addWidget(apiKey);
    auto limit=new QSpinBox;
    limit->setRange(1,10000000);
    limit->setValue(25000);
    limit->setStyleSheet("QSpinBox { background:#222831; color:#f3f6fa; }");
    auto budget=line();
    budget->addWidget(label(t("Bu çalıştırmada en fazla karakter","Character limit per run")));
    budget->addWidget(limit);
    opts->addLayout(budget);
    auto consent=new QCheckBox(t("Metinler seçilen hizmete gönderilsin. Ücret doğabilir.",
                                  "Send text to the selected service. Charges may apply."));
    consent->setObjectName("allowNetwork");
    opts->addWidget(consent);
    auto help=button(t("Kurulum ve erişim","Setup and access"),[=]{
        auto name=provider->currentData().toString();
        QDesktopServices::openUrl(QUrl(name=="google"?"https://cloud.google.com/translate/docs/setup":
            name.startsWith("deepl")?"https://developers.deepl.com/docs/getting-started/auth":
            "https://apps.kde.org/crowtranslate/"));
    },"bare");
    opts->addWidget(help);
    l->addWidget(online);
    auto refreshProvider=[=]{
        auto name=provider->currentData().toString();
        bool remote=name!="offline", crow=name.startsWith("crow-");
        apiKey->clear();
        consent->setChecked(false);
        apiKey->setVisible(!crow);
        mode->setVisible(!remote);
        listBtn->setVisible(hasList && !remote);
        online->setVisible(remote);
        if(crow && !QFileInfo("/usr/bin/crow").isExecutable())
            noteText->setText(t("Crow Translate kurulu değil.","Crow Translate is not installed."));
        else noteText->setText(QFileInfo(source).completeBaseName());
    };
    connect(provider,&QComboBox::currentIndexChanged,&d,refreshProvider);
    refreshProvider();
    J result;
    auto dest=base+"/translation-"+uid();

    auto start=button(t("Kopyayı çevir","Translate copy"),[]{},"primary");
    auto discard=button(t("İlerlemeyi sil","Discard progress"),[]{},"danger");
    discard->setObjectName("discardProgress");
    QFile saved(job+"/job.json");
    bool resume=enhanced && canonical(job)==job && canonical(saved.fileName())==saved.fileName()
        && saved.open(QIODevice::ReadOnly);
    if (resume) {
        auto data=QJsonDocument::fromJson(saved.read(512)).object();
        auto selectedProvider=data["provider"].toString("offline");
        provider->setCurrentIndex(provider->findData(selectedProvider));
        auto pair=data["pair"].toString().split('_');
        from->setCurrentIndex(from->findData(pair.value(0)));
        to->setCurrentIndex(to->findData(pair.value(1)));
        mode->setCurrentIndex(mode->findData(data["mode"].toString()));
        for(auto box:{from,to,mode,provider}) box->setEnabled(false);
        start->setText(t("Devam et","Resume"));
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
        start->setText(t("Kopyayı çevir","Translate copy"));
        for(auto box:{from,to,mode,provider}) box->setEnabled(true);
        provider->setCurrentIndex(0);
        from->setCurrentIndex(0);to->setCurrentIndex(1);mode->setCurrentIndex(0);
    });
    auto progress=new QProgressBar;
    progress->setObjectName("translationProgress");
    progress->setRange(0,0);
    progress->hide();
    l->addWidget(progress);
    l->addWidget(start);
    l->addWidget(discard);
    auto play=button(t("Kopyayı oyna","Play copy"),[] {});
    play->setObjectName("launchCopy");
    play->setAutoDefault(false);
    play->hide();
    l->addWidget(play);
    auto close=button(t("Kapat","Close"),[&]{d.reject();});
    l->addWidget(close);
    connect(play,&QPushButton::clicked,&d,[&]{if (!result.isEmpty()) d.accept();});
    connect(start,&QPushButton::clicked,&d,[&]{
        if (!translationReady() || from->currentData().toString()==to->currentData().toString() ||
            !games.contains(id) || busy(games[id].box) || games[id].file!=source || QFileInfo::exists(dest)) {
            noteText->setText(t("Eklentiyi, oyunu ve dil çiftini kontrol et.","Check plugin, game and languages."));
            return;
        }
        auto name=provider->currentData().toString();
        bool remote=name!="offline";
        bool crow=name.startsWith("crow-");
        if (provider->currentIndex()<0 || from->currentIndex()<0 || to->currentIndex()<0 || mode->currentIndex()<0 ||
            (remote && (!supported || !consent->isChecked() ||
            (crow?!QFileInfo("/usr/bin/crow").isExecutable():apiKey->text().trimmed().size()<8)))) {
            noteText->setText(t("Hizmeti, erişimi ve onay kutusunu kontrol et.","Check provider, access and consent."));
            return;
        }
        auto pair=from->currentData().toString()+"_"+to->currentData().toString();
        start->hide();
        listBtn->setEnabled(false);
        discard->hide();
        progress->show();
        close->setText(enhanced?t("Duraklat ve kapat","Pause and close"):t("İptal et","Cancel"));
        for(auto box:{from,to,mode,provider}) box->setEnabled(false);
        noteText->setText(t("Kopya çevriliyor…","Translating a copy…"));
        auto stage=QSharedPointer<QTemporaryDir>::create(base+"/.work-XXXXXX");
        if (!stage->isValid()) {
            progress->hide();
            noteText->setText(t("Yetersiz disk alanı.","Insufficient disk space."));
            close->setText(t("Kapat","Close"));
            return;
        }
        auto proc=worker(86400000);
        proc->setProperty("translating",source);
        if(remote) {
            online->setEnabled(false);
            connect(proc,&QProcess::started,&d,[=]{
                J options{{"provider",name},{"limit",limit->value()},{"consent",true},
                          {"key",crow?Str():apiKey->text().trimmed()}};
                proc->write(QJsonDocument(options).toJson(QJsonDocument::Compact)+"\n");
                proc->closeWriteChannel();
                apiKey->clear();
            });
        }
        // Keep staging alive through cancellation and clean only this job's private directory.
        connect(proc,&QObject::destroyed,this,[stage]{});
        auto processEnv=QProcessEnvironment::systemEnvironment();
        processEnv.insert("MIRRORS_STAGE",stage->path());
        proc->setProcessEnvironment(processEnv);
        proc->setStandardErrorFile(QProcess::nullDevice());
        auto read=[proc,noteText]{
            while(proc->canReadLine()) {
                auto msg=QJsonDocument::fromJson(proc->readLine()).object();
                if (msg["version"]!=1 || msg["event"]=="error" || proc->property("report").isValid()) {
                    proc->setProperty("failed",true);
                    if (msg["event"]=="error") proc->setProperty("reason",msg["message"].toString().simplified().left(320));
                } else if (msg["event"]=="progress") {
                    auto text=msg["message"].toString().simplified().left(280);
                    if (!text.isEmpty()) noteText->setText(text);
                } else if (msg["event"]=="done") {
                    proc->setProperty("report",msg["report"].toObject());
                }
            }
        };
        connect(proc,&QProcess::readyReadStandardOutput,&d,read);
        connect(&d,&QDialog::finished,proc,[this,proc]{cancelWorker(proc);});
        connect(proc,&QProcess::errorOccurred,&d,[=](auto reason){
            if(reason!=QProcess::FailedToStart) return;
            progress->hide();
            close->setText(t("Kapat","Close"));
            noteText->setText(t("Diyalog açılamadı.","Cannot start Diyalog."));
        });
        connect(proc,&QProcess::finished,&d,[&,proc,read,pair](int rc,QProcess::ExitStatus status){
            read();
            progress->hide();
            close->setText(t("Kapat","Close"));
            if (rc || proc->property("failed").toBool() || status!=QProcess::NormalExit || proc->property("cancelled").toBool() ||
                !verifiedCopy(proc->property("report").toJsonObject(),source,dest,pair)) {
                auto reason=proc->property("reason").toString();
                if (reason=="provider:limit")
                    reason=t("Karakter sınırına ulaşıldı. Devam et ile sürdürebilirsin.","Character limit reached. Use Resume to continue.");
                else if (reason=="provider:key" || reason=="provider:quota")
                    reason=t("API anahtarını ve kotanı kontrol et.","Check API key and quota.");
                else if (reason=="provider:crow")
                    reason=t("Crow ve Mozhi ayarlarını kontrol et.","Check Crow and Mozhi settings.");
                else if (reason.startsWith("provider:"))
                    reason=t("Çeviri durdu. Hizmeti ve oyun dosyalarını kontrol et.","Translation stopped. Check the service and game files.");
                if (reason.contains("No editable"))
                    reason=reason.section(" • ",0,0)+" · "+t("Çevrilebilir metin bulunamadı.","No editable text found.");
                noteText->setText(!reason.isEmpty()?reason:t("Kopya doğrulanamadı.","Copy verification failed."));
                return;
            }
            result=proc->property("report").toJsonObject();
            noteText->setText(t("%1 değişti · %2 atlandı", "%1 changed · %2 skipped")
                              .arg(result["changed"].toInt()).arg(result["skipped"].toInt()));
            progress->setRange(0,100);
            progress->setValue(100);
            progress->show();
            play->show();
            close->setFocus();
        });
        auto entry=translationEntry();
        proc->setWorkingDirectory(diyalogDir());
        proc->start(diyalogDir()+"/runtime/bin/python3.13",{"-IBS",entry,"--cli-v1","--input",source,"--source",from->currentData().toString(),
                    "--target",to->currentData().toString(),"--mode",mode->currentData().toString(),"--output",dest,remote?"--online":"--offline"});
    });
    bool playNow=d.exec()==QDialog::Accepted;
    if (closing || !games.contains(id) || result.isEmpty() || (!playNow && !enhanced)) return;
    auto path=dest+"/"+QFileInfo(source).fileName();
    if (!verifiedCopy(result,source,dest,from->currentData().toString()+"_"+to->currentData().toString())) return;
    auto copy=add(path,games.value(id).box,false);
    if (!copy.isEmpty() && copy!=id) {
        games[copy].name=games.value(id).name+" · "+to->currentData().toString().toUpper();
        commit();
        if (playNow) launch(copy);
    }
}
