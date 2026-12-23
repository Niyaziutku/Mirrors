// Exercise the actual prefix header menu, the sidebar, and a second process reading library.json.
auto visibilityTest = qEnvironmentVariable("MIRRORS_VISIBILITY");
if (!visibilityTest.isEmpty()) {
    auto first=h.games.value("legacy");
    auto box=first.box;
    auto toggle=[&]{
        auto header=h.anchors.value(box);
        if(!header) qFatal("Absent prefix header");
        QTimer::singleShot(15,&h,[]{
            auto menu=qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu) qFatal("Missing prefix context menu");
            for(auto action:menu->actions()) if(action->objectName()=="toggleHidden"){
                action->trigger();
                menu->close();
                return;
            }
            qFatal("Missing visibility action");
        });
        header->customContextMenuRequested(QPoint(5,5));
    };
    if (visibilityTest=="hide") {
        auto openList=[&](bool create){
            QTimer::singleShot(15,&h,[create]{
                auto modal=qobject_cast<QDialog *>(QApplication::activeModalWidget());
                auto editor=modal?modal->findChild<QPlainTextEdit *>("phrases"):nullptr;
                if(!editor) qFatal("Game phrase editor");
                if(create) {
                    editor->setPlainText("Welcome = Merhaba");
                    modal->findChild<QPushButton *>("primary")->click();
                } else {
                    if(editor->toPlainText()!="Welcome = Merhaba") qFatal("Phrase list persistence");
                    modal->reject();
                }
            });
            h.editPhrases(first.file,"en_tr",&h);
        };
        openList(true);
        openList(false);
        fprintf(stderr, "PASS per-game phrase editor save and reopen\n");
        if (h.boxes[box].hidden || !h.shown.contains(box)) qFatal("Legacy visibility");
        h.add(QFileInfo(first.file).absolutePath()+"/Other.exe",box,false);
        toggle();
    }
    if (!h.boxes[box].hidden || h.boxes[box].trash || h.shown.contains(box) ||
        h.members(box).size()!=2 || !QFileInfo::exists(first.file)) qFatal("Hidden shared prefix");
    h.search->setText(first.name);
    if (!h.shown.isEmpty()) qFatal("Visible in search");
    h.fillShelf(first.id);
    if (!h.shelf.isEmpty()) qFatal("Visible in fullscreen");
    h.trashBtn->click();
    if (!h.shown.isEmpty()) qFatal("Visibility changed trash");
    h.filterBox->setCurrentIndex(h.filterIds.indexOf("Steam"));
    h.hiddenBtn->click();
    if (h.shown!=QStringList{box}) qFatal("Filter leaked to Hidden");
    h.anchors.value(box)->setFocus();
    static_cast<PrefixHeader *>(h.anchors.value(box).data())->click();
    if(h.tiles.size()!=2) qFatal("Hidden cartridges");
    if (visibilityTest=="restore") {
        toggle();
        h.libraryBtn->click();
        h.filterBox->setCurrentIndex(0);
        h.fillShelf(first.id);
        if(h.shown!=QStringList{box} || h.shelf.size()!=2 || h.boxes[box].hidden)
            qFatal("Restore to Library");
    }
    h.close();
    return;
}
