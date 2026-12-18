// One package directory, flat asset names, no symlinks, commands or network resources.
struct Theme {
    Str title = "Mirrors", icon = "◈";
    QColor bg{"#10141D"}, end{"#1F353E"}, fg{"#FFFFFF"}, active{"#81F5CE"}, card{"#202835"};
    bool grid = true;
    int radius = 16;
    QMap<Str, QByteArray> sounds;

    static QByteArray read(int dir, Str name, int limit) {
        static const QRegularExpression safe(R"(\A[A-Za-z0-9_-]+\.(wav|json)\z)");
        if (!safe.match(name).hasMatch())
            return {};
        int fd = openat(dir, name.toUtf8(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
        if (fd < 0)
            return {};
        struct stat info{};
        QByteArray data;
        QFile file;
        if (!fstat(fd, &info) && S_ISREG(info.st_mode) && info.st_nlink == 1 && info.st_size <= limit &&
            file.open(fd, QIODevice::ReadOnly))
            data = file.read(limit);
        file.close();
        ::close(fd);
        return data;
    }
    bool load(Str folder) {
        if (!validId(folder))
            return false;
        int base = ::open((root + "/themes").toUtf8(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        if (base < 0)
            return false;
        int dir = openat(base, folder.toUtf8(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        ::close(base);
        if (dir < 0)
            return false;
        auto cleanup = qScopeGuard([dir] { ::close(dir); });
        auto obj = QJsonDocument::fromJson(read(dir, "manifest.json", 8192)).object();
        const QStringList fields{"version", "name", "icon",   "layout", "background", "horizon", "text",
                                 "accent",  "card", "radius", "move",   "accept",     "back"};
        for (auto k : obj.keys())
            if (!fields.contains(k))
                return false;
        title = obj["name"].toString().simplified();
        icon = obj["icon"].toString();
        radius = obj["radius"].toInt(-1);
        grid = obj["layout"] == "grid";
        if (obj["version"].toInt() != 1 || title.isEmpty() || title.size() > 30 || icon.isEmpty() ||
            icon.size() > 3 || radius < 0 || radius > 40 || (!grid && obj["layout"] != "rail"))
            return false;
        auto color = [&](Str key) {
            auto hex = obj[key].toString();
            return QRegularExpression(R"(\A#[0-9a-fA-F]{6}\z)").match(hex).hasMatch() ? QColor(hex)
                                                                                      : QColor();
        };
        bg = color("background");
        end = color("horizon");
        fg = color("text");
        active = color("accent");
        card = color("card");
        if (!bg.isValid() || !end.isValid() || !fg.isValid() || !active.isValid() || !card.isValid())
            return false;
        for (Str key : {"move", "accept", "back"}) {
            if (!obj.contains(key))
                continue;
            auto name = obj[key].toString();
            if (!name.endsWith(".wav"))
                return false;
            auto data = read(dir, name, 192 * 1024);
            if (!data.startsWith("RIFF") || data.mid(8, 4) != "WAVE")
                return false;
            sounds[key] = data;
        }
        return true;
    }
};

class Lounge : public QWidget {
  public:
    using QWidget::QWidget;
    std::function<void(QPainter &)> paint;
    std::function<void(int)> key;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), Qt::black);
        auto factor = qMin(width() / 1280., height() / 720.);
        p.translate((width() - 1280 * factor) / 2, (height() - 720 * factor) / 2);
        p.scale(factor, factor);
        paint(p);
    }
    void keyPressEvent(QKeyEvent *event) override {
        if (!event->isAutoRepeat() || (event->key() >= Qt::Key_Left && event->key() <= Qt::Key_Down))
            key(event->key());
        event->accept();
    }
};
