bool restartAfterInstall = false;
Str diyalogDir() const { return root+"/plugins/diyalog-1.0"; }
bool formatsReady() const {
    auto dir=root+"/plugins/diyalog-1.1";
    for(auto file:{"/installed","/main.pyc"}) {
        QFileInfo info(dir+file);
        if (!info.isFile() || info.canonicalFilePath()!=dir+file) return false;
    }
    return true;
}
bool translationReady() const {
    auto dir=diyalogDir();
    for (auto file : {"/main.pyc","/runtime/bin/python3.13","/installed"}) {
        QFileInfo f(dir+file);
        if (!f.isFile() || f.canonicalFilePath()!=dir+file) return false;
    }
    return QFileInfo(dir+"/runtime/bin/python3.13").isExecutable();
}
Str patchVersion() const {
    auto pointer=root+"/plugins/diyalog-current";
    QFile file(pointer);
    if(canonical(pointer)!=pointer || !file.open(QIODevice::ReadOnly)) return {};
    auto v=Str::fromUtf8(file.read(32)).trimmed();
    static const QRegularExpression version("^[1-9][0-9]{0,3}[.][0-9]{1,4}[.][0-9]{1,4}$");
    if(!version.match(v).hasMatch()) return {};
    auto dir=root+"/plugins/diyalog-"+v;
    for(auto file:{"/installed","/main.pyc"})
        if(canonical(dir+file)!=dir+file || !QFileInfo(dir+file).isFile()) return {};
    return v;
}
Str translationEntry() const {
    auto v=patchVersion();
    if (!v.isEmpty() && formatsReady()) return root+"/plugins/diyalog-"+v+"/main.pyc";
    return (formatsReady()?root+"/plugins/diyalog-1.1":diyalogDir())+"/main.pyc";
}
void pluginsPanel() {
    QDialog d(this);
    d.setWindowTitle(t("Eklentiler","Plugins"));
    d.setMinimumWidth(480);
    auto layout=vbox(&d);
    auto version=patchVersion();
    bool ready=translationReady() && formatsReady() && !version.isEmpty();
    auto present=version.isEmpty()?Str(formatsReady()?"1.1":"1.0"):version;
    auto title=label(translationReady()?Str("Diyalog   ·   ")+present:"Diyalog","h2");
    layout->addWidget(title);
    auto status=label(ready?t("Kurulu","Installed"):t("2,5 GB boş alan · Yeniden başlatılır","2.5 GB free · Restarts after install"));
    if (!ready && translationReady())
        status->setText(t("Yeni sürüm · ","New version · ") + Str("1.4.0+ · ") +
                        (formatsReady()?t("Modeller korunur","Reuses installed models"):t("30 MB · Yeniden başlatılır","30 MB · Restarts after install")));
    status->setObjectName("pluginStatus");
    status->setWordWrap(true);
    layout->addWidget(status);
    auto progress=new QProgressBar;
    progress->hide();
    layout->addWidget(progress);
    auto download=button(translationReady()?t("Güncelle","Update"):t("İndir","Download"),[]{},"primary");
    download->setObjectName("updateDiyalog");
    download->setVisible(!ready);
    layout->addWidget(download);
    auto close=button(t("Kapat","Close"),[&]{d.reject();});
    layout->addWidget(close);
    if(ready) {
        auto check=worker(15000);
        status->setText(t("Güncellemeler denetleniyor…","Checking for updates…"));
        connect(&d,&QDialog::finished,check,[this,check]{ cancelWorker(check); });
        connect(check,&QProcess::finished,&d,[=](int code,QProcess::ExitStatus state){
            auto latest=Str::fromUtf8(check->readAllStandardOutput()).trimmed();
            if(code || state!=QProcess::NormalExit || QVersionNumber::fromString(latest).isNull()){
                status->setText(t("Güncelleme denetlenemedi.","Update check failed."));
            } else if(QVersionNumber::fromString(latest)>QVersionNumber::fromString(version)){
                status->setText(t("Yeni sürüm · ","New version · ")+latest);
                download->show();
            } else status->setText(t("Güncel","Up to date"));
        });
        check->start("/usr/bin/python3",{"-IB",root+"/bin/plugin.py","--check-update"});
    }
    connect(download,&QPushButton::clicked,&d,[&]{
        if (!jobs.isEmpty() || !workers.isEmpty() || closing) {
            status->setText(t("Önce etkin oyun ve işlemlerin bitmesini bekle.","Wait for games and tasks to finish first."));
            return;
        }
        download->hide();
        progress->setValue(0);
        progress->show();
        close->setText(t("İptal","Cancel"));
        status->setText(t("Diyalog indiriliyor…","Downloading Diyalog…"));
        auto p=worker(7200000);
        connect(&d,&QDialog::finished,p,[this,p]{cancelWorker(p);});
        connect(p,&QProcess::readyReadStandardOutput,&d,[=]{
            while (p->canReadLine()) {
                int v=p->readLine().trimmed().toInt();
                progress->setValue(v);
                if (v>=88) status->setText(t("Paket doğrulandı. Kuruluyor…","Verified package. Installing…"));
            }
        });
        auto failed=[=]{
            progress->hide();
            download->show();
            close->setText(t("Kapat","Close"));
            status->setText(t("Kurulamadı. Bağlantıyı, boş alanı ve paket sürümünü kontrol et.",
                              "Installation failed. Check your connection, free space and package version."));
        };
        connect(p,&QProcess::errorOccurred,&d,[failed](auto e){if (e==QProcess::FailedToStart) failed();});
        connect(p,&QProcess::finished,&d,[&,failed](int code,QProcess::ExitStatus state){
            if (code || state!=QProcess::NormalExit || !translationReady() || !formatsReady() || patchVersion().isEmpty()) {failed(); return;}
            if (ready || !version.isEmpty() || present=="1.1") {
                title->setText("Diyalog   ·   "+patchVersion());
                status->setText(t("Güncel","Up to date"));
                close->setText(t("Kapat","Close"));
                return;
            }
            if (!jobs.isEmpty() || !workers.isEmpty() || closing) {
                close->setText(t("Kapat","Close"));
                status->setText(t("Kuruldu. Etkin işler bitince Mirrors’ı yeniden aç.","Installed. Restart Mirrors after active tasks finish."));
                return;
            }
            d.accept();
        });
        p->start("/usr/bin/python3",{"-IB",root+"/bin/plugin.py"});
    });
    if (d.exec()==QDialog::Accepted && jobs.isEmpty() && workers.isEmpty() && !closing) {
        restartAfterInstall=true;
        this->close();
    }
}
