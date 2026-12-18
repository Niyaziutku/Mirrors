auto romFolder = root + "/test games";
for (Str platform : {"GBA", "Switch"}) {
    auto bin = h.toolPath(platform == "GBA" ? "mgba-qt" : "Ryujinx");
    if (!h.scanRoms(platform, romFolder, bin) || !h.scanRoms(platform, romFolder, bin))
        qFatal("Scan");
    if (h.playRom(platform, root + "/other.gba"))
        qFatal("Out of folder");
}
if (!h.localResource(root + "/dummy.fixture") || h.localResource(root + "/missing.fixture") ||
    h.sources.size() != 5)
    qFatal("Resource checks");
if (h.adapter("PS5") || h.scanRoms("PS5", romFolder, h.toolPath("rpcs3")))
    qFatal("Unknown platform");
QTimer::singleShot(30, &h, [&] {
    auto d = QApplication::activeModalWidget();
    auto systems = d->findChild<QComboBox *>("system");
    systems->setCurrentIndex(systems->findText("PS2", Qt::MatchStartsWith));
    auto page = d->findChild<QStackedWidget *>()->currentWidget();
    page->findChild<QLineEdit *>("folder")->setText(romFolder + "/PS2");
    page->findChild<QPushButton *>("primary")->click();
});
h.emulatorPanel(&h);
if (!h.emulators.contains("PS2"))
    qFatal("System selector");
for (auto &a : h.adapters()) {
    if (a.system == "GBA" || a.system == "Switch")
        continue;
    auto dir = romFolder + "/" + a.system;
    auto exe = h.toolPath(a.binaries.first());
    if (!h.scanRoms(a.system, dir, exe) || !h.scanRoms(a.system, dir, exe))
        qFatal("Adapter scan");
    if (h.scanRoms(a.system, root + "/empty", exe) || h.scanRoms(a.system, dir, h.toolPath("steam")))
        qFatal("Invalid index replacement");
    if (h.playRom(a.system, dir + "/unrelated/eboot.bin") && a.system != "PS4")
        qFatal("Invalid format");
}
if (h.sources.size() != 22)
    qFatal("Title count %lld", static_cast<long long>(h.sources.size()));
