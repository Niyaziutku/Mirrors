static void fontAt(QPainter &p, int size, int weight = 600) {
    QFont f("Noto Sans");
    f.setPixelSize(size);
    f.setWeight(QFont::Weight(weight));
    p.setFont(f);
}
static void rounded(QPainter &p, QRectF r, qreal rad, QColor color, QColor stroke = Qt::transparent) {
    p.setBrush(color);
    p.setPen(stroke.alpha() ? QPen(stroke, 1.2) : QPen(Qt::NoPen));
    p.drawRoundedRect(r, rad, rad);
}
static void landscape(QPainter &p, int v) {
    static const QColor palette[][5] = {{"#172d46", "#58cfbf", "#f3f2b3", "#245569", "#112c3b"},
                                        {"#382961", "#b37df6", "#ffdaaa", "#604a9a", "#27254d"},
                                        {"#842751", "#ff866b", "#ffdf99", "#a03c52", "#421c40"},
                                        {"#263458", "#669cea", "#fccecf", "#465fb1", "#202753"},
                                        {"#694142", "#e7ac58", "#fff3ac", "#95503d", "#351f30"}};
    auto &c = palette[v % 5];
    QLinearGradient sky(0, 0, 0, 150);
    sky.setColorAt(0, c[0]);
    sky.setColorAt(.64, c[1]);
    sky.setColorAt(1, c[2]);
    p.fillRect(QRect(0, 0, 200, 150), sky);
    p.setPen(Qt::NoPen);
    QRandomGenerator rnd(v + 44);
    for (int i = 0; i < 65; i++)
        p.fillRect(rnd.bounded(200), rnd.bounded(80), 1.3, 1.3, QColor(255, 255, 255, 145));
    p.setBrush(c[2]);
    p.drawEllipse(QPointF(60 + (v % 3) * 38, 64), 30, 30);
    for (int j = 0; j < 3; j++) {
        QPainterPath path;
        path.moveTo(0, 150);
        for (int i = -1; i <= 17; i++)
            path.lineTo(i * 13, 53 + j * 22 + rnd.bounded(32) + 12 * sin(i * .67 + v * .7 + j));
        path.lineTo(200, 150);
        path.closeSubpath();
        auto color = c[j == 0 ? 3 : 4];
        if (j == 1)
            color.setAlpha(150);
        p.fillPath(path, color);
    }
    for (int i = 0; i < 27; i++) {
        int x = rnd.bounded(205);
        int h = rnd.bounded(10, 44) + qAbs(x - 100) / 4;
        p.setBrush(c[4]);
        p.setPen(Qt::NoPen);
        if (v % 2 == 0) {
            for (int f = 0; f < 3; f++)
                p.drawPolygon(QPolygonF{{double(x), 147. - h + f * h * .20},
                                        {x - h * .18, 147. - h * .48 + f * h * .20},
                                        {x + h * .18, 147. - h * .48 + f * h * .20}});
            p.fillRect(x - 1, 135, 3, 16, c[4]);
        } else {
            p.fillRect(x, 150 - h, 14, h, c[4]);
            p.fillRect(x + 3, 144 - h, 2, 7, c[4]);
            for (int u = 0; u < 10; u++)
                p.fillRect(x + rnd.bounded(4) * 3, 153 - h + rnd.bounded(h / 4) * 4, 1.5, 2,
                           QColor(255, 227, 149, 140));
        }
    }
}
static void cartridge(QPainter &p, int v, QPixmap art = {}, bool selected = false, bool hover = false) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath shape;
    shape.moveTo(13, 1);
    shape.lineTo(208, 1);
    shape.lineTo(231, 24);
    shape.lineTo(231, 251);
    shape.quadTo(231, 263, 219, 263);
    shape.lineTo(13, 263);
    shape.quadTo(1, 263, 1, 251);
    shape.lineTo(1, 13);
    shape.quadTo(1, 1, 13, 1);
    QLinearGradient shell(0, 0, 145, 230);
    shell.setColorAt(0, QColor(hover ? "#424d59" : "#38414c"));
    shell.setColorAt(1, QColor("#20252e"));
    p.setBrush(shell);
    p.setPen(QPen(selected ? accent : QColor(hover ? "#7d909a" : "#505864"), selected ? 2.6 : 1));
    p.drawPath(shape);
    for (int k = 0; k < 3; ++k) {
        p.fillRect(18, 10 + k * 4, 182, 2, QColor("#1b212a"));
        p.fillRect(18, 12 + k * 4, 182, 1, QColor("#505967"));
    }
    rounded(p, QRect(13, 29, 206, 156), 9, QColor("#10131a"));
    p.save();
    p.translate(16, 32);
    QPainterPath clip;
    clip.addRoundedRect(0, 0, 200, 150, 7, 7);
    p.setClipPath(clip);
    if (art.isNull())
        landscape(p, v);
    else {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        // Show the whole cover. A soft, dark copy of it fills the space beside a tall or wide one.
        auto cover = [&](QPixmap pix) {
            auto size = pix.size().scaled(200, 150, Qt::KeepAspectRatioByExpanding);
            p.drawPixmap(QRect((200 - size.width()) / 2, (150 - size.height()) / 2, size.width(), size.height()), pix);
        };
        qreal shape = qreal(art.width()) / art.height();
        if (shape > 1.2 && shape < 1.55) cover(art);
        else {
            cover(art.scaled(10, 10, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
                      .scaled(200, 200, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
            p.fillRect(0, 0, 200, 150, QColor(12, 15, 21, 120));
            auto size = art.size().scaled(200, 150, Qt::KeepAspectRatio);
            p.drawPixmap(QRect((200 - size.width()) / 2, (150 - size.height()) / 2, size.width(), size.height()), art);
        }
    }
    p.restore();
    for (auto x : {12, 219}) {
        rounded(p, QRectF(x - 3, 248, 6, 6), 3, QColor("#13171e"), QColor("#525866"));
        p.fillRect(x - 2, 251, 4, 1, QColor("#525866"));
    }
    rounded(p, QRect(74, 249, 84, 14), 3, QColor("#10151b"));
    for (int k = 0; k < 12; k++)
        p.fillRect(80 + k * 6, 253, 4, 10, QColor("#bf9358"));
    p.restore();
}
class Poster : public QWidget {
  public:
    Poster() {
        setFixedHeight(218);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width() / 2, 105);
        QRadialGradient g(0, 5, 245);
        QColor a = accent;
        a.setAlpha(32);
        g.setColorAt(0, a);
        a.setAlpha(0);
        g.setColorAt(1, a);
        p.fillRect(QRect(-255, -110, 510, 230), g);
        for (int i = -16; i <= 16; i++)
            for (int j = -6; j <= 6; j++)
                if (abs(i) + abs(j) < 18)
                    p.fillRect(i * 16, j * 16, 1, 1, QColor("#39404a"));
        for (int i : {-1, 1, 0}) {
            p.save();
            p.translate(i * 92, i ? 13 : -2);
            p.rotate(i * 17);
            p.scale(i ? .58 : .69, i ? .58 : .69);
            p.translate(-116, -132);
            cartridge(p, i == -1 ? 1 : i ? 2 : 0, {}, !i, false);
            for (int j = 0; j < 3; j++)
                p.fillRect(20, 200 + 10 * j, j % 2 ? 89 : 127, 4, QColor("#495563"));
            p.setPen(Qt::NoPen);
            p.setBrush(i ? QColor("#758192") : accent);
            p.drawPolygon(QPolygonF{{185, 199}, {185, 222}, {204, 210}});
            p.restore();
        }
    }
};
// Marks a game whose Linux build is installed.
static void penguin(QPainter &p, QRectF r) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    rounded(p, r, r.width() * .3, QColor(14, 18, 25, 230));
    p.translate(r.topLeft());
    p.scale(r.width() / 28., r.height() / 28.);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ffb52e"));
    p.drawEllipse(QRectF(6.6, 21.2, 7, 3.6));
    p.drawEllipse(QRectF(14.4, 21.2, 7, 3.6));
    p.setBrush(QColor("#3b4654"));
    p.drawEllipse(QRectF(6.2, 10.5, 15.6, 13));
    p.drawEllipse(QRectF(8.7, 3.2, 10.6, 11.5));
    p.setBrush(Qt::white);
    p.drawEllipse(QRectF(8.8, 12.4, 10.4, 10.4));
    p.drawEllipse(QRectF(10.2, 6.2, 3.7, 4.4));
    p.drawEllipse(QRectF(14.1, 6.2, 3.7, 4.4));
    p.setBrush(QColor("#10151b"));
    p.drawEllipse(QRectF(11.8, 7.7, 1.8, 2.1));
    p.drawEllipse(QRectF(14.4, 7.7, 1.8, 2.1));
    p.setBrush(QColor("#ffb52e"));
    p.drawPolygon(QPolygonF{{11.3, 10.4}, {16.7, 10.4}, {14, 13.4}});
    p.restore();
}
static const char *dragType = "application/x-mirrors-game";
class PrefixHeader : public QPushButton {
  public:
    std::function<void(Str)> receive;
    std::function<void(QStringList)> addFiles;
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (e->mimeData()->hasFormat(dragType) || !filesOf(e->mimeData()).isEmpty()) {
            e->acceptProposedAction();
            setDown(true);
        }
    }
    void dragLeaveEvent(QDragLeaveEvent *) override { setDown(false); }
    void dropEvent(QDropEvent *e) override {
        setDown(false);
        auto id = Str::fromUtf8(e->mimeData()->data(dragType));
        if (!id.isEmpty()) {
            e->acceptProposedAction();
            receive(id);
        } else {
            e->setDropAction(Qt::CopyAction);
            e->accept();
            addFiles(filesOf(e->mimeData()));
        }
    }
};
class Tile : public QWidget {
  public:
    Str b, id, title, subtitle, badge, origin;
    bool delegated=false, movable=false, native=false;
    QPixmap art;
    bool current = false, hover = false, active = false, dragging = false;
    QPoint start;
    std::function<void()> pick, action, menu;
    std::function<void(Str)> dropped;
    std::function<void(QStringList)> external;
    Tile() {
        setFixedSize(232, 264);
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
        setAcceptDrops(true);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto code = QCryptographicHash::hash(b.toUtf8(), QCryptographicHash::Md5);
        cartridge(p, quint8(code[0]) % 5, art, current || dragging, hover);
        if (!origin.isEmpty()) {
            fontAt(p,11,750);
            auto w=p.fontMetrics().horizontalAdvance(origin)+14;
            rounded(p,QRect(208-w,41,w,23),6,QColor(14,18,25,230));
            p.setPen(Qt::white);
            p.drawText(QRect(208-w,41,w,23),Qt::AlignCenter,origin);
        }
        if (native) penguin(p, QRectF(22, 150, 28, 28));
        if (!badge.isEmpty()) {
            fontAt(p, 11, 750);
            auto w = p.fontMetrics().horizontalAdvance(badge) + 20;
            rounded(p, QRect(24, 41, w, 24), 6, QColor(14, 18, 25, 223));
            p.setPen(active ? accent : QColor("white"));
            p.drawText(QRect(24, 41, w, 24), Qt::AlignCenter, badge);
        }
        if (!id.isEmpty()) {
            rounded(p, QRect(178, 195, 37, 37), 10,
                    hover || current || active ? accent : QColor("#3c4855"));
            p.setBrush(hover || current || active ? QColor("#102127") : QColor("#eef2ff"));
            p.setPen(Qt::NoPen);
            if (active)
                p.drawRoundedRect(QRect(191, 208, 12, 12), 2, 2);
            else
                p.drawPolygon(QPolygonF{{192, 205}, {192, 222}, {205, 213}});
        }
        auto w = id.isEmpty() ? 193 : 155;
        p.setPen(QColor("#f5f6fa"));
        fontAt(p, 16, 750);
        p.drawText(17, 209, p.fontMetrics().elidedText(title, Qt::ElideRight, w));
        p.setPen(QColor("#adb9c5"));
        fontAt(p, 12, 500);
        p.drawText(17, 230, p.fontMetrics().elidedText(subtitle, Qt::ElideRight, w));
    }
    void enterEvent(QEnterEvent *) override {
        hover = true;
        update();
    }
    void leaveEvent(QEvent *) override {
        hover = false;
        update();
    }
    void mousePressEvent(QMouseEvent *e) override {
        start = e->pos();
        if (e->button() == Qt::RightButton && menu)
            menu();
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if(delegated && e->button()==Qt::LeftButton && !QRect(172,188,52,52).contains(e->pos())) action();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton || (e->pos() - start).manhattanLength() > 10)
            return;
        if (!id.isEmpty() && QRect(172, 188, 52, 52).contains(e->pos()))
            action();
        else
            pick();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if ((delegated && !movable) || id.isEmpty() || !(e->buttons() & Qt::LeftButton) ||
            (e->pos() - start).manhattanLength() < QApplication::startDragDistance())
            return;
        auto drag = new QDrag(this);
        auto data = new QMimeData;
        data->setData(dragType, id.toUtf8());
        drag->setMimeData(data);
        drag->setPixmap(grab().scaledToWidth(126, Qt::SmoothTransformation));
        drag->exec(Qt::MoveAction);
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (e->mimeData()->hasFormat(dragType) || !filesOf(e->mimeData()).isEmpty()) {
            dragging = true;
            e->acceptProposedAction();
            update();
        }
    }
    void dragLeaveEvent(QDragLeaveEvent *) override {
        dragging = false;
        update();
    }
    void dropEvent(QDropEvent *e) override {
        dragging = false;
        update();
        auto data = e->mimeData();
        auto v = Str::fromUtf8(data->data(dragType));
        if (!v.isEmpty()) {
            e->acceptProposedAction();
            dropped(v);
        } else {
            e->setDropAction(Qt::CopyAction);
            e->accept();
            external(filesOf(data));
        }
    }
};
