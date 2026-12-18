if (qEnvironmentVariableIsSet("MIRRORS_CLIENT_TEST")) {
    h.discoverClients();
    auto first = h.sources;
    h.discoverClients();
    if (first != h.sources || first.size() != 3 || !h.boxes.isEmpty())
        qFatal("Local discovery");
    if (h.delegate(J{{"source", "Epic"}, {"target", "abc&runner=bad"}}))
        qFatal("Invalid ID");
#include "roms.inc"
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
