// Diyalog lives in one self-contained folder. plugin.py installs it, fetches Crow and removes 1.x files.
Str diyalogVersion() const {
    auto pointer=root+"/plugins/diyalog-current";
    QFile file(pointer);
    if(canonical(pointer)!=pointer || !file.open(QIODevice::ReadOnly)) return {};
    auto v=Str::fromUtf8(file.read(32)).trimmed();
    static const QRegularExpression version("^[2-9][.][0-9]{1,4}[.][0-9]{1,4}$");
    if(!version.match(v).hasMatch()) return {};
    auto dir=root+"/plugins/diyalog-"+v;
    for(auto name:{"/installed","/main.pyc","/runtime/bin/python3.13"})
        if(canonical(dir+name)!=dir+name || !QFileInfo(dir+name).isFile()) return {};
    return QFileInfo(dir+"/runtime/bin/python3.13").isExecutable()?v:Str();
}
Str diyalogDir() const { return root+"/plugins/diyalog-"+diyalogVersion(); }
static bool crowReady() { return QFileInfo("/usr/bin/crow").isExecutable(); }
// Runs plugin.py and reports into the caller's widgets. Closing the dialog cancels the download.
QProcess *setupDiyalog(QDialog *d, QLabel *status, QProgressBar *bar, bool update, std::function<void(bool)> done) {
    bar->setRange(0,100);
    bar->setValue(0);
    bar->show();
    status->setText(diyalogVersion().isEmpty() || update ? t("Diyalog indiriliyor…","Downloading Diyalog…")
                                                         : t("Crow Translate hazırlanıyor…","Preparing Crow Translate…"));
    auto p=worker(7200000);
    connect(d,&QDialog::finished,p,[this,p]{cancelWorker(p);});
    connect(p,&QProcess::readyReadStandardOutput,d,[=]{
        while (p->canReadLine()) {
            auto text=p->readLine().trimmed();
            if (text=="crow") {
                bar->setRange(0,0);
                status->setText(t("Crow Translate kuruluyor. Açılan pencerede parolanı gir.",
                                  "Installing Crow Translate. Enter your password in the system dialog."));
                continue;
            }
            bar->setValue(text.toInt());
            if (text.toInt()>=88) status->setText(t("Kuruluyor…","Installing…"));
        }
    });
    auto finish=[=,this](int code){
        bar->hide();
        if (!code && !diyalogVersion().isEmpty() && crowReady()) { done(true); return; }
        status->setText(code==3
            ? t("Crow Translate kurulamadı. Terminalde şunu çalıştır: sudo pacman -Syu crow-translate",
                "Could not install Crow Translate. Run in a terminal: sudo pacman -Syu crow-translate")
            : t("Kurulamadı. İnternet bağlantını ve boş alanı kontrol et.",
                "Installation failed. Check your connection and free space."));
        done(false);
    };
    connect(p,&QProcess::errorOccurred,d,[=](auto e){if (e==QProcess::FailedToStart) finish(1);});
    connect(p,&QProcess::finished,d,[=](int code,QProcess::ExitStatus state){
        if (!p->property("cancelled").toBool()) finish(state==QProcess::NormalExit?code:1);
    });
    p->setStandardErrorFile(QProcess::nullDevice());
    p->start("/usr/bin/python3",update?QStringList{"-IB",root+"/bin/plugin.py","--update"}
                                      :QStringList{"-IB",root+"/bin/plugin.py"});
    return p;
}
void pluginsPanel() {
    QDialog d(this);
    d.setWindowTitle(t("Eklentiler","Plugins"));
    d.setMinimumWidth(480);
    auto layout=vbox(&d);
    auto title=label("Diyalog","h2");
    layout->addWidget(title);
    layout->addWidget(label(t("Oyunları kendi dilinde oyna.","Play games in your language."),"muted"));
    auto status=label("");
    status->setObjectName("pluginStatus");
    status->setWordWrap(true);
    status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(status);
    auto progress=new QProgressBar;
    progress->hide();
    layout->addWidget(progress);
    auto download=button("",[]{},"primary");
    download->setObjectName("updateDiyalog");
    layout->addWidget(download);
    layout->addWidget(button(t("Kapat","Close"),[&]{d.reject();}));
    auto refreshState=[&]{
        auto version=diyalogVersion();
        bool ready=!version.isEmpty() && crowReady();
        title->setText(version.isEmpty()?Str("Diyalog"):"Diyalog  "+version);
        download->setVisible(!ready);
        download->setText(t("Kur","Install"));
        status->setText(ready ? t("Hazır. Bir oyuna sağ tıkla → Oyunu çevir.","Ready. Right-click a game → Translate game.")
            : version.isEmpty() ? t("Crow Translate ile birlikte kurulur · 27 MB","Installs with Crow Translate · 27 MB")
                                : t("Crow Translate eksik.","Crow Translate is missing."));
        return ready;
    };
    if(refreshState()) {
        auto check=worker(15000);
        connect(&d,&QDialog::finished,check,[this,check]{ cancelWorker(check); });
        connect(check,&QProcess::finished,&d,[=,this](int code,QProcess::ExitStatus state){
            auto latest=Str::fromUtf8(check->readAllStandardOutput()).trimmed();
            if(!code && state==QProcess::NormalExit &&
               QVersionNumber::fromString(latest)>QVersionNumber::fromString(diyalogVersion())) {
                status->setText(t("Yeni sürüm · ","New version · ")+latest);
                download->setText(t("Güncelle","Update"));
                download->show();
            }
        });
        check->start("/usr/bin/python3",{"-IB",root+"/bin/plugin.py","--check-update"});
    }
    connect(download,&QPushButton::clicked,&d,[&]{
        for(auto p:workers) if(p->property("translating").isValid()) {
            status->setText(t("Önce süren çevirinin bitmesini bekle.","Wait for the current translation to finish."));
            return;
        }
        download->hide();
        setupDiyalog(&d,status,progress,!diyalogVersion().isEmpty() && crowReady(),[&](bool ok){
            if(ok) refreshState(); else download->show();
        });
    });
    d.exec();
}
