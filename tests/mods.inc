auto beforeId=h.selected;
auto beforeJobs=h.jobs.size();
h.modsBtn->click();
if (h.pages->currentIndex()!=1 || h.catalog->count()!=2) qFatal("Mods catalog");
h.catalog->setCurrentRow(1);
if(h.themeDemo->pixmap().isNull()) qFatal("Theme preview");
h.applyMod->setFocus();
h.applyMod->click();
auto installed=h.couch["theme"].toString();
if(!installed.startsWith("mod-") || h.skin.title!="Pop" || !h.styleSheet().contains("#ffde67") ||
   !h.applyMod->hasFocus() || h.selected!=beforeId || h.jobs.size()!=beforeJobs) qFatal("Live install");
if(h.activatePackage(root+"/themes/Bad") || h.couch["theme"].toString()!=installed ||
   h.skin.title!="Pop") qFatal("Bad package rollback");
if(!h.activatePackage(root+"/themes/Pop") || h.couch["theme"].toString()!=installed)
    qFatal("Repeat install");
h.enterTV();
if(h.skin.title!="Pop") qFatal("Live lounge");
h.leaveTV();
if(!h.activatePackage({}) || h.skin.title!="Mirrors" || h.couch["theme"].toString()!="")
    qFatal("Restore default");
h.libraryBtn->click();
fprintf(stderr,"PASS Mods catalog, preview, atomic install, focus, bad package rollback, live switch, reset\n");
