auto romFolder = root + "/test games";
for (Str platform : {"GBA", "Switch"}) {
    auto bin = h.toolPath(platform=="GBA" ? "mgba-qt" : "Ryujinx");
    if (!h.scanRoms(platform,romFolder,bin) || !h.scanRoms(platform,romFolder,bin))
        qFatal("Scan");
    if (h.playRom(platform,root+"/other.gba")) qFatal("Out of folder");
}
if (!h.localResource(root+"/dummy.fixture") || h.localResource(root+"/missing.fixture") ||
    h.sources.size()!=5) qFatal("Resource checks");
