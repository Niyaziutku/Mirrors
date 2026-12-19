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
void pluginsPanel() {
    QDialog d(this);
    d.setWindowTitle(t("Eklentiler","Plugins"));
    d.setMinimumWidth(480);
    auto layout=vbox(&d);
    layout->addWidget(label("Diyalog   ·   1.1","h2"));
    auto ready=translationReady() && formatsReady();
    auto status=label(ready?t("Kurulu","Installed"):t("2,5 GB boş alan · Yeniden başlatılır","2.5 GB free · Restarts after install"));
    status->setObjectName("pluginStatus");
    status->setWordWrap(true);
    layout->addWidget(status);
    auto progress=new QProgressBar;
    progress->hide();
    layout->addWidget(progress);
    auto download=button(translationReady()?t("İndir / güncelle","Get / update"):t("İndir","Download"),[]{},"primary");
    download->setVisible(!ready);
    layout->addWidget(download);
    auto close=button(t("Kapat","Close"),[&]{d.reject();});
    layout->addWidget(close);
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
            if (code || state!=QProcess::NormalExit || !translationReady() || !formatsReady()) {failed(); return;}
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
