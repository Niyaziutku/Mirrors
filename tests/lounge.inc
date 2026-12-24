if (qEnvironmentVariableIsSet("MIRRORS_TV_TEST")) {
    h.enterTV();
#include "controls.inc"
    auto press = [&](int key) {
        QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
        QApplication::sendEvent(h.tv, &event);
    };
    if (h.skin.title != "Drift" || h.shelf.size() != 6)
        qFatal("TV start");
    // Visiting fullscreen without choosing a theme must leave the desktop colors alone.
    if (h.savedCouch().contains("theme")) qFatal("Fallback theme saved");
    h.leaveTV();
    if (h.couch.contains("theme") || h.skin.title != "Mirrors") qFatal("Fallback theme leaked to desktop");
    h.enterTV();
    if (h.skin.title != "Drift") qFatal("Fallback theme");
    press(Qt::Key_Right);
    auto last = h.shelf[h.cursor];
    shot("rail");
    press(Qt::Key_F2);
    press(Qt::Key_Right);
    if (h.skin.title != "Pop" || !h.skin.grid || !h.audio)
        qFatal("Theme preview or dummy audio");
    press(Qt::Key_Escape);
    if (h.skin.title != "Drift")
        qFatal("Cancel preview");
    press(Qt::Key_F2);
    press(Qt::Key_Right);
    for (int i = 0; i < 5; i++)
        press(Qt::Key_Down);
    press(Qt::Key_Return);
    shot("grid");
    press(Qt::Key_Escape);
    if (h.tv || h.selected != h.games[last].box)
        qFatal("Desktop selection");
    h.enterTV();
    if (h.shelf[h.cursor] != last || h.skin.title != "Pop")
        qFatal("TV persisted");
    if (h.themeSelect("Bad") || h.skin.title != "Pop" || Theme{}.load("../Drift"))
        qFatal("Theme isolation");
    h.leaveTV();
#include "mods.inc"
    fprintf(stderr,
            "PASS TV keyboard, 2 layouts, preview/cancel, SDL dummy audio, selection, symlink/traversal\n");
}
