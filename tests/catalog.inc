h.refresh();
h.changeFilter(h.filterIds.indexOf("Steam"));
if(h.shown.size()!=1 || h.category(h.shown.first())!="Steam") qFatal("Steam filter");
h.changeFilter(h.filterIds.indexOf("emu"));
if(h.shown.size()!=19) qFatal("Emulator filter");
auto item=h.shown.first();
if(h.tiles.first()->accessibleName().isEmpty()) qFatal("Accessible card");
h.enterTV();
if(h.shelf.size()!=19) qFatal("TV filter");
h.tvKey(Qt::Key_PageDown);
if(h.shelf.size()!=22 || h.filterId()!="all") qFatal("All sources");
h.tvKey(Qt::Key_PageUp);
if(h.shelf.value(h.cursor)!=item) qFatal("Filter selection");
h.tvKey(Qt::Key_PageDown);
h.leaveTV();
h.systemsBtn->click();
h.populateSystems("NDS");
if(h.romCards->count()!=1 || h.currentSystem()!="NDS") qFatal("System page");
auto gameId=h.romCards->item(0)->data(Qt::UserRole).toString();
QTimer::singleShot(45,&h,[&]{
    auto modal=QApplication::activeModalWidget();
    auto option=modal->findChild<QComboBox *>("fullscreen");
    if(!option) qFatal("Expected supported screen option");
    option->setCurrentIndex(1);
    modal->findChild<QPushButton *>("primary")->click();
});
h.romOptions(gameId);
for (auto key:h.sources.keys()) {
    if(h.category(key)!="emu") continue;
    auto obj=h.sources[key].toObject();
    if(obj["source"]=="Wii") h.gamePrefs[key]=J{{"scale",2},{"backend","Vulkan"},{"port",1}};
    if(obj["source"]=="GameCube") h.gamePrefs[key]=J{{"port",6}};
}
if (!h.save()) qFatal("Persist profile");
h.libraryBtn->click();
fprintf(stderr,"PASS desktop and fullscreen filters, controller paging, selection, system page, profile UI\n");
