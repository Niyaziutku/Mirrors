Lounge *tv = nullptr;
Theme skin;
J couch;
QStringList themeIds, shelf;
int cursor = 0, panel = -1;
bool wasMax = false, held = false;
// Fullscreen falls back to Drift until a theme is chosen. That fallback is never saved.
bool fallbackTheme = false;
J savedCouch() const {
    auto state = panel >= 0 ? preview : couch;
    if (fallbackTheme) state.remove("theme");
    return state;
}
QPointer<QWidget> oldFocus;
SDL_AudioStream *audio = nullptr;

void sound(Str event) {
    if (couch["mute"].toBool() || !skin.sounds.contains(event))
        return;
    auto data = skin.sounds.value(event);
    // Bound decoding to uncompressed mono 16-bit little-endian PCM.
    auto u32 = [&](int offset) { return qFromLittleEndian<quint32>(data.data() + offset); };
    if (data.size() < 44 || data.mid(12, 4) != "fmt " || u32(16) != 16 || u32(20) != 0x10001 ||
        u32(24) != 22050 || u32(32) != 0x100002)
        return;
    for (int i = 36; i <= data.size() - 8;) {
        auto n = u32(i + 4);
        if (n > data.size() - i - 8)
            return;
        if (data.mid(i, 4) == "data") {
            if (!audio && SDL_InitSubSystem(SDL_INIT_AUDIO)) {
                SDL_AudioSpec spec{SDL_AUDIO_S16LE, 1, 22050};
                audio =
                    SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
                if (audio)
                    SDL_ResumeAudioStreamDevice(audio);
                else
                    SDL_QuitSubSystem(SDL_INIT_AUDIO);
            }
            if (audio) {
                SDL_ClearAudioStream(audio);
                SDL_SetAudioStreamGain(audio, qBound(0, couch["volume"].toInt(40), 100) / 100.f);
                SDL_PutAudioStreamData(audio, data.constData() + i + 8, int(n));
            }
            return;
        }
        i += 8 + n + (n & 1);
    }
}
bool themeSelect(Str folder) {
    Theme next;
    if (!folder.isEmpty() && !next.load(folder)) return false;
    skin=next;
    couch["theme"]=folder;
    return true;
}
void paintLounge(QPainter &p) {
    QLinearGradient bg(0, 0, 1180, 730);
    bg.setColorAt(0, skin.bg);
    bg.setColorAt(1, skin.end);
    p.fillRect(QRect(0, 0, 1280, 720), bg);
    auto write = [&](int x, int y, int width, int size, Str s, QColor c, int weight = 600) {
        fontAt(p, size, weight);
        p.setPen(c);
        p.drawText(QRect(x, y, width, size + 20), Qt::AlignVCenter | Qt::AlignLeft,
                   p.fontMetrics().elidedText(s, Qt::ElideRight, width));
    };
    if (!skin.grid) {
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < 14; i++) {
            QPainterPath wave;
            wave.moveTo(-10, 220 + i * 6);
            wave.cubicTo(400, 60 + i * 20, 760, 740 - i * 30, 1290, 250 + i * 5);
            QColor line = skin.active;
            line.setAlpha(30);
            p.setPen(QPen(line, 1.5));
            p.drawPath(wave);
        }
    }
    write(58, 30, 400, 32, skin.icon + "  Mirrors", skin.active, 800);
    if (filterIds.size()>1) write(424,34,450,22,"LB   ‹   "+filterLabel(filterId())+"   ›   RB",skin.active);
    write(895, 34, 320, 22,
          skin.title + "    /    " + Str::number(shelf.isEmpty() ? 0 : cursor + 1) + "  ·  " +
              Str::number(shelf.size()),
          skin.fg);
    int first = skin.grid ? cursor / 8 * 8 : qMax(0, cursor - 1);
    auto selectedId = shelf.value(cursor);
    if (shelf.isEmpty())
        write(60, 300, 1100, 36, t("Masaüstünden oyun ekle", "Add a game from the desktop"), skin.fg);
    else {
        auto item = games.value(selectedId);
        write(60, 92, 940, 38, sourceName(selectedId), skin.fg, 800);
        write(60, 148, 1090, 21,
              sources.contains(selectedId) ? sources[selectedId].toObject()["source"].toString() : boxes.value(item.box).runner + "   ·   " + timeLabel(item.seconds) +
                  (jobs.contains(selectedId) ? t("  ·  Çalışıyor", "  ·  Running") : ""),
              skin.active);
    }
    for (int i = first; i < qMin(int(shelf.size()), first + (skin.grid ? 8 : 5)); ++i) {
        auto id = shelf[i];
        auto title = sourceName(id);
        int slot = i - first;
        bool focus = cursor == i;
        QRect r = skin.grid ? QRect(62 + slot % 4 * 294, 213 + slot / 4 * 207, 270, 184)
                            : QRect(60 + slot * 269, 257, 245, 238);
        if (focus)
            r.adjust(-7, -7, 7, 7);
        p.save();
        if (!focus)
            p.setOpacity(.79);
        QColor baseColor = skin.card;
        if (skin.grid)
            baseColor = QColor::fromHsv((skin.card.hsvHue() + slot * 47 + 360) % 360, 149, 149);
        rounded(p, r, skin.radius, baseColor);
        auto img = r.adjusted(10, 10, -10, -47);
        QPainterPath clip;
        clip.addRoundedRect(img, skin.radius * .7, skin.radius * .7);
        p.save();
        p.setClipPath(clip);
        auto cover = category(id) == "emu" ? QPixmap{} : scaledArt(artPath(id), img.size());
        if (!cover.isNull()) {
            auto crop = QRect(QPoint(), img.size());
            crop.moveCenter(cover.rect().center());
            p.drawPixmap(img, cover, crop);
        } else {
            p.translate(img.topLeft());
            p.scale(img.width() / 200., img.height() / 150.);
            landscape(p, int(qHash(title) % 5));
        }
        p.restore();
        auto stamp=badgeText(id);
        fontAt(p,14,750);
        int stampWidth=p.fontMetrics().horizontalAdvance(stamp)+20;
        rounded(p,QRect(r.right()-stampWidth-15,r.y()+16,stampWidth,27),8,QColor(10,12,22,225));
        p.setPen(Qt::white);
        p.drawText(QRect(r.right()-stampWidth-15,r.y()+16,stampWidth,27),Qt::AlignCenter,stamp);
        if (isNative(id)) penguin(p, QRectF(r.x() + 16, r.y() + 16, 30, 30));
        write(r.x() + 15, r.bottom() - 45, r.width() - 30, 20, title, skin.fg, 750);
        if (focus) {
            p.setPen(QPen(skin.active, 5));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r, skin.radius, skin.radius);
        }
        p.restore();
    }
    p.fillRect(0, 635, 1280, 85, QColor(0, 0, 0, 75));
    write(60, 652, 1180, 22,
          t("↔  Gezin     A / Enter  Oyna     B / Esc  Masaüstü     Start / F2  Görünüm",
            "↔  Navigate     A / Enter  Play     B / Esc  Desktop     Start / F2  Display"),
          skin.fg);
    if (panel < 0)
        return;
    rounded(p, QRect(680, 90, 550, 500), 24, QColor("#101621"));
    write(716, 115, 480, 31, t("Görünüm", "Display"), skin.active);
    auto on = [](bool v) { return v ? t("Açık", "On") : t("Kapalı", "Off"); };
    QStringList rows{t("Tema", "Theme") + Str("   ·   ") + skin.title,
                     t("Ses düzeyi", "Volume") + Str("   ·   ") + Str::number(couch["volume"].toInt(40)),
                     t("Sessiz", "Mute") + Str("   ·   ") + on(couch["mute"].toBool()),
                     t("Tam ekran başlat", "Start fullscreen") + Str("   ·   ") +
                         on(couch["start"].toBool()),
                     t("Varsayılan temaya dön", "Reset theme"),
                     t("Uygula ve dön", "Apply and return")};
    for (int i = 0; i < rows.size(); i++) {
        if (i == panel)
            rounded(p, QRect(703, 179 + i * 61, 505, 54), 12, skin.active);
        write(722, 184 + i * 61, 460, 23, rows[i], i == panel ? QColor("#101621") : QColor("#FFFFFF"));
    }
}
J preview;
void leaveTV() {
    if (!tv)
        return;
    if (panel >= 0) {
        couch = preview;
        themeSelect(couch["theme"].toString());
    }
    panel = -1;
    sound("back");
    if (fallbackTheme) {
        fallbackTheme = false;
        themeSelect({});
        couch.remove("theme");
    }
    auto id = shelf.value(cursor);
    couch["last"] = id;
    tv->hide();
    tv->deleteLater();
    tv = nullptr;
    if (wasMax)
        showMaximized();
    else
        showNormal();
    if(!id.isEmpty() && (trash || hiddenView)) {
        hiddenView=trash=false;
        search->clear();
    }
    if (sources.contains(id)) selected=id;
    if (games.contains(id)) {
        selected = games[id].box;
        chosen[selected] = id;
    }
    commit();
    if (oldFocus && oldFocus->isVisible())
        oldFocus->setFocus();
    else
        setFocus();
}
void tvKey(int k) {
    if (!tv)
        return;
    bool confirmKey = k == Qt::Key_Return || k == Qt::Key_Enter;
    int dx = (k == Qt::Key_Right) - (k == Qt::Key_Left);
    int dy = (k == Qt::Key_Down) - (k == Qt::Key_Up);
    if(panel<0 && (k==Qt::Key_PageUp || k==Qt::Key_PageDown)) {cycleFilter(k==Qt::Key_PageUp?-1:1); return;}
    if (k == Qt::Key_F11) {
        leaveTV();
        return;
    }
    if (panel >= 0) {
        if (k == Qt::Key_Escape) {
            couch = preview;
            themeSelect(couch["theme"].toString());
            panel = -1;
        } else if (dy)
            panel = (panel + dy + 6) % 6;
        else if (dx || confirmKey) {
            int step = dx ? dx : 1;
            if (panel == 0) {
                int n = themeIds.size();
                themeSelect(themeIds[(themeIds.indexOf(couch["theme"].toString()) + n + step) % n]);
            } else if (panel == 1)
                couch["volume"] = qBound(0, couch["volume"].toInt(40) + step * 10, 100);
            else if (panel == 2)
                couch["mute"] = !couch["mute"].toBool();
            else if (panel == 3)
                couch["start"] = !couch["start"].toBool();
            else if (panel == 4)
                themeSelect({});
            else {
                panel = -1;
                fallbackTheme = false;
                applyStyle();
                save();
            }
        }
    } else if (k == Qt::Key_Escape) {
        leaveTV();
        return;
    } else if (k == Qt::Key_F2) {
        preview = couch;
        panel = 0;
    } else if (!shelf.isEmpty()) {
        cursor = qBound(0, cursor + dx + dy * (skin.grid ? 4 : 1), int(shelf.size() - 1));
        couch["last"] = shelf[cursor];
        tv->setAccessibleName(sourceName(shelf[cursor])+" · "+filterLabel(category(shelf[cursor])));
        if (confirmKey)
            playTitle(shelf[cursor]);
    }
    sound(k == Qt::Key_Escape ? "back" : confirmKey ? "accept" : "move");
    if (tv)
        tv->update();
}
void enterTV() {
    if (tv) {
        leaveTV();
        return;
    }
    oldFocus = focusWidget();
    wasMax = isMaximized();
    themeIds = QStringList{""};
    for (auto dir :
         QDir(root + "/themes").entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name))
        if (validId(dir) && Theme{}.load(dir))
            themeIds << dir;
    fallbackTheme = !couch.contains("theme");
    if (!themeSelect(couch["theme"].toString("Drift"))) themeSelect({});
    Str keep=sources.contains(selected) ? selected : picked(selected);
    if (keep.isEmpty() || !remembered.contains(filterId())) keep=couch["last"].toString(keep);
    fillShelf(keep);
    tv = new Lounge(this);
    tv->setAccessibleName(sourceName(shelf.value(cursor))+" · "+filterLabel(category(shelf.value(cursor))));
    tv->setFocusPolicy(Qt::StrongFocus);
    tv->paint = [this](QPainter &p) { paintLounge(p); };
    tv->key = [this](int k) { if (int action = mappedKey(k)) tvKey(action); };
    tv->setGeometry(rect());
    tv->show();
    tv->raise();
    showFullScreen();
    tv->setFocus();
}
