// The user explicitly chooses a trusted Diyalog CLI v1 launcher. Keep it in memory only.
Str translationTool;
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
void translateGame(Str id) {
    if (!games.contains(id) || busy(games[id].box)) return;
    auto source=games[id].file;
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
    auto noteText=label(t("Yalnızca güvendiğin Diyalog başlatıcısını seç. Oyunun klasörü çevrimdışı olarak ayrı bir dizine kopyalanır. Yeterli boş alan ve yerel dil modeli gerekir.",
                       "Select a trusted Diyalog launcher. Translation creates a separate offline copy of the game folder. Check free space and local models."),"muted");
    noteText->setTextFormat(Qt::PlainText);
    noteText->setObjectName("translationStatus");
    noteText->setWordWrap(true);
    l->addWidget(noteText);
    auto tool=new QLineEdit(translationTool);
    tool->setReadOnly(true);
    auto row=line();
    row->addWidget(tool,1);
    auto choose=button(t("Diyalog seç","Select Diyalog"),[&]{
        auto file=QFileDialog::getOpenFileName(&d,"Diyalog CLI v1",{},"Diyalog (Baslat.sh)");
        if (QFileInfo(file).fileName()=="Baslat.sh" && QFileInfo(file).isExecutable() && canonical(file)==file)
            tool->setText(file);
    });
    row->addWidget(choose);
    l->addLayout(row);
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
    to->setCurrentIndex(1);
    auto mode=new QComboBox;
    mode->addItems({"fast","quality"});
    auto lang=line();
    lang->addWidget(label(t("Kaynak","From")));
    lang->addWidget(from);
    lang->addWidget(label(t("Hedef","To")));
    lang->addWidget(to);
    lang->addWidget(mode);
    l->addLayout(lang);
    J result;
    auto dest=base+"/translation-"+uid();
    auto location=label(QFileInfo(source).absolutePath()+"\n→ "+dest,"muted");
    location->setTextFormat(Qt::PlainText);
    location->setTextInteractionFlags(Qt::TextSelectableByMouse);
    location->setWordWrap(true);
    l->addWidget(location);
    auto start=button(t("Çevrimdışı çevir","Translate offline"),[]{},"primary");
    auto progress=new QProgressBar;
    progress->setObjectName("translationProgress");
    progress->setRange(0,0);
    progress->hide();
    l->addWidget(progress);
    l->addWidget(start);
    auto play=button(t("Çevrilmiş kopyayı yeni prefixte aç","Launch translated copy in a new prefix"),[] {});
    play->setObjectName("launchCopy");
    play->setAutoDefault(false);
    play->hide();
    l->addWidget(play);
    auto close=button(t("Kapat","Close"),[&]{d.reject();});
    l->addWidget(close);
    connect(play,&QPushButton::clicked,&d,[&]{if (!result.isEmpty()) d.accept();});
    connect(start,&QPushButton::clicked,&d,[&]{
        if (tool->text().isEmpty() || !QFileInfo(tool->text()).isExecutable() ||
            canonical(tool->text())!=tool->text() || from->currentData().toString()==to->currentData().toString() ||
            !games.contains(id) || busy(games[id].box) || games[id].file!=source || QFileInfo::exists(dest)) {
            noteText->setText(t("Başlatıcıyı, oyunu ve dil çiftini kontrol et.","Check launcher, game and languages."));
            return;
        }
        translationTool=tool->text();
        auto pair=from->currentData().toString()+"_"+to->currentData().toString();
        start->hide();
        choose->setEnabled(false);
        progress->show();
        close->setText(t("İptal et","Cancel"));
        for(auto box:{from,to,mode}) box->setEnabled(false);
        noteText->setText(t("Kopya çevriliyor…","Translating a copy…"));
        auto proc=worker(7200000);
        proc->setStandardErrorFile(QProcess::nullDevice());
        auto read=[proc,noteText]{
            while(proc->canReadLine()) {
                auto msg=QJsonDocument::fromJson(proc->readLine()).object();
                if (msg["version"]!=1 || msg["event"]=="error" || proc->property("report").isValid()) {
                    proc->setProperty("failed",true);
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
                noteText->setText(t("Kopya doğrulanamadı. Oyun desteğini ve Diyalog modellerini kontrol et.",
                                    "Copy verification failed. Check game support and Diyalog models."));
                return;
            }
            result=proc->property("report").toJsonObject();
            noteText->setText(t("Kopya hazır. Değişen satır sayısı %1. Atlanan satır sayısı %2.",
                                "Copy ready. Changed lines %1. Skipped lines %2.")
                              .arg(result["changed"].toInt()).arg(result["skipped"].toInt()));
            progress->setRange(0,100);
            progress->setValue(100);
            progress->show();
            play->show();
            close->setFocus();
        });
        proc->start(translationTool,{"--cli-v1","--input",source,"--source",from->currentData().toString(),
                    "--target",to->currentData().toString(),"--mode",mode->currentText(),"--output",dest,"--offline"});
    });
    if (d.exec()!=QDialog::Accepted || closing || !games.contains(id)) return;
    auto path=dest+"/"+QFileInfo(source).fileName();
    if (!verifiedCopy(result,source,dest,from->currentData().toString()+"_"+to->currentData().toString())) return;
    auto copy=add(path,{},false);
    if (!copy.isEmpty() && copy!=id) {
        games[copy].name=games.value(id).name+" · "+to->currentData().toString().toUpper();
        boxes[games[copy].box].name=games[copy].name;
        commit();
        launch(copy);
    }
}
