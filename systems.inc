QListWidget *systemList=nullptr, *romCards=nullptr;
QLabel *systemInfo=nullptr;
J gamePrefs;
QMap<Str,Str> helpCache;

// Probe only known, selected tools in a private, network-free home. Missing help means
// ordinary positional launch. Never interpolate user input into a command string.
Str emulatorHelp(Str type,Str program) {
    if (!QStringList{"GameCube","Wii","NDS","PS3"}.contains(type) || !emulatorBinary(type,program)) return {};
    if (managedType(program)=="appimage") return "--fullscreen";
    auto key=program+Str::number(QFileInfo(program).lastModified().toMSecsSinceEpoch());
    if (helpCache.contains(key)) return helpCache[key];
    QProcess probe;
    probe.setProcessChannelMode(QProcess::MergedChannels);
    QStringList argv{"--unshare-all","--die-with-parent","--new-session","--clearenv","--ro-bind","/usr","/usr",
        "--symlink","usr/bin","/bin","--symlink","usr/lib","/lib","--symlink","usr/lib","/lib64",
        "--tmpfs","/tmp","--dev","/dev","--proc","/proc","--dir","/home/test",
        "--setenv","HOME","/home/test","--setenv","PATH","/usr/bin","--setenv","QT_QPA_PLATFORM","offscreen",
        "--setenv","LANG","C.UTF-8","--ro-bind",program,"/emulator","--chdir","/tmp","/emulator","--help"};
    if (!available("bwrap")) return {};
    probe.start(toolPath("bwrap"),argv);
    if (!probe.waitForFinished(2500)) {probe.kill();probe.waitForFinished(500);return {};}
    if(probe.exitCode()!=0 || probe.exitStatus()!=QProcess::NormalExit) return {};
    return helpCache[key]=Str::fromUtf8(probe.read(65536));
}
QStringList gameArguments(Str type,Str path,Str program) {
    auto prefs=gamePrefs.value(sourceKey(type,path)).toObject();
    auto help=emulatorHelp(type,program);
    QStringList args;
    if(type=="GameCube" || type=="Wii") {
        if(help.contains("--batch") && help.contains("--exec")) args<<"--batch";
        if(help.contains("--video_backend")) {
            auto backend=prefs["backend"].toString();
            if(backend=="Vulkan" || backend=="OGL") args<<"--video_backend"<<backend;
        }
        if(help.contains("--config")) {
            int scale=prefs["scale"].toInt();
            if(scale>=1 && scale<=4) args<<"--config"<<("Graphics.Settings.InternalResolution="+Str::number(scale));
            int port=prefs["port"].toInt(-1);
            if(type=="GameCube" && (port==0 || port==6)) args<<"--config"<<("Dolphin.Core.SIDevice0="+Str::number(port));
            if(type=="Wii" && port>=0 && port<=2) args<<"--config"<<("Wiimote.Wiimote1.Source="+Str::number(port));
        }
    } else if(type=="NDS" && help.contains("--fullscreen") && prefs["fullscreen"].toBool()) args<<"--fullscreen";
    else if(type=="PS3" && help.contains("--no-gui")) args<<"--no-gui";
    return args;
}
void romOptions(Str id) {
    if(!sources.contains(id)) return;
    auto row=sources[id].toObject();
    auto type=row["source"].toString();
    auto program=emulators[type].toObject()["program"].toString();
    auto help=emulatorHelp(type,program);
    auto prefs=gamePrefs[id].toObject();
    QDialog d(this);
    d.setMinimumWidth(485);
    d.setWindowTitle(row["name"].toString());
    auto l=vbox(&d);
    auto form=new QFormLayout;
    l->addLayout(form);
    QMap<Str,QComboBox*> options;
    auto field=[&](Str key, Str name,QList<QPair<Str,QVariant>> values) {
        auto box=new QComboBox;
        box->setObjectName(key);
        box->addItem(t("Emülatör varsayılanı","Emulator default"));
        for(auto pair:values) box->addItem(pair.first,pair.second);
        box->setCurrentIndex(qMax(0,box->findData(prefs[key].toVariant())));
        form->addRow(name,box);
        options[key]=box;
    };
    if(type=="GameCube" || type=="Wii") {
        if(help.contains("--video_backend")) field("backend",t("Grafik","Graphics"),{{"Vulkan","Vulkan"},{"OpenGL","OGL"}});
        if(help.contains("--config")) {
            field("scale",t("İç çözünürlük","Internal resolution"),{{"1×",1},{"2×",2},{"3×",3},{"4×",4}});
            if(type=="Wii") field("port","Wii Remote 1",{{t("Kapalı","None"),0},{t("Sanal","Emulated"),1},{t("Fiziksel","Real"),2}});
            else field("port","GameCube 1",{{t("Boş","None"),0},{t("Standart","Standard"),6}});
        }
    } else if(type=="NDS" && help.contains("--fullscreen")) field("fullscreen",t("Ekran","Display"),{{t("Tam ekran","Fullscreen"),true}});
    auto note=label(t("Yalnızca doğrulanan başlatma seçenekleri gösterilir. Diğer ayarlar için emülatörü aç.",
                      "Only confirmed launch options are shown. Open the emulator for other settings."),"muted");
    note->setWordWrap(true);
    l->addWidget(note);
    l->addWidget(button(t("Emülatörün ayarlarını aç","Open emulator for settings"),[=,this]{
        if(!emulatorBinary(type,program)||!runEmulator(program,{})) error(t("Emülatör yok.","Missing emulator."));
    }));
    if(!options.isEmpty()) {
        l->addWidget(button(t("Varsayılana dön","Reset"),[&]{for(auto box:options)box->setCurrentIndex(0);}));
        l->addWidget(button(t("Kaydet","Save"),[&]{
            J next;
            for(auto it=options.cbegin();it!=options.cend();++it)
                if(it.value()->currentIndex()>0) next[it.key()]=QJsonValue::fromVariant(it.value()->currentData());
            auto old=gamePrefs;
            if(next.isEmpty())gamePrefs.remove(id);else gamePrefs[id]=next;
            if(save()) d.accept(); else gamePrefs=old;
        },"primary"));
    }
    d.exec();
}
Str currentSystem() const {
    return systemList->currentItem()?systemList->currentItem()->data(Qt::UserRole).toString():Str();
}
void displayRoms() {
    auto sys=currentSystem();
    auto a=adapter(sys);
    romCards->clear();
    if(!a) {systemInfo->setText(t("Ekle ile emülatör seç.","Choose an emulator with Add."));return;}
    auto program=emulators[sys].toObject()["program"].toString();
    auto help=emulatorHelp(sys,program);
    bool batch=(sys=="PS1" || sys=="PS2" || ((sys=="Wii" || sys=="GameCube") && help.contains("--batch") && help.contains("--exec")) ||
                (sys=="PS3" && help.contains("--no-gui")));
    auto mode=batch ? t("Doğrudan oyun","Direct game") : t("Normal başlatma · İstemci görünebilir","Normal launch · Client may appear");
    if (!emulatorBinary(sys,program)) mode=t("Emülatör eksik","Emulator missing");
    systemInfo->setText(a->label+"  ·  "+mode);
    for(auto it=sources.constBegin();it!=sources.constEnd();++it) {
        auto obj=it.value().toObject();
        if(obj["source"]!=sys)continue;
        auto name=obj["name"].toString();
        QPixmap image(150,106);
        image.fill(skin.card);
        QPainter p(&image);
        p.scale(.75,.71);
        landscape(p,int(qHash(name)%5));
        p.end();
        auto card=new QListWidgetItem(QIcon(image),name,romCards);
        card->setData(Qt::UserRole,it.key());
        card->setToolTip(name);
    }
    romCards->sortItems();
    if(romCards->count())romCards->setCurrentRow(0);
}
void populateSystems(Str select={}) {
    if(select.isEmpty())select=currentSystem();
    QSignalBlocker block(systemList);
    systemList->clear();
    int index=0;
    for(const auto &a:adapters()) {
        if(!emulators.contains(a.system)) continue;
        if(select==a.system)index=systemList->count();
        auto item=new QListWidgetItem(a.system+"\n"+a.label,systemList);
        item->setSizeHint(QSize(165,64));
        item->setData(Qt::UserRole,a.system);
    }
    systemList->setCurrentRow(index);
    displayRoms();
}
QWidget *systemsPage() {
    auto w=new QWidget;
    auto layout=vbox(w);
    auto top=line();
    systemInfo=label("","muted");
    top->addWidget(systemInfo,1);
    top->addWidget(button(t("＋ Ekle","＋ Add"),[this]{emulatorPanel(this);populateSystems(lastSystem);},"primary"));
    top->addWidget(button(t("Klasör ve ayarlar","Folder and settings"),[this]{emulatorPanel(this,currentSystem());populateSystems(lastSystem);}));
    layout->addLayout(top);
    auto row=line();
    systemList=new QListWidget;
    systemList->setFixedWidth(192);
    romCards=new QListWidget;
    romCards->setViewMode(QListView::IconMode);
    romCards->setMovement(QListView::Static);
    romCards->setResizeMode(QListView::Adjust);
    romCards->setIconSize({150,106});
    romCards->setGridSize({178,150});
    row->addWidget(systemList);
    row->addWidget(romCards,1);
    layout->addLayout(row,1);
    auto bar=line();
    bar->addStretch();
    bar->addWidget(button(t("Oyun ayarları","Game options"),[this]{if(auto item=romCards->currentItem())romOptions(item->data(Qt::UserRole).toString());}));
    auto play=[this](QListWidgetItem *card){ if(card) playTitle(card->data(Qt::UserRole).toString());};
    bar->addWidget(button(t("Oyna","Play"),[this,play]{play(romCards->currentItem());},"primary"));
    connect(systemList,&QListWidget::currentRowChanged,w,[this]{displayRoms();});
    connect(romCards,&QListWidget::itemDoubleClicked,w,play);
    layout->addLayout(bar);
    return w;
}
