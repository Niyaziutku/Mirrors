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
    if (h.shelf.size() != 5)
        qFatal("TV imports");
    for (auto id : h.shelf)
        h.playTitle(id);
    h.leaveTV();
    h.close();
    return;
}
