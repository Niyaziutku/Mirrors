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
// Sandbox and Remote Play are part of Mirrors, but stay out of the way until their packages are wanted.
bool feature(Str name) const { return settings["plugins"].toObject()[name].toBool(); }
void setFeature(Str name, bool on) {
    auto all=settings["plugins"].toObject();
    all[name]=on;
    settings["plugins"]=all;
    save();
}
// Whoever used the sandbox before it became a plugin keeps it.
void keepFeatures() {
    if (settings["plugins"].toObject().contains("sandbox")) return;
    if (settings["sandbox"].toObject()["all"].toBool() ||
        std::any_of(boxes.cbegin(),boxes.cend(),[](auto &b){return b.sandbox["mode"]=="on";})) setFeature("sandbox",true);
}
QStringList sandboxUsers() const {
    QStringList names;
    for (auto &b : boxes) if (b.sandbox["mode"]=="on") names<<b.name;
    return names;
}
// Asks with the exact packages first, then lets pacman install them after the password.
void setupFeature(QDialog *d, Str name, QLabel *status, QPushButton *button, std::function<void()> done) {
    button->setEnabled(false);
    status->setText(t("Gerekli paketler bakılıyor…","Checking the required packages…"));
    auto fail=[=](QStringList packages){
        button->setEnabled(true);
        status->setText(packages.isEmpty() ? t("Kurulamadı. İnternet bağlantını ve boş alanı kontrol et.","Installation failed. Check your connection and free space.")
            : t("Kurulmadı. Terminalde şunu çalıştırıp yeniden dene:","Not installed. Run this in a terminal and try again:")+"\nsudo pacman -Syu --needed "+packages.join(' '));
    };
    auto finish=[=,this]{
        setFeature(name,true);
        button->setEnabled(true);
        done();
    };
    auto look=worker(20000);
    connect(d,&QDialog::finished,look,[this,look]{cancelWorker(look);});
    connect(look,&QProcess::errorOccurred,d,[=](auto e){if(e==QProcess::FailedToStart) fail({});});
    connect(look,&QProcess::finished,d,[=,this](int rc,QProcess::ExitStatus s){
        if(look->property("cancelled").toBool()) return;
        auto packages=Str::fromUtf8(look->readAllStandardOutput()).split('\n',Qt::SkipEmptyParts);
        if(rc || s!=QProcess::NormalExit) { fail({}); return; }
        if(packages.isEmpty()) { finish(); return; }
        if(!confirm(name=="remote" ? Str("Remote Play") : Str("Sandbox"),
                    t("Bunun için şu paketler gerekli:","It needs these packages:")+"\n\n"+packages.join('\n')+"\n\n"+t("Şimdi kurulsun mu? Parolan sorulacak.","Install them now? You will be asked for your password."),
                    t("Kur","Install"))) {
            button->setEnabled(true);
            done();
            return;
        }
        status->setText(t("Kuruluyor…","Installing…"));
        auto p=worker(3600000);
        connect(p,&QProcess::errorOccurred,d,[=](auto e){if(e==QProcess::FailedToStart) fail(packages);});
        connect(p,&QProcess::finished,d,[=](int code,QProcess::ExitStatus state){
            if(code || state!=QProcess::NormalExit) fail(packages); else finish();
        });
        p->setStandardErrorFile(QProcess::nullDevice());
        p->start("/usr/bin/python3",{"-IB",root+"/bin/plugin.py","--install",name});
    });
    look->setStandardErrorFile(QProcess::nullDevice());
    look->start("/usr/bin/python3",{"-IB",root+"/bin/plugin.py","--missing",name});
}
void pluginsPanel() {
    QDialog d(this);
    d.setWindowTitle(t("Eklentiler","Plugins"));
    d.setMinimumWidth(560);
    auto layout=vbox(&d);
    auto intro=label(t("Mirrors bunlar olmadan da çalışır. Kurduğun eklentinin ihtiyaç duyduğu paketler sorularak kurulur.","Mirrors works without these. The packages a plugin needs are installed after asking you."),"muted");
    intro->setWordWrap(true);
    layout->addWidget(intro);
    bool rebuild=false;
    for(Str name:{"sandbox","remote"}) {
        auto top=line();
        top->addWidget(label(name=="remote"?"Remote Play":"Sandbox","h2"));
        top->addStretch();
        auto act=button("",[]{});
        act->setProperty("part","plugin-"+name);
        top->addWidget(act);
        layout->addLayout(top);
        auto what=label(name=="remote" ? t("Arkadaşın senin oyununu kendi koluyla oynasın, ya da sen onunkini. Görüntü ve ses doğrudan aranızda gider.","Let a friend play your game with their controller, or play theirs. Video and sound go directly between you.")
            : t("Güvenmediğin EXE’leri dosyalarından ayrı bir Windows masaüstünde aç.","Open EXEs you do not trust on a Windows desktop that cannot see your files."),"muted");
        what->setWordWrap(true);
        layout->addWidget(what);
        auto state=label("");
        state->setProperty("part","plugin-"+name+"-status");
        state->setWordWrap(true);
        state->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(state);
        layout->addSpacing(8);
        auto paint=[=,this]{
            bool on=feature(name);
            act->setText(on?t("Kaldır","Remove"):t("Kur","Install"));
            act->setObjectName(on?"bare":"primary");
            act->style()->unpolish(act);
            act->style()->polish(act);
            state->setText(!on ? Str() : name=="remote" ? t("Hazır. Arkadaşla Oyna → Remote Play.","Ready. Play with a friend → Remote Play.") : t("Hazır. Sol menüde Sandbox.","Ready. Sandbox is in the sidebar."));
            state->setVisible(on);
        };
        paint();
        connect(act,&QPushButton::clicked,&d,[=,this,&d,&rebuild]{
            if(!feature(name)) {
                state->show();
                setupFeature(&d,name,state,act,[=,&rebuild]{rebuild=true; paint();});
                return;
            }
            auto users=name=="sandbox" ? sandboxUsers() : QStringList();
            if(name=="sandbox" && (!users.isEmpty() || settings["sandbox"].toObject()["all"].toBool())) {
                state->setText(users.isEmpty() ? t("Önce Ayarlar → Sandbox’ta tüm oyunlar seçeneğini kapat.","First turn off the option for all games under Settings → Sandbox.")
                    : t("Sandbox kullanan prefixler var: %1. Önce yok et veya ayarlarından sandbox’ı kapat.","Some prefixes use the sandbox: %1. Destroy them or turn it off in their settings first.").arg(users.join(", ")));
                return;
            }
            setFeature(name,false);
            rebuild=true;
            paint();
            state->setText(t("Kapatıldı. Paketler sistemde kaldı, istersen pacman ile silebilirsin.","Turned off. Its packages stay on your system, you can remove them with pacman."));
            state->show();
        });
    }
    auto title=label("Diyalog","h2");
    auto head=line();
    head->addWidget(title);
    head->addStretch();
    layout->addLayout(head);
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
    download->setProperty("part","updateDiyalog");
    head->addWidget(download);
    layout->addStretch();
    layout->addSpacing(8);
    layout->addWidget(button(t("Kapat","Close"),[&]{d.reject();}),0,Qt::AlignRight);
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
    if(rebuild && !closing) {
        if(!feature("sandbox")) sandboxView=false;
        build();
    }
}
