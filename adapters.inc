// The adapter table is part of the application, never executable instructions from metadata.
struct Adapter {
    Str system, label;
    QStringList binaries, extensions;
    QStringList args{};
    QStringList bootFiles{};
    Str core{};
};
static const QList<Adapter> &adapters() {
    static const QList<Adapter> list{
        {"GBA", "mGBA", {"mgba-qt", "mgba"}, {"gba"}},
        {"Switch", "Ryujinx", {"Ryujinx", "Ryujinx.Ava"}, {"xci", "nsp"}},
        {"PS1", "DuckStation", {"duckstation-qt", "duckstation"}, {"chd", "cue", "pbp"}, {"-batch"}},
        {"PS2", "PCSX2", {"pcsx2-qt", "pcsx2"}, {"iso", "chd", "cso"}, {"-batch"}},
        {"PS3", "RPCS3", {"rpcs3"}, {}, {}, {"PS3_GAME/USRDIR/EBOOT.BIN", "USRDIR/EBOOT.BIN"}},
        {"NDS", "melonDS", {"melonDS", "melonds"}, {"nds"}},
        {"GameCube", "Dolphin", {"dolphin-emu"}, {"iso", "gcm", "rvz", "gcz"}, {"-e"}},
        {"Wii", "Dolphin", {"dolphin-emu"}, {"iso", "wbfs", "rvz", "gcz"}, {"-e"}},
        {"NES", "RetroArch", {"retroarch"}, {"nes"}, {}, {}, "nestopia"},
        {"SNES", "RetroArch", {"retroarch"}, {"sfc", "smc"}, {}, {}, "snes9x"},
        {"GB", "RetroArch", {"retroarch"}, {"gb"}, {}, {}, "gambatte"},
        {"GBC", "RetroArch", {"retroarch"}, {"gbc"}, {}, {}, "gambatte"},
        {"N64", "RetroArch", {"retroarch"}, {"n64", "v64", "z64"}, {}, {}, "mupen64plus_next"},
        {"Mega Drive", "RetroArch", {"retroarch"}, {"md", "gen"}, {}, {}, "genesis_plus_gx"},
        {"Master System", "RetroArch", {"retroarch"}, {"sms"}, {}, {}, "genesis_plus_gx"},
        {"Game Gear", "RetroArch", {"retroarch"}, {"gg"}, {}, {}, "genesis_plus_gx"},
        {"PS4", "shadPS4 (CLI)", {"shadps4", "shadPS4"}, {}, {"-g"}, {"eboot.bin"}}};
    return list;
}
static const Adapter *adapter(Str platform) {
    for (const auto &a : adapters())
        if (a.system == platform)
            return &a;
    return nullptr;
}
static bool romType(Str platform, Str path) {
    auto a = adapter(platform);
    if (!a)
        return false;
    for (const auto &boot : a->bootFiles)
        if (path.endsWith("/" + boot))
            return true;
    return a->extensions.contains(QFileInfo(path).suffix().toLower());
}
Str coreFile(const Adapter &a) const {
    if (a.core.isEmpty())
        return {};
    Str base = "/usr/lib/libretro/";
#ifdef MIRRORS_TEST
    if (qEnvironmentVariableIsSet("MIRRORS_FIXTURE"))
        base = root + "/tools/";
#endif
    return base + a.core + "_libretro.so";
}
bool coreReady(const Adapter &a) const {
    if (a.core.isEmpty())
        return true;
    QFileInfo f(coreFile(a));
    return f.isFile() && f.isReadable() && !f.isSymLink();
}
bool emulatorBinary(Str platform, Str path) const {
    auto a = adapter(platform);
    QFileInfo f(path);
    if (!a || !f.isAbsolute() || !f.isFile() || !f.isExecutable() || path.contains(QChar::Null))
        return false;
    auto name = f.fileName().toLower();
    if (a->binaries.contains(name, Qt::CaseInsensitive))
        return true;
    if (name.endsWith(".appimage")) {
        name.chop(9);
        for (auto exe : a->binaries)
            if (name == exe.toLower() || name.startsWith(exe.toLower() + "-"))
                return true;
    }
    return false;
}
// Only a direct child ROM or a known boot path immediately inside a selected game
// directory (or one of its children). No arbitrary recursion or symlink traversal.
static bool inCollection(const Adapter &a, Str folder, Str path) {
    if (folder.isEmpty() || folder == "/" || !inside(path, folder) || !romType(a.system, path))
        return false;
    auto rel = path.mid(folder.size() + 1);
    if (a.bootFiles.isEmpty())
        return !rel.contains('/');
    for (const auto &boot : a.bootFiles)
        if (rel == boot || (rel.section('/', 0, 0).size() > 0 && rel.section('/', 1) == boot))
            return true;
    return false;
}
bool scanRoms(Str platform, Str folder, Str program) {
    auto a = adapter(platform);
    if (!a || !emulatorBinary(platform, program) || !coreReady(*a) || !QFileInfo(folder).isDir() ||
        !QFileInfo(folder).isReadable() || !QFileInfo(folder).isAbsolute())
        return false;
    folder = canonical(folder);
    if (folder.isEmpty() || folder == "/")
        return false;
    J found;
    auto take = [&](Str path, Str title) {
        QFileInfo f(path);
        if (!inCollection(*a, folder, path) || !f.isFile() || !f.isReadable() || f.isSymLink() ||
            canonical(path) != path)
            return;
        found[sourceKey(platform, path)] = J{{"source", platform}, {"name", title}, {"target", path}};
    };
    if (a->bootFiles.isEmpty()) {
        QDirIterator files(folder, QDir::Files | QDir::Readable | QDir::NoSymLinks);
        while (files.hasNext()) {
            auto path = files.next();
            take(path, files.fileInfo().completeBaseName());
        }
    } else {
        auto scanGame = [&](Str dir) {
            for (auto boot : a->bootFiles) {
                auto path = dir + "/" + boot;
                if (!QFileInfo(path).isFile())
                    continue;
                auto title = QFileInfo(dir).fileName();
                if (title == "PS3_GAME")
                    title = QFileInfo(dir).dir().dirName();
                take(path, title);
                break;
            }
        };
        scanGame(folder);
        if (found.isEmpty()) {
            QDirIterator dirs(folder, QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
            while (dirs.hasNext())
                scanGame(dirs.next());
        }
    }
    if (found.isEmpty())
        return false; // Wrong system or disconnected drive: retain prior index.
    J next = sources;
    for (auto id : next.keys())
        if (next[id].toObject()["source"] == platform)
            next.remove(id);
    for (auto it = found.constBegin(); it != found.constEnd(); ++it)
        next[it.key()] = it.value();
    sources = next;
    emulators[platform] = J{{"folder", folder}, {"program", program}};
    return true;
}
bool playRom(Str platform, Str path) {
    auto a = adapter(platform);
    auto config = emulators[platform].toObject();
    auto program = config["program"].toString();
    QFileInfo f(path);
    if (!a || !emulatorBinary(platform, program) || !coreReady(*a) ||
        !inCollection(*a, config["folder"].toString(), path) || !f.isFile() || !f.isReadable() ||
        f.isSymLink() || !f.isAbsolute() || canonical(path) != path)
        return false;
    auto args = gameArguments(platform,path,program) + a->args;
    if (!a->core.isEmpty())
        args << "-L" << coreFile(*a);
    return runEmulator(program, args << path);
}
