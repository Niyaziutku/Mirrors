QListWidget *catalog = nullptr;
QLabel *themeDemo = nullptr, *themeInfo = nullptr;
QPushButton *applyMod = nullptr;
Str localPackage;

bool activatePackage(Str path) {
    Theme candidate;
    Str target;
    if (!path.isEmpty()) {
        if (!candidate.loadDirectory(path)) return false;
        target=candidate.digest();
        const Str dir=root+"/themes";
        if (!QDir().mkpath(dir) || canonical(dir)!=dir) return false;
        if (!QFileInfo::exists(dir+"/"+target)) {
            QTemporaryDir stage(dir+"/.stage-XXXXXX");
            if(!stage.isValid()) return false;
            for(auto it=candidate.package.constBegin();it!=candidate.package.constEnd();++it) {
                QFile f(stage.filePath(it.key()));
                if(!f.open(QIODevice::NewOnly|QIODevice::WriteOnly) || f.write(it.value())!=it.value().size() ||
                   !f.flush()) return false;
            }
            if(::renameat2(AT_FDCWD,stage.path().toUtf8(),AT_FDCWD,(dir+"/"+target).toUtf8(),
                           RENAME_NOREPLACE)!=0) return false;
            stage.setAutoRemove(false);
        }
        Theme installed;
        if(!installed.load(target) || installed.digest()!=target) return false;
        candidate=installed;
    }
    auto prior=couch;
    couch["theme"]=target;
    if(!save()) {couch=prior;return false;}
    skin=candidate;
    if(audio) SDL_ClearAudioStream(audio);
    applyStyle();
    for(auto tile:tiles) if(tile) tile->update();
    if(tv) tv->update();
    sound("accept");
    return true;
}
void previewMod() {
    auto item=catalog->currentItem();
    Theme demo;
    bool ok=item && demo.loadDirectory(item->data(Qt::UserRole).toString());
    applyMod->setEnabled(ok);
    themeDemo->clear();
    if(!ok) {
        themeInfo->setText(t("Geçersiz paket. Etkin tema korundu.","Invalid package. Current theme kept."));
        return;
    }
    QPixmap image(432,228);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient gradient(0,0,432,228);
    gradient.setColorAt(0,demo.bg);
    gradient.setColorAt(1,demo.end);
    p.fillRect(image.rect(),gradient);
    fontAt(p,22,800);
    p.setPen(demo.active);
    p.drawText(QRect(20,12,392,40),Qt::AlignLeft|Qt::AlignVCenter,demo.icon+"  "+demo.title);
    for(int i=0;i<(demo.grid?6:3);i++) {
        QRect r(20+i%3*133,64+i/3*74,122,demo.grid?64:128);
        rounded(p,r,demo.radius/2,demo.card,i==0?demo.active:Qt::transparent);
        p.setPen(demo.fg);
        fontAt(p,20,600);
        p.drawText(r,Qt::AlignCenter,Str::number(i+1));
    }
    p.end();
    themeDemo->setPixmap(image);
    themeInfo->setText(demo.title+"   ·   "+(demo.grid?t("Izgara","Grid"):t("Yatay","Rail"))+
                       "   ·   "+Str::number(demo.sounds.size())+t(" ses"," sounds"));
}
void populateMods() {
    catalog->clear();
    auto add=[&](Str path,Str origin) {
        Theme item;
        if (!item.loadDirectory(path)) return;
        auto row=new QListWidgetItem(item.icon+"   "+item.title+"   ·   "+origin,catalog);
        row->setData(Qt::UserRole,path);
    };
    auto bundled=root+"/src/themes";
    if(!QDir(bundled).exists()) bundled=root+"/themes";
    for (Str name:{"Drift","Pop"}) add(bundled+"/"+name,t("Hazır","Bundled"));
    for(auto name:QDir(root+"/themes").entryList(QDir::NoDotAndDotDot|QDir::Dirs|QDir::NoSymLinks)) {
        if(!validId(name) || name=="Drift" || name=="Pop") continue;
        add(root+"/themes/"+name,t("Yerel","Local"));
    }
    if(!localPackage.isEmpty()) add(localPackage,t("Seçilen","Selected"));
    if(catalog->count()) catalog->setCurrentRow(localPackage.isEmpty()?0:catalog->count()-1);
    previewMod();
}
QWidget *modsPage() {
    auto w=new QWidget;
    auto layout=vbox(w);
    layout->addWidget(label(t("Mods   /   Temalar","Mods   /   Themes"),"h2"));
    auto row=line();
    catalog=new QListWidget;
    row->addWidget(catalog,1);
    auto previewArea=new QWidget;
    auto previewLayout=vbox(previewArea,4);
    themeDemo=label("");
    themeInfo=label("","muted");
    previewLayout->addWidget(themeDemo);
    previewLayout->addWidget(themeInfo);
    previewLayout->addStretch();
    row->addWidget(previewArea);
    layout->addLayout(row,1);
    auto bar=line();
    bar->addWidget(button(t("Yerel paket…","Local package…"),[this]{
        auto path=QFileDialog::getExistingDirectory(this,t("Tema klasörü","Theme folder"));
        if(path.isEmpty()) return;
        if(!Theme{}.loadDirectory(path)){note(t("Tema doğrulanamadı.","Theme validation failed."));return;}
        localPackage=path;
        populateMods();
    }));
    bar->addWidget(button(t("Varsayılana dön","Restore default"),[this]{
        if(activatePackage({})) note(t("Varsayılan tema etkin.","Default theme active."));
    }));
    bar->addStretch();
    applyMod=button(t("Kur ve Uygula","Install and apply"),[this] {
        auto item=catalog->currentItem();
        if(!item || !activatePackage(item->data(Qt::UserRole).toString())) {
            note(t("Kurulamadı. Önceki tema korundu.","Install failed. Previous theme kept."));
            return;
        }
        note(skin.title+t(" etkin."," applied."));
    },"primary");
    bar->addWidget(applyMod);
    layout->addLayout(bar);
    connect(catalog,&QListWidget::currentRowChanged,w,[this]{previewMod();});
    return w;
}
