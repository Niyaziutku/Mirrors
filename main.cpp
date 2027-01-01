#include <unistd.h>
#include <csignal>
#include <fcntl.h>
#include <QtWidgets>
#include <QtNetwork>
#include <KGlobalAccel>
#include <SDL3/SDL.h>
#include <sys/stat.h>
#include <functional>
#include <algorithm>
using namespace std::chrono_literals;
using Str = QString;
using J = QJsonObject;
using Fn = std::function<void()>;
static Str root;
#include <array>
#include "languages.inc"
static QColor accent("#65e2c0");
static Str uid() { return QUuid::createUuid().toString(QUuid::Id128).left(14); }
static Str pref(Str id) { return root + "/prefixes/" + id; }
static Str coverFile(Str id) { return root + "/art/" + id + ".jpg"; }
static bool validId(const Str &v) {
    static QRegularExpression rx("^[a-zA-Z0-9_-]{1,80}$");
    return rx.match(v).hasMatch();
}
static Str canonical(Str p) { return QFileInfo(p).canonicalFilePath(); }
static bool inside(Str p, Str dir) { return !dir.isEmpty() && p.startsWith(dir + "/"); }
static Str timeLabel(qint64 s) {
    if (s < 60)
        return Str::number(s) + t(" sn", " sec");
    return (s >= 3600 ? Str::number(s / 3600) + t(" sa ", " h ") : "") + Str::number((s / 60) % 60) +
           t(" dk", " min");
}
static Str searchKey(Str text) {
    text.remove(QChar(0x2122));
    text = text.normalized(Str::NormalizationForm_KD).toCaseFolded();
    text.replace(QChar(0x131), 'i');
    static const QRegularExpression separators("[^\\p{L}\\p{N}]");
    return text.remove(separators);
}
static Str titleFor(Str file) {
    Str n = QFileInfo(file).completeBaseName();
    n.remove(QRegularExpression("(?i)[-_. ]+(win(32|64)|x64|x86)([-_. ]+shipping)?$"));
    n.replace('_', ' ');
    return n.simplified().left(90);
}
static Str slug(Str name) {
    name = name.toLower()
               .normalized(Str::NormalizationForm_D)
               .remove(QRegularExpression("\\p{Mn}"))
               .replace("ı", "i");
    name.replace(QRegularExpression("[^a-z0-9]+"), "-");
    return name.left(38) + "-" + uid().left(10);
}
static QStringList filesOf(const QMimeData *data) {
    QStringList list;
    for (auto u : data->urls())
        if (u.isLocalFile() && QFileInfo::exists(u.toLocalFile()))
            list << QDir::cleanPath(u.toLocalFile());
    return list;
}
static void reveal(Str path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); }
static QPushButton *button(Str name, Fn fn, Str style = "") {
    auto b = new QPushButton(name);
    b->setObjectName(style);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoDefault(false);
    QObject::connect(b, &QPushButton::clicked, b, [fn]() { fn(); });
    return b;
}
static QLabel *label(Str text, Str style = "") {
    auto l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(style);
    return l;
}
static QCheckBox *check(Str text, bool val) {
    auto c = new QCheckBox(text);
    c->setChecked(val);
    return c;
}
static QHBoxLayout *line() {
    auto x = new QHBoxLayout;
    x->setSpacing(9);
    x->setContentsMargins(0, 0, 0, 0);
    return x;
}
static QVBoxLayout *vbox(QWidget *parent, int m = 20) {
    auto b = new QVBoxLayout(parent);
    b->setContentsMargins(m, m, m, m);
    b->setSpacing(12);
    return b;
}
static QIcon ico(Str name) {
    QPixmap px(48, 48);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2, 2);
    p.setPen(QPen(QColor("#d8e1e9"), 1.85, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (name == "settings-configure") {
        p.translate(12, 12);
        p.drawEllipse(QPointF(), 3.2, 3.2);
        p.drawEllipse(QPointF(), 7.65, 7.65);
        for (int j = 0; j < 8; j++) {
            p.drawLine(QPointF(0, -7.8), QPointF(0, -10.2));
            p.rotate(45);
        }
    } else if (name == "hidden") {
        QPainterPath path;
        path.moveTo(2,12);
        path.cubicTo(7,3,17,3,22,12);
        path.cubicTo(17,21,7,21,2,12);
        p.drawPath(path);
        p.drawEllipse(QPointF(12,12),3,3);
        p.drawLine(3,3,21,21);
    } else if (name == "search") {
        p.drawEllipse(QPointF(10, 10), 6.7, 6.7);
        p.drawLine(15, 15, 21, 21);
    } else if (name == "gamepad") {
        p.drawRoundedRect(QRect(2,6,20,13),5,5);
        p.drawLine(5,12,11,12); p.drawLine(8,9,8,15);
        p.drawPoint(15,14); p.drawPoint(18,11);
    } else if (name == "people") {
        p.drawEllipse(QPointF(9,8),3.5,3.5);
        p.drawArc(QRectF(2,14,14,12),0,180*16);
        p.drawArc(QRectF(12,5,7,7),-80*16,160*16);
        p.drawArc(QRectF(12,14,10,12),0,80*16);
    } else if (name == "layers") {
        p.drawPolygon(QPolygon({{2,8},{12,3},{22,8},{12,13}}));
        for(int y:{12,16}) { p.drawLine(2,y,12,y+5);p.drawLine(12,y+5,22,y); }
    } else if (name == "shield") {
        QPainterPath path;
        path.moveTo(12,2.5);
        path.lineTo(20,5.5);
        path.cubicTo(20.5,14,17,19,12,21.5);
        path.cubicTo(7,19,3.5,14,4,5.5);
        path.closeSubpath();
        p.drawPath(path);
    } else if (name == "plugin") {
        p.drawLine(8,3,8,9);p.drawLine(16,3,16,9);
        p.drawRoundedRect(QRectF(5,9,14,9),3,3);p.drawLine(12,18,12,22);
    } else if (name == "sources") {
        p.drawRoundedRect(QRectF(3,4,18,7),2,2);p.drawRoundedRect(QRectF(3,14,18,7),2,2);
        p.drawPoint(7,7);p.drawPoint(7,17);
    } else if (name == "view-grid") {
        for (auto x : {3, 14})
            for (auto y : {3, 14})
                p.drawRoundedRect(QRect(x, y, 7, 7), 1, 1);
    } else {
        p.drawLine(3, 6, 21, 6);
        p.drawLine(9, 3, 15, 3);
        p.drawLine(5, 7, 7, 21);
        p.drawLine(7, 21, 17, 21);
        p.drawLine(17, 21, 19, 7);
        p.drawLine(10, 10, 10, 17);
        p.drawLine(14, 10, 14, 17);
    }
    p.end();
    return QIcon(px);
}
static QPixmap scaledArt(Str path, QSize s) {
    QImageReader r(path);
    auto size = r.size();
    if (!size.isValid() || size.width() > 18000 || size.height() > 18000)
        return {};
    r.setAutoTransform(true);
    r.setScaledSize(size.scaled(s, Qt::KeepAspectRatioByExpanding));
    return QPixmap::fromImage(r.read());
}
struct Box {
    Str id, name, runner;
    bool trash = false;
    J defaults{};
    bool hidden = false;
    J sandbox{}; // mode "on" or "off", net, sound, made. Empty follows the general setting.
};
struct Game {
    Str id, name, file, box, hot;
    qint64 seconds = 0, last = 0;
    J launchOptions{};
};
struct Session {
    QProcess *proc;
    Str box, unit;
    QElapsedTimer clock;
    bool stopping = false;
    Str sandbox{};
    qint64 carry = 0; // milliseconds not yet credited as whole seconds
    qint64 credit() {
        carry += clock.restart();
        auto whole = carry / 1000;
        carry %= 1000;
        return whole;
    }
};
#include "art.h"
#include "theme.inc"
#include "client.h"
class Hub : public QWidget {
  public:
    QMap<Str, Box> boxes;
    QMap<Str, Game> games;
    QMap<Str, Session> jobs;
    QMap<Str, QAction *> bindings;
    QMap<Str, Str> chosen;
    J settings, profiles;
    Str selected, query;
    bool trash = false, hiddenView = false, sandboxView = false, closing = false;
    int sortBy = 0, cols = 0;
    QVBoxLayout *base;
    QScrollArea *scroll = nullptr;
    QLabel *message = nullptr;
    QTimer messageTimer, gameTimer, padTimer;
    QLineEdit *search = nullptr;
    QSystemTrayIcon *tray = nullptr;
    SDL_Gamepad *pad = nullptr;
    bool sdlReady = false;
    QElapsedTimer padClock;
    QList<QWidget *> tiles;
    QStringList shown;
    QSet<Str> loadingCovers;
    QProcess *installer = nullptr;
    bool testing = qEnvironmentVariableIsSet("MIRRORS_QA");
    Hub() {
        setObjectName("hub");
        setWindowTitle("Mirrors");
        setAcceptDrops(true);
        resize(1120, 750);
        setMinimumSize(820, 585);
        QDir d(root);
        for (auto sub : {"prefixes", "logs", "art", "runners", "data", "cache", "config", "state", "games"})
            d.mkpath(sub);
#ifdef MIRRORS_TEST
        testing |= qEnvironmentVariableIsSet("MIRRORS_FIXTURE");
#endif
        load();
        keepFeatures();
        cleanSandbox(); // left over from a crash
        base = vbox(this, 0);
        base->setSpacing(0);
        if (!testing && QSystemTrayIcon::isSystemTrayAvailable()) {
            tray = new QSystemTrayIcon(windowIcon(), this);
            connect(tray, &QSystemTrayIcon::activated, this, [this](auto r) {
                if (r == QSystemTrayIcon::Trigger)
                    toggle();
            });
            tray->show();
        }
        build();
        hotkeys();
        setupGamepad();
        new QShortcut(QKeySequence(Qt::Key_F11), this, [this] { enterTV(); });
        connect(&messageTimer, &QTimer::timeout, this, [this] {
            if (message)
                message->hide();
        });
        connect(&gameTimer, &QTimer::timeout, this, [this] {
            if (!jobs.isEmpty()) {
                tick();
                save();
                refresh();
            }
        });
        gameTimer.start(30000);
        connect(&padTimer, &QTimer::timeout, this, [this] { pollPad(); });
    }
    ~Hub() {
        if (audio) { SDL_DestroyAudioStream(audio); SDL_QuitSubSystem(SDL_INIT_AUDIO); }
        if (pad)
            SDL_CloseGamepad(pad);
        if (sdlReady)
            SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    }
    bool flag(Str k, bool def = false) const { return settings.value(k).toBool(def); }
    Str opt(Str k, Str def = {}) const { return settings.value(k).toString(def); }
    QStringList runners() const {
        QDir d(root + "/runners");
        QStringList l;
        for (auto n : d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed))
            if (QFileInfo(d.filePath(n + "/proton")).isExecutable() &&
                canonical(d.filePath(n)) == d.filePath(n))
                l << n;
        return l + steamRunners().keys();
    }
    // Protons installed by Steam are used in place, never copied or changed.
    mutable QMap<Str, Str> steamTools;
    mutable QElapsedTimer steamToolsAge;
    QMap<Str, Str> steamRunners() const {
        if (steamToolsAge.isValid() && steamToolsAge.elapsed() < 5000) return steamTools;
        steamToolsAge.start();
        steamTools.clear();
        if (testing && !qEnvironmentVariableIsSet("MIRRORS_STEAM_UI")) return steamTools;
        QStringList homes, tools;
        for (auto dir : {"/.local/share/Steam", "/.steam/steam"})
            if (auto base = canonical(QDir::homePath() + dir); !base.isEmpty() && !homes.contains(base)) homes << base;
        for (auto &base : homes) {
            QStringList apps{base + "/steamapps"};
            static const QRegularExpression path(R"v("path"\s+"(/[^"\r\n]+)")v");
            auto found = path.globalMatch(QString::fromUtf8(metadata(apps[0] + "/libraryfolders.vdf")));
            while (found.hasNext()) apps << found.next().captured(1) + "/steamapps";
            for (auto &folder : apps)
                for (auto &n : QDir(folder + "/common").entryList({"Proton*"}, QDir::Dirs)) tools << folder + "/common/" + n;
            for (auto &n : QDir(base + "/compatibilitytools.d").entryList(QDir::Dirs | QDir::NoDotAndDotDot))
                tools << base + "/compatibilitytools.d/" + n;
        }
        if (!testing)
            for (auto &n : QDir("/usr/share/steam/compatibilitytools.d").entryList(QDir::Dirs | QDir::NoDotAndDotDot))
                tools << "/usr/share/steam/compatibilitytools.d/" + n;
        QSet<Str> seen;
        for (auto &tool : tools) {
            auto real = canonical(tool);
            if (real.isEmpty() || seen.contains(real) || inside(real, root) || !QFileInfo(real + "/proton").isExecutable()) continue;
            seen.insert(real);
            auto name = "Steam · " + QFileInfo(tool).fileName();
            if (steamTools.contains(name)) name += " · 2";
            steamTools.insert(name, real);
        }
        return steamTools;
    }
    Str runnerPath(Str name) const {
        auto local = root + "/runners/" + name;
        if (steamRunners().contains(name)) return steamRunners()[name];
        return !name.isEmpty() && runners().contains(name) ? local : Str();
    }
    Str standard() const {
        auto r = runners();
        auto v = opt("default");
        if (r.contains(v))
            return v;
        for (auto n : r)
            if (n.startsWith("CachyOS"))
                return n;
        return r.value(0);
    }
    QStringList members(Str b) const {
        QStringList l;
        for (auto &g : games)
            if (g.box == b)
                l << g.id;
        std::sort(l.begin(), l.end(), [this](auto a, auto b) {
            return games.value(a).name.localeAwareCompare(games.value(b).name) < 0;
        });
        return l;
    }
    Str picked(Str b) {
        auto l = members(b);
        return l.contains(chosen.value(b)) ? chosen.value(b) : l.value(0);
    }
    QSet<Str> deleting;
    bool busy(Str b) const {
        if (deleting.contains(b) || filling.contains(b)) return true;
        for (auto &j : jobs)
            if (j.box == b)
                return true;
        return false;
    }
    void load() {
        QFile f(root + "/library.json");
        if (!f.exists())
            return;
        if (!f.open(QIODevice::ReadOnly))
            throw std::runtime_error("library.json");
        auto db = QJsonDocument::fromJson(f.readAll()).object();
        if (db["format"].toInt() != 1)
            throw std::runtime_error("Invalid library.json");
        for (auto name : {"settings", "couch", "sources", "emulators", "controls", "profiles", "gamePrefs"})
            if (db.contains(name) && !db.value(name).isObject())
                throw std::runtime_error("Invalid library settings");
        settings = db.value("settings").toObject();
        couch = db.value("couch").toObject();
        sources = db.value("sources").toObject();
        gamePrefs=db.value("gamePrefs").toObject();
        emulators = db.value("emulators").toObject();
        controls = db.value("controls").toObject();
        for (auto it = sources.constBegin(); it != sources.constEnd(); ++it) {
            auto entry = it.value().toObject();
            auto platform = entry["source"].toString(), target = entry["target"].toString();
            if (it.key() != sourceKey(platform, target) ||
                (clientArgs(platform, target).isEmpty() && !(platform == "Wine" && validWine(entry)) &&
                 (!QFileInfo(target).isAbsolute() || !romType(platform, target))))
                throw std::runtime_error("Invalid source record");
        }
        if (!db["boxes"].isArray() || !db["games"].isArray())
            throw std::runtime_error("Invalid library collections");
        profiles = db.value("profiles").toObject();
        for (auto it = profiles.constBegin(); it != profiles.constEnd(); ++it)
            readOptions(it.value());
        for (auto v : db.value("boxes").toArray()) {
            J o = v.toObject();
            Box b{o["id"].toString(), o["name"].toString(), o["runner"].toString(), o["trash"].toBool()};
            b.hidden = o["hidden"].toBool();
            b.sandbox = o.value("sandbox").toObject();
            b.defaults = readOptions(o.value("defaults"));
            if (!validId(b.id) || boxes.contains(b.id))
                throw std::runtime_error("Invalid prefix");
            boxes.insert(b.id, b);
        }
        for (auto v : db.value("games").toArray()) {
            J o = v.toObject();
            Game g{o["id"].toString(),  o["name"].toString(),     o["file"].toString(), o["box"].toString(),
                   o["hot"].toString(), o["seconds"].toInteger(), o["last"].toInteger()};
            g.launchOptions = readOptions(o.value("launch"));
            // Older versions stored an untouched form as an override.
            if (compact(g.launchOptions).isEmpty() && boxes.value(g.box).defaults.isEmpty()) g.launchOptions = {};
            if (!validId(g.id) || games.contains(g.id) || !boxes.contains(g.box) ||
                !QFileInfo(g.file).isAbsolute() || !g.file.endsWith(".exe", Qt::CaseInsensitive) ||
                g.file.contains(QChar::Null))
                throw std::runtime_error("Invalid game");
            games.insert(g.id, g);
        }
    }
    bool save() {
        QJsonArray bs, gs;
        for (auto &b : boxes)
            bs.append(J{{"id", b.id}, {"name", b.name}, {"runner", b.runner}, {"trash", b.trash},
                        {"defaults", b.defaults}, {"hidden", b.hidden}, {"sandbox", b.sandbox}});
        for (auto &g : games)
            gs.append(J{{"id", g.id},
                        {"name", g.name},
                        {"file", g.file},
                        {"box", g.box},
                        {"hot", g.hot},
                        {"seconds", g.seconds},
                        {"last", g.last},
                        {"launch", g.launchOptions}});
        auto bytes =
            QJsonDocument(J{{"format", 1}, {"settings", settings}, {"profiles", profiles},
                            {"sources", sources}, {"emulators", emulators}, {"gamePrefs",gamePrefs}, {"controls", controls},
                            {"couch", savedCouch()}, {"boxes", bs}, {"games", gs}}).toJson();
        QSaveFile f(root + "/library.json");
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit()) {
            error(t("Kütüphane kaydedilemedi.", "Failed to save library."));
            return false;
        }
        return true;
    }
    void error(Str msg) {
        QMessageBox box(QMessageBox::Warning, "Mirrors", msg, QMessageBox::Ok, this);
        box.setTextFormat(Qt::PlainText);
        box.exec();
    }
    bool confirm(Str title, Str msg, Str action) {
        QMessageBox box(QMessageBox::Question, title, msg, QMessageBox::NoButton, this);
        box.setTextFormat(Qt::PlainText);
        auto yes = box.addButton(action, QMessageBox::AcceptRole);
        auto no = box.addButton(t("Vazgeç", "Cancel"), QMessageBox::RejectRole);
        box.setDefaultButton(no);
        box.exec();
        return box.clickedButton() == yes;
    }
    void note(Str msg) {
        if (!message)
            return;
        message->setText(msg);
        message->show();
        messageTimer.start(6000);
    }
    void front() {
        if (isMinimized())
            showNormal();
        else
            show();
        raise();
        activateWindow();
    }
    void toggle() {
        if (QApplication::activeModalWidget())
            return;
        if (isVisible() && !isMinimized()) {
            if (tray)
                hide();
            else
                showMinimized();
        } else
            front();
    }
    void commit() {
        save();
        refresh();
    }
    void tick() {
        for (auto it = jobs.begin(); it != jobs.end(); ++it)
            if (games.contains(it.key())) {
                games[it.key()].seconds += it->credit();
            }
    }
#include "sources.inc"
#include "launchers.inc"
#include "adapters.inc"
#include "emulators.inc"
#include "controls.inc"
#include "lounge.inc"
#include "profiles.inc"
#include "sandbox.inc"
#include "engine.inc"
#include "files.inc"
#include "friend.inc"
#include "plugins.inc"
#include "translation.inc"
#include "library.inc"
#include "settings.inc"
#include "filters.inc"
#include "mods.inc"
#include "installs.inc"
#include "systems.inc"
#include "ui.inc"
};
#include "entry.inc"
