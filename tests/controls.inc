auto previousLogger = qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &s){fprintf(stderr,"%s\n",qPrintable(s));});
if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
    qFatal("SDL init");
SDL_VirtualJoystickDesc vpad;
SDL_INIT_INTERFACE(&vpad);
vpad.type = SDL_JOYSTICK_TYPE_GAMEPAD;
vpad.naxes = SDL_GAMEPAD_AXIS_COUNT;
vpad.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
vpad.name = "Mirrors virtual test pad";
auto padId = SDL_AttachVirtualJoystick(&vpad);
h.pad = SDL_OpenGamepad(padId);
if (!h.pad)
    qFatal("Virtual pad");
auto joystick = SDL_GetGamepadJoystick(h.pad);
if (h.family(SDL_GAMEPAD_TYPE_PS4, "") != "DualShock 4" ||
    h.family(SDL_GAMEPAD_TYPE_PS5, "") != "DualSense" ||
    !h.nintendo(h.family(SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO, "")) ||
    h.family(SDL_GAMEPAD_TYPE_STANDARD, "Nintendo RVL-CNT-01") != "Wii")
    qFatal("Model label");
auto sendButton = [&](int b, bool value) {
    if (!SDL_SetJoystickVirtualButton(joystick, b, value))
        qFatal("Button event");
    SDL_UpdateGamepads();
};
sendButton(SDL_GAMEPAD_BUTTON_SOUTH, true);
if (h.padAction() != Qt::Key_Return)
    qFatal("Default A");
sendButton(SDL_GAMEPAD_BUTTON_SOUTH, false);
QJsonArray nintendo;
for (auto b : h.layoutButtons(true))
    nintendo.append(b);
h.controls["pad/"] = J{{"buttons", nintendo}, {"sensitivity", 100}};
sendButton(SDL_GAMEPAD_BUTTON_EAST, true);
if (h.padAction() != Qt::Key_Return || h.repeatDelay() != 95)
    qFatal("Nintendo layout");
sendButton(SDL_GAMEPAD_BUTTON_EAST, false);
sendButton(SDL_GAMEPAD_BUTTON_SOUTH, true);
if (h.padAction() != Qt::Key_Escape)
    qFatal("Nintendo back");
sendButton(SDL_GAMEPAD_BUTTON_SOUTH, false);
h.controls = J{};
QJsonArray custom;
for (int x : h.padDefaults)
    custom.append(x);
custom[4] = SDL_GAMEPAD_BUTTON_NORTH;
auto profile = h.padModel() + "/" + h.shelf[h.cursor];
h.controls[profile] = J{{"buttons", custom}, {"deadzone", 60}, {"stick", 1}};
sendButton(SDL_GAMEPAD_BUTTON_NORTH, true);
if (h.padAction() != Qt::Key_Return)
    qFatal("Mapped Y");
sendButton(SDL_GAMEPAD_BUTTON_NORTH, false);
SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHTX, 12000);
SDL_UpdateGamepads();
if (h.padAction())
    qFatal("Deadzone");
SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHTX, 29000);
SDL_UpdateGamepads();
if (h.padAction() != Qt::Key_Right)
    qFatal("Right stick");
custom[0] = custom[4];
if (h.validButtons(custom, false))
    qFatal("Duplicate button");
QJsonArray keys;
for (auto key : h.actions)
    keys.append(key);
keys[4] = int(Qt::Key_P);
h.controls["keyboard/"] = J{{"buttons", keys}};
if (h.mappedKey(Qt::Key_P) != Qt::Key_Return || h.mappedKey(Qt::Key_F11) != Qt::Key_F11)
    qFatal("Keyboard");
h.controls = J{};
vpad.name = "Second virtual pad";
vpad.vendor_id = 0x1234;
vpad.product_id = 0x5678;
auto second = SDL_AttachVirtualJoystick(&vpad);
if (!second)
    qFatal("Second pad");
h.controls["preferred"] = h.padGuid(second);
h.chooseController();
if (!h.pad || SDL_GetGamepadID(h.pad) != second)
    qFatal("Preferred device");
SDL_DetachVirtualJoystick(second);
SDL_PumpEvents();
SDL_UpdateGamepads();
h.chooseController();
if (!h.pad || SDL_GetGamepadID(h.pad) != padId)
    qFatal("Reconnect expected %u got %u · %s",padId,h.pad ? SDL_GetGamepadID(h.pad) : 0, SDL_GetError());
h.controls = J{};
SDL_CloseGamepad(h.pad);
h.pad = nullptr;
SDL_DetachVirtualJoystick(padId);
SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
fprintf(stderr, "PASS 2 SDL virtual controllers, Nintendo A/B, hotplug, sensitivity, remap by model/card, "
                "axis, deadzone, conflicts, keyboard\n");
qInstallMessageHandler(previousLogger);
