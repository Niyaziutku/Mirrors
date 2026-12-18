// Navigation profiles apply only to the Mirrors fullscreen view.
J controls;
const QList<int> actions{Qt::Key_Left,   Qt::Key_Right,  Qt::Key_Up, Qt::Key_Down,
                         Qt::Key_Return, Qt::Key_Escape, Qt::Key_F2};
const QList<int> padDefaults{SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
                             SDL_GAMEPAD_BUTTON_DPAD_UP,   SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                             SDL_GAMEPAD_BUTTON_SOUTH,     SDL_GAMEPAD_BUTTON_EAST,
                             SDL_GAMEPAD_BUTTON_START};
Str padModel() const {
    if (!pad || !SDL_GamepadConnected(pad))
        return "pad";
    char guid[33]{};
    SDL_GUIDToString(SDL_GetGamepadGUIDForID(SDL_GetGamepadID(pad)), guid, sizeof(guid));
    return "pad-" + Str::fromLatin1(guid);
}
J binding(Str device, Str game) const {
    for (auto id : {device + "/" + game, device + "/"})
        if (controls.contains(id))
            return controls[id].toObject();
    if (device.startsWith("pad-"))
        return binding("pad", game);
    return {};
}
bool validButtons(QJsonArray list, bool keyboard) const {
    if (list.size() != actions.size())
        return false;
    QSet<int> seen;
    for (auto value : list) {
        auto n = value.toInt(-1);
        if (n < 0 || seen.contains(n) ||
            (keyboard ? n == 0 || n == Qt::Key_F11 || n == Qt::Key_Tab || n == Qt::Key_Backtab ||
                            n == Qt::Key_unknown
                      : n >= SDL_GAMEPAD_BUTTON_COUNT))
            return false;
        seen.insert(n);
    }
    return true;
}
int mappedKey(int key) const {
    if (key == Qt::Key_F11)
        return key;
    auto values = binding("keyboard", shelf.value(cursor))["buttons"].toArray();
    if (!validButtons(values, true))
        return key;
    for (int i = 0; i < values.size(); ++i)
        if (values[i].toInt() == key)
            return actions[i];
    return 0;
}
int padAction() const {
    auto cfg = binding(padModel(), shelf.value(cursor));
    auto buttons = cfg["buttons"].toArray();
    bool custom = validButtons(buttons, false);
    for (int i = 0; i < actions.size(); ++i) {
        auto b = custom ? buttons[i].toInt() : padDefaults[i];
        if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b)))
            return actions[i];
    }
    auto stick = cfg["stick"].toInt();
    if (stick == 2)
        return 0;
    int x = SDL_GetGamepadAxis(pad, stick == 1 ? SDL_GAMEPAD_AXIS_RIGHTX : SDL_GAMEPAD_AXIS_LEFTX);
    int y = SDL_GetGamepadAxis(pad, stick == 1 ? SDL_GAMEPAD_AXIS_RIGHTY : SDL_GAMEPAD_AXIS_LEFTY);
    auto limit = qBound(10, cfg["deadzone"].toInt(55), 95) * 32767 / 100;
    if (qAbs(x) > limit)
        return x < 0 ? Qt::Key_Left : Qt::Key_Right;
    if (qAbs(y) > limit)
        return y < 0 ? Qt::Key_Up : Qt::Key_Down;
    return 0;
}
void controlPanel(QWidget *parent) {
    QDialog d(parent);
    d.setMinimumWidth(560);
    d.setWindowTitle(t("Tam ekran gezinme", "Fullscreen navigation"));
    auto layout = vbox(&d);
    auto device = new QComboBox;
    device->addItem(t("Klavye", "Keyboard"), "keyboard");
    device->addItem(t("Tüm kumandalar", "All gamepads"), "pad");
    if (padModel() != "pad")
        device->addItem(Str::fromUtf8(SDL_GetGamepadName(pad)), padModel());
    auto game = new QComboBox;
    game->addItem(t("Tüm kartlar", "All cards"), "");
    for (auto &g : games)
        if (!boxes.value(g.box).trash)
            game->addItem(g.name, g.id);
    for (auto id : sources.keys())
        game->addItem(sourceName(id), id);
    auto top = line();
    top->addWidget(device, 1);
    top->addWidget(game, 1);
    layout->addLayout(top);
    auto hint = label(
        t("Yalnızca Mirrors tam ekranı. Tek tuş kullan. F11 masaüstüne döner. Profili değiştirmeden önce "
          "kaydet.",
          "Mirrors fullscreen only. Use one key. F11 returns to desktop. Save before switching profiles."),
        "muted");
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto form = new QFormLayout;
    layout->addLayout(form);
    QStringList labels{t("Sol", "Left"),    t("Sağ", "Right"), t("Yukarı", "Up"),      t("Aşağı", "Down"),
                       t("Başlat", "Play"), t("Geri", "Back"), t("Görünüm", "Display")};
    auto keyboard = [&] { return device->currentIndex() == 0; };
    QList<QKeySequenceEdit *> keys;
    QList<QComboBox *> buttons;
    QList<QPushButton *> capture;
    QTimer watch(&d);
    int waiting = -1;
    auto stopCapture = [&] {
        watch.stop();
        if (waiting >= 0)
            capture[waiting]->setText(t("Yakala", "Capture"));
        waiting = -1;
    };
    for (int i = 0; i < actions.size(); ++i) {
        auto row = line();
        auto key = new QKeySequenceEdit;
        key->setMaximumSequenceLength(1);
        keys << key;
        auto field = new QComboBox;
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
            field->addItem(Str::fromUtf8(SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(b))),
                           b);
        buttons << field;
        auto btn = button(t("Yakala", "Capture"), [&, i] {
            auto old = waiting;
            stopCapture();
            if (old == i)
                return;
            waiting = i;
            capture[i]->setText(t("Tuşa bas…", "Press…"));
            watch.start(35);
        });
        capture << btn;
        row->addWidget(key);
        row->addWidget(field);
        row->addWidget(btn);
        form->addRow(labels[i], row);
    }
    connect(&watch, &QTimer::timeout, &d, [&] {
        if (!pad || !SDL_GamepadConnected(pad)) {
            stopCapture();
            return;
        }
        SDL_UpdateGamepads();
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
            if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b))) {
                buttons[waiting]->setCurrentIndex(b);
                stopCapture();
                return;
            }
    });
    auto stick = new QComboBox;
    stick->addItems({t("Sol çubuk", "Left stick"), t("Sağ çubuk", "Right stick"), t("Kapalı", "Disabled")});
    auto zone = new QSpinBox;
    zone->setRange(10, 95);
    zone->setSuffix("%");
    form->addRow(t("Eksen", "Axis"), stick);
    form->addRow(t("Ölü bölge", "Deadzone"), zone);
    auto loadForm = [&](bool defaults) {
        stopCapture();
        auto cfg =
            defaults ? J{} : binding(device->currentData().toString(), game->currentData().toString());
        auto values = cfg["buttons"].toArray();
        bool has = validButtons(values, keyboard());
        for (int i = 0; i < actions.size(); ++i) {
            keys[i]->setVisible(keyboard());
            buttons[i]->setVisible(!keyboard());
            capture[i]->setVisible(!keyboard());
            capture[i]->setEnabled(pad && SDL_GamepadConnected(pad));
            keys[i]->setKeySequence(QKeySequence(has && keyboard() ? values[i].toInt() : actions[i]));
            buttons[i]->setCurrentIndex(has && !keyboard() ? values[i].toInt() : padDefaults[i]);
        }
        stick->setEnabled(!keyboard());
        zone->setEnabled(!keyboard());
        stick->setCurrentIndex(qBound(0, cfg["stick"].toInt(), 2));
        zone->setValue(cfg["deadzone"].toInt(55));
    };
    loadForm(false);
    for (auto field : {device, game})
        connect(field, &QComboBox::currentIndexChanged, &d, [&] { loadForm(false); });
    auto bottom = line();
    bottom->addWidget(button(t("Varsayılanlar", "Defaults"), [&] { loadForm(true); }));
    bottom->addStretch();
    bottom->addWidget(button(
        t("Kaydet", "Save"),
        [&] {
            QJsonArray values;
            for (int i = 0; i < actions.size(); ++i) {
                if (keyboard()) {
                    auto seq = keys[i]->keySequence();
                    values.append(seq.isEmpty() || seq[0].keyboardModifiers() != Qt::NoModifier
                                      ? -1
                                      : int(seq[0].key()));
                } else
                    values.append(buttons[i]->currentData().toInt());
            }
            if (!validButtons(values, keyboard())) {
                error(t("Çakışan, ayrılmış veya geçersiz tuş.", "Duplicate, reserved or invalid control."));
                return;
            }
            auto id = device->currentData().toString() + "/" + game->currentData().toString();
            controls[id] =
                J{{"buttons", values}, {"stick", stick->currentIndex()}, {"deadzone", zone->value()}};
            if (save())
                d.accept();
        },
        "primary"));
    layout->addLayout(bottom);
    d.exec();
}
