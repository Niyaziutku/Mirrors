// Only the isolated legacy-library fixture calls this test.
if (!h.filterBox->isHidden() || !h.count->isHidden() || h.filterIds!=QStringList{"all"})
    qFatal("Unexpected filter on a local-only library");
h.couch["filter"]="Steam";
h.refresh();
h.cycleFilter(1);
if (h.filterId()!="all" || !h.shown.contains(box)) qFatal("Stale source selection");
auto steam=h.sourceKey("Steam","1234");
h.sources[steam]=J{{"source","Steam"},{"target","1234"},{"name","Fixture"}};
h.refresh();
if(h.filterBox->isHidden() || h.count->isHidden() || h.filterIds!=QStringList{"all","local","Steam"})
    qFatal("Unconfigured source offered");
h.cycleFilter(-1);
if(h.shown!=QStringList{steam}) qFatal("Steam only");
h.search->setText("no-results");
if (!h.shown.isEmpty() || h.filterId()!="Steam") qFatal("Search changed sources");
h.search->clear();
h.sources.remove(steam);
h.refresh();
if(!h.filterBox->isHidden() || h.filterId()!="all" || h.shown!=QStringList{box})
    qFatal("Removed source left empty filter");
fprintf(stderr,"PASS sidebar ignores unconfigured sources and resets stale filter\n");

auto emptyBin=[&](bool approve, bool enabled=true) {
    QTimer::singleShot(15,&h,[=]{
        auto menu=qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!menu) qFatal("Trash context menu");
        auto action=menu->findChild<QAction *>("emptyTrash");
        if (!action || action->isEnabled()!=enabled) qFatal("Empty trash action");
        if (enabled) {
            QTimer::singleShot(15,menu,[=]{
                auto prompt=qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                if(!prompt || prompt->buttonRole(prompt->defaultButton())!=QMessageBox::RejectRole)
                    qFatal("Trash confirmation");
                for(auto btn:prompt->buttons())
                    if(prompt->buttonRole(btn)==(approve?QMessageBox::AcceptRole:QMessageBox::RejectRole)){
                        btn->click();
                        return;
                    }
                qFatal("Confirmation action");
            });
            action->trigger();
        }
        menu->close();
    });
    h.trashBtn->customContextMenuRequested(QPoint(5,5));
};
emptyBin(false,false);
// Four orphan records with no folders, alongside an intact game. No game should be touched.
auto orphan=[&](Str id) {
    if (QFileInfo::exists(pref(id))) qFatal("Unexpected fixture collision");
    h.boxes.insert(id,Box{id,id,"",true,{}});
};
for(int n=0;n<4;++n) orphan("missing"+Str::number(n));
h.trashBtn->click();
h.selected="missing0";
h.refresh();
auto clickMissing=[&](bool approve,bool reappear) {
    auto page=h.scroll->widget();
    auto action=page->findChild<QPushButton *>("trashRemove");
    if(!action || action->text()!=t("Kaydı kaldır","Remove entry")) qFatal("Missing entry action");
    for(auto button:page->findChildren<QPushButton *>())
        if(button->text()==t("Klasörü aç","Open folder") || button->text()==t("Geri yükle","Restore"))
            qFatal("Missing folder must not offer open/restore");
    QTimer::singleShot(15,&h,[=]{
        auto dialog=qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if(!dialog || !dialog->text().contains(t("Klasör yok. Yalnızca listeden kaldırılsın mı?",
                                               "Folder missing. Remove only the list entry?")))
            qFatal("Wrong missing-record confirmation");
        if(reappear && !QDir().mkdir(pref("missing0"))) qFatal("Reappearance fixture");
        for(auto btn:dialog->buttons())
            if(dialog->buttonRole(btn)==(approve?QMessageBox::AcceptRole:QMessageBox::RejectRole)){
                btn->click();
                return;
            }
        qFatal("Missing record confirmation controls");
    });
    action->click();
};
clickMissing(false,false);
if(!h.boxes.contains("missing0")) qFatal("Removed on cancel");
clickMissing(true,true);
if(!h.boxes.contains("missing0") || !QFileInfo(pref("missing0")).isDir()) qFatal("Removed reappearing path");
if(!QDir().rmdir(pref("missing0"))) qFatal("Reappearance cleanup");
h.refresh();
clickMissing(true,false);
if(h.boxes.contains("missing0") || h.shown.size()!=3) qFatal("Single orphan removal");
emptyBin(false);
if(h.shown.size()!=3) qFatal("Bulk cancelled");
emptyBin(true);
if(!h.shown.isEmpty() || h.boxes.size()!=1 || !h.boxes.contains(box) || !QFileInfo::exists(first.file))
    qFatal("Orphan-only trash cleanup");
QFile savedLibrary(root+"/library.json");
if(!savedLibrary.open(QIODevice::ReadOnly) ||
   QJsonDocument::fromJson(savedLibrary.readAll()).object()["boxes"].toArray().size()!=1)
    qFatal("Orphan removal not persisted");
savedLibrary.close();
fprintf(stderr,"PASS four missing folders: entry-only action, cancel, reappearance, bulk removal and persistence\n");
orphan("missingMixed");
auto a=h.makeBox("TrashOne"), b=h.makeBox("TrashTwo"), stopped=h.makeBox("Stopping");
auto safe=h.makeBox("KeepHidden");
if (a.isEmpty() || b.isEmpty() || stopped.isEmpty() || safe.isEmpty()) qFatal("Trash setup");
h.boxes[safe].hidden=true;
h.stopping.insert(stopped);
for(auto id:{a,b,stopped}) h.boxes[id].trash=true;
QFile keep(pref(safe)+"/save.dat");
if (!keep.open(QIODevice::WriteOnly) || keep.write("data")!=4) qFatal("Save fixture");
keep.close();
if(!QFile::link(pref(safe),pref(a)+"/drive") || !QFile::link(pref(safe),pref("linked")))
    qFatal("Test links");
h.boxes.insert("linked",Box{"linked","Link","",true,{}});
h.trashBtn->click();
h.search->setText("TrashOne");
if(h.shown!=QStringList{a}) qFatal("Trash search");
emptyBin(false);
if(!QFileInfo::exists(pref(a)) || !QFileInfo::exists(pref(b))) qFatal("Cancel bulk deletion");
emptyBin(true);
if(h.boxes.contains("missingMixed") || h.boxes.contains(a) || h.boxes.contains(b) || QFileInfo::exists(pref(a)) || QFileInfo::exists(pref(b))
   || !QFileInfo(pref("linked")).isSymLink() || !h.boxes.contains("linked") || !h.boxes.contains(stopped)
   || !h.boxes.contains(box) || !h.boxes.contains(safe) || keep.size()!=4 || !QFileInfo::exists(first.file))
    qFatal("Trash deletion scope");
h.stopping.remove(stopped);
h.boxes.remove("linked");
if(!QFile::remove(pref("linked")) || !h.purge(stopped) || !h.purge(safe)) qFatal("Fixture cleanup");
h.libraryBtn->click();
h.commit();
emptyBin(false,false);
fprintf(stderr,"PASS empty trash menu, cancellation, filtered batch, symlink and stopping guards\n");
