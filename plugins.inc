bool restartAfterInstall = false;
Str diyalogDir() const { return root+"/plugins/diyalog-1.0"; }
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
    layout->addWidget(label("Diyalog   ·   1.0","h2"));
    auto info=label(t("Oyun çevirisi   /   Türkçe, İngilizce, Japonca, Rusça\nModeller dahil. Çeviri bilgisayarında çalışır.",
                      "Game translation   /   Turkish, English, Japanese, Russian\nModels included. Translation runs on your computer."),"muted");
    layout->addWidget(info);
    auto ready=translationReady();
    auto status=label(ready?t("Kurulu · Oyun kartına sağ tıkla → Ayarlar → Çeviri",
                              "Installed · Right-click a game → Settings → Translation"):
                            t("Yaklaşık 900 MB · Kurulum için 2,5 GB boş alan gerekir.\nKurulumdan sonra Mirrors yeniden açılır.",
                              "About 900 MB · Requires 2.5 GB free space.\nMirrors will restart after installation."));
    status->setObjectName("pluginStatus");
    status->setWordWrap(true);
    layout->addWidget(status);
    auto progress=new QProgressBar;
    progress->hide();
    layout->addWidget(progress);
    auto download=button(t("İndir","Download"),[]{},"primary");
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
            if (code || state!=QProcess::NormalExit || !translationReady()) {failed(); return;}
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
