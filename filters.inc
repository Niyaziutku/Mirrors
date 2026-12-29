QComboBox *filterBox=nullptr;
QStringList filterIds{"all"};
QMap<Str,Str> remembered;
Str category(Str id) const {
    if (!sources.contains(id)) return "local";
    auto provider=sources[id].toObject()["source"].toString();
    return adapter(provider) ? "emu" : provider;
}
Str filterLabel(Str cat) const {
    if(cat=="local")return t("Yerel EXE","Local EXE");
    if(cat=="emu")return t("Emülatör","Emulator");
    if(cat=="linux")return "Linux";
    if(cat=="all")return t("Tümü","All");
    return cat;
}
Str badgeText(Str id) const {
    auto cat=category(id);
    if(cat=="local")return "▣ EXE";
    if(cat=="emu") return "◆ "+sources[id].toObject()["source"].toString();
    return (cat=="Steam"?"◉ ":cat=="Epic"?"▼ ":cat=="Wine"?"▣ ":"◫ ")+cat;
}
// Build from library membership, independent of the current search and selection.
void syncFilters() {
    QSet<Str> present;
    for (const auto &box:std::as_const(boxes))
        if (!box.hidden && !box.trash && !made(box.id)) { present.insert("local"); break; }
    for (auto it=sources.constBegin();it!=sources.constEnd();++it) {
        present.insert(category(it.key()));
        if (isNative(it.key())) present.insert("linux");
    }
    QStringList next{"all"};
    for (const auto &id:QStringList{"local"}+clientNames()+QStringList{"emu","linux"})
        if (present.contains(id)) next<<id;
    if (next.size()==2) next.removeLast();
    if (!next.contains(couch["filter"].toString("all"))) couch["filter"]="all";
    QSignalBlocker block(filterBox);
    if (next!=filterIds || !filterBox->count()) {
        filterIds=next;
        filterBox->clear();
        for (const auto &id:filterIds) filterBox->addItem(filterLabel(id),id);
    }
    filterBox->setCurrentIndex(filterIds.indexOf(filterId()));
    filterBox->setVisible(filterIds.size()>1 && !trash && !hiddenView && !sandboxView);
    count->setVisible(!filterBox->isHidden());
}
Str filterId() const {
    auto name=couch["filter"].toString();
    return filterIds.contains(name)? name:"all";
}
bool matches(Str id) const {
    auto filter=filterId();
    return filter=="all" || (filter=="linux" ? isNative(id) : filter==category(id));
}
void fillShelf(Str keep) {
    shelf.clear();
    for (auto &g:games)
        if(!boxes.value(g.box).trash && !boxes.value(g.box).hidden && !made(g.box) && matches(g.id)) shelf<<g.id;
    for(auto id:sources.keys()) if(matches(id)) shelf<<id;
    std::sort(shelf.begin(),shelf.end(),[&](Str a,Str b){
        int cmp=sourceName(a).localeAwareCompare(sourceName(b));
        return cmp ? cmp<0 : a<b;
    });
    cursor=qMax(0,int(shelf.indexOf(keep)));
    if(tv) tv->setAccessibleName(filterLabel(filterId())+" · "+sourceName(shelf.value(cursor))+
                                   " · "+filterLabel(category(shelf.value(cursor))));
}
void changeFilter(int index) {
    if(index<0 || index>=filterIds.size()) return;
    auto before=filterId(), after=filterIds[index];
    if(before==after) return;
    Str old=tv ? shelf.value(cursor) : sources.contains(selected)?selected:picked(selected);
    if(!old.isEmpty()) remembered[before]=old;
    couch["filter"]=after;
    auto keep=remembered.value(after,old);
    QSignalBlocker block(filterBox);
    filterBox->setCurrentIndex(index);
    if(tv) {
        fillShelf(keep);
        couch["last"]=shelf.value(cursor);
        sound("move");
        tv->update();
    } else {
        selected = sources.contains(keep)?keep:games.value(keep).box;
        if(games.contains(keep)) chosen[selected]=keep;
        refresh();
        if(!shown.contains(selected) && !shown.isEmpty()) {
            selected=shown.first();
            refresh();
        }
        setFocus();
    }
    save();
}
void cycleFilter(int step) {
    if (filterIds.size()<2 || (!tv && (trash || hiddenView || sandboxView || pages->currentIndex()!=0))) return;
    int size=filterIds.size();
    changeFilter((filterIds.indexOf(filterId())+size+step)%size);
}
