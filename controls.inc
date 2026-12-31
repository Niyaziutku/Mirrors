// Navigation profiles apply only to the Mirrors fullscreen view.
J controls;
const QList<int> actions{Qt::Key_Left,   Qt::Key_Right,  Qt::Key_Up, Qt::Key_Down,
                         Qt::Key_Return, Qt::Key_Escape, Qt::Key_F2};
const QList<int> padDefaults{SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
                             SDL_GAMEPAD_BUTTON_DPAD_UP,   SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                             SDL_GAMEPAD_BUTTON_SOUTH,     SDL_GAMEPAD_BUTTON_EAST,
                             SDL_GAMEPAD_BUTTON_START};
static Str family(SDL_GamepadType type, Str name) {
    switch (type) {
    case SDL_GAMEPAD_TYPE_PS3:
        return "DualShock 3";
    case SDL_GAMEPAD_TYPE_PS4:
        return "DualShock 4";
    case SDL_GAMEPAD_TYPE_PS5:
        return "DualSense";
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
        return "Switch Pro";
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return "Joy-Con";
    default:
        break;
    }
    if (name.contains("Wii", Qt::CaseInsensitive) || name.contains("RVL-CNT", Qt::CaseInsensitive))
        return "Wii";
    if (name.contains("DualSense", Qt::CaseInsensitive))
        return "DualSense";
    if (name.contains("DualShock", Qt::CaseInsensitive))
        return "DualShock";
    if (name.contains("Joy-Con", Qt::CaseInsensitive))
        return "Joy-Con";
    if (name.contains("Switch Pro", Qt::CaseInsensitive))
        return "Switch Pro";
    return "SDL";
}
static Str padGuid(SDL_JoystickID id) {
    char guid[33]{};
    SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), guid, sizeof(guid));
    return "pad-" + Str::fromLatin1(guid);
}
static Str padFamily(SDL_JoystickID id) {
    return family(SDL_GetRealGamepadTypeForID(id), Str::fromUtf8(SDL_GetGamepadNameForID(id)));
}
static bool nintendo(Str name) { return name == "Switch Pro" || name == "Joy-Con"; }
bool nintendoPad() const {
    return pad && SDL_GamepadConnected(pad) && nintendo(padFamily(SDL_GetGamepadID(pad)));
}
QList<int> layoutButtons(bool swap) const {
    auto values = padDefaults;
    if (swap)
        values.swapItemsAt(4, 5);
    return values;
}
int repeatDelay() const {
    auto cfg = binding(padModel(), shelf.value(cursor));
    return 295 - 2 * qBound(1, cfg["sensitivity"].toInt(50), 100);
}
// Remote Play gives every friend a virtual controller. It is for the game, not for Mirrors.
static bool friendsPad(SDL_JoystickID id) {
    auto path = Str::fromUtf8(SDL_GetGamepadPathForID(id));
    QFile name("/sys/class/input/" + QFileInfo(path).fileName() + "/device/name");
    return !path.isEmpty() && name.open(QIODevice::ReadOnly) && name.readAll().startsWith("Mirrors Remote Play");
}
void chooseController() {
    int count = 0;
    auto ids = SDL_GetGamepads(&count);
    auto preferred = controls.value("preferred").toString();
    SDL_JoystickID chosenId = 0;
    for (int i = 0; i < count; ++i) {
        if ((testing && !SDL_IsJoystickVirtual(ids[i])) || friendsPad(ids[i])) continue;
        if (!chosenId)
            chosenId = ids[i];
        if (padGuid(ids[i]) == preferred) {
            chosenId = ids[i];
            break;
        }
    }
    SDL_free(ids);
    auto current = pad && SDL_GamepadConnected(pad) ? SDL_GetGamepadID(pad) : 0;
    if (chosenId && chosenId == current)
        return;
    if (pad)
        SDL_CloseGamepad(pad);
    pad = chosenId ? SDL_OpenGamepad(chosenId) : nullptr;
    held = false;
    padTimer.setInterval(pad ? 40 : 1400);
    if (footer)
        refresh();
}
Str padModel() const { return pad && SDL_GamepadConnected(pad) ? padGuid(SDL_GetGamepadID(pad)) : "pad"; }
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
            (keyboard ? n == 0 || n == Qt::Key_F11 || n==Qt::Key_PageUp || n==Qt::Key_PageDown || n == Qt::Key_Tab || n == Qt::Key_Backtab ||
                            n == Qt::Key_unknown
                      : n >= SDL_GAMEPAD_BUTTON_COUNT))
            return false;
        seen.insert(n);
    }
    return true;
}
int mappedKey(int key) const {
    if (key == Qt::Key_F11 || key==Qt::Key_PageUp || key==Qt::Key_PageDown)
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
    auto fallback = layoutButtons(!custom && nintendoPad());
    for (int i = 0; i < actions.size(); ++i) {
        auto b = custom ? buttons[i].toInt() : fallback[i];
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
    if (sdlReady) {
        int count = 0;
        auto ids = SDL_GetGamepads(&count);
        for (int i = 0; i < count; ++i) {
        if ((testing && !SDL_IsJoystickVirtual(ids[i])) || friendsPad(ids[i])) continue;
            auto id = ids[i];
            auto familyName = padFamily(id);
            device->addItem(familyName + " · " + Str::fromUtf8(SDL_GetGamepadNameForID(id)).left(34),
                            padGuid(id));
            device->setItemData(device->count() - 1, nintendo(familyName), Qt::UserRole + 1);
            device->setItemData(device->count() - 1, quint32(id), Qt::UserRole + 2);
        }
        SDL_free(ids);
    }
    device->setMinimumContentsLength(16);
    device->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto game = new QComboBox;
    game->addItem(t("Tüm kartlar", "All cards"), "");
    for (auto &g : games)
        if (!boxes.value(g.box).trash && !boxes.value(g.box).hidden)
            game->addItem(g.name, g.id);
    for (auto id : sources.keys())
        game->addItem(sourceName(id), id);
    game->setMinimumContentsLength(15);
    game->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto top = line();
    top->addWidget(device, 1);
    top->addWidget(game, 1);
    layout->addLayout(top);

    auto form = new QFormLayout;
    layout->addLayout(form);
    QStringList labels{t("Sol", "Left"),    t("Sağ", "Right"), t("Yukarı", "Up"),      t("Aşağı", "Down"),
                       t("Başlat", "Play"), t("Geri", "Back"), t("Görünüm", "Display")};
    // Keep a separately refcounted SDL handle for the selected capture device.
    SDL_Gamepad *input = nullptr;
    auto cleanup = qScopeGuard([&] {
        if (input)
            SDL_CloseGamepad(input);
    });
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
        if (!input || !SDL_GamepadConnected(input)) {
            stopCapture();
            return;
        }
        SDL_UpdateGamepads();
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++)
            if (SDL_GetGamepadButton(input, static_cast<SDL_GamepadButton>(b))) {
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
    auto sensitivity = new QSpinBox;
    sensitivity->setRange(1, 100);
    sensitivity->setSuffix("%");
    form->addRow(t("Gezinme hızı", "Repeat speed"), sensitivity);
    auto swap = button(t("Nintendo A/B", "Nintendo A/B"), [&] {
        buttons[4]->setCurrentIndex(SDL_GAMEPAD_BUTTON_EAST);
        buttons[5]->setCurrentIndex(SDL_GAMEPAD_BUTTON_SOUTH);
    });
    auto loadForm = [&](bool defaults) {
        stopCapture();
        auto cfg =
            defaults ? J{} : binding(device->currentData().toString(), game->currentData().toString());
        if (input)
            SDL_CloseGamepad(input);
        input = nullptr;
        if (!keyboard()) {
            auto id = device->currentData(Qt::UserRole + 2).toUInt();
            if (!id && pad && SDL_GamepadConnected(pad))
                id = SDL_GetGamepadID(pad);
            if (id)
                input = SDL_OpenGamepad(id);
        }
        auto values = cfg["buttons"].toArray();
        auto standard = layoutButtons(device->currentData(Qt::UserRole + 1).toBool());
        bool has = validButtons(values, keyboard());
        for (int i = 0; i < actions.size(); ++i) {
            keys[i]->setVisible(keyboard());
            buttons[i]->setVisible(!keyboard());
            capture[i]->setVisible(!keyboard());
            capture[i]->setEnabled(input && SDL_GamepadConnected(input));
            keys[i]->setKeySequence(QKeySequence(has && keyboard() ? values[i].toInt() : actions[i]));
            buttons[i]->setCurrentIndex(has && !keyboard() ? values[i].toInt() : standard[i]);
        }
        stick->setEnabled(!keyboard());
        zone->setEnabled(!keyboard());
        sensitivity->setEnabled(!keyboard());
        sensitivity->setValue(cfg["sensitivity"].toInt(50));
        swap->setEnabled(!keyboard());
        stick->setCurrentIndex(qBound(0, cfg["stick"].toInt(), 2));
        zone->setValue(cfg["deadzone"].toInt(55));
    };
    loadForm(false);
    for (auto field : {device, game})
        connect(field, &QComboBox::currentIndexChanged, &d, [&] { loadForm(false); });
    auto bottom = line();
    bottom->addWidget(button(t("Varsayılanlar", "Defaults"), [&] { loadForm(true); }));
    bottom->addWidget(swap);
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
            auto previous = controls;
            controls[id] = J{{"buttons", values},
                             {"stick", stick->currentIndex()},
                             {"deadzone", zone->value()},
                             {"sensitivity", sensitivity->value()}};
            if (!keyboard())
                controls["preferred"] = device->currentData().toString();
            if (save()) {
                if (sdlReady && !keyboard())
                    chooseController();
                d.accept();
            } else
                controls = previous;
        },
        "primary"));
    layout->addLayout(bottom);
    d.exec();
}
