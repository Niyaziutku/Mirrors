if (qEnvironmentVariableIsSet("MIRRORS_CLIENT_TEST")) {
    if (qEnvironmentVariableIsSet("MIRRORS_REOPEN")) {
        h.refresh();
        if (h.sources.size()!=22 || h.emulators.size()!=17) qFatal("Binding persistence");
        h.changeFilter(h.filterIds.indexOf("emu"));
        for(auto widget:h.tiles){
            auto card=static_cast<Tile *>(widget);
            if(h.sources[card->id].toObject()["source"]!="NDS") continue;
            QMouseEvent ev(QEvent::MouseButtonDblClick,QPointF(60,60),QPointF(60,60),
                           Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
            QApplication::sendEvent(card,&ev);
            h.close();
            return;
        }
        qFatal("Double click");
    }
    h.discoverClients();
    auto first = h.sources;
    h.discoverClients();
    if (first != h.sources || first.size() != 3 || !h.boxes.isEmpty())
        qFatal("Local discovery");
    if (h.delegate(J{{"source", "Epic"}, {"target", "abc&runner=bad"}}))
        qFatal("Invalid ID");
#include "roms.inc"
#include "catalog.inc"
    h.enterTV();
    if (h.shelf.size() != 22)
        qFatal("TV imports");
    for (int i = 0; i < h.shelf.size(); i++) {
        h.cursor = i;
        QKeyEvent key(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(h.tv, &key);
    }
    h.leaveTV();
    h.close();
    return;
}
