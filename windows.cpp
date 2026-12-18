// Minimal native desktop port. No Linux services, registry changes or file associations.
#include <QtWidgets>
#include <SDL3/SDL.h>
#include "client.h"

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("Mirrors");
    app.setApplicationName("Mirrors");
    const bool smoke = app.arguments().contains("--smoke");
    QTemporaryDir temp;
    if (smoke && !temp.isValid()) return 2;
    const auto base = smoke ? temp.path() : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (!QDir().mkpath(base)) return 3;
    QSettings db(base + "/library.ini", QSettings::IniFormat);
    auto rows = db.value("items").toList();
    QWidget window;
    window.setWindowTitle("Mirrors · Windows x64 preview");
    window.resize(820, 510);
    window.setStyleSheet("QWidget {background:#141922;color:#EDF5FF;font-size:16px;}"
                         "QPushButton {padding:10px 16px;background:#263247;border-radius:8px;}"
                         "QListWidget::item {padding:14px;} QListWidget::item:selected {background:#285955;}");
    auto layout = new QVBoxLayout(&window);
    auto title = new QLabel("Mirrors");
    title->setStyleSheet("font-size:30px;font-weight:bold;color:#83EAD4;padding:12px;");
    layout->addWidget(title);
    auto list = new QListWidget;
    layout->addWidget(list);
    auto bar = new QHBoxLayout;
    layout->addLayout(bar);
    auto showRow = [&](QVariantMap item) {
        list->addItem(item["source"].toString() + "     " + item["name"].toString());
    };
    for (const auto &row : rows) showRow(row.toMap());
    auto add = [&](QString source, QString path, QString id) {
        if (path.isEmpty() || !path.endsWith(".exe", Qt::CaseInsensitive) || !QFileInfo(path).isFile())
            return;
        QVariantMap row{{"source", source}, {"path", path}, {"id", id},
                        {"name", id.isEmpty() ? QFileInfo(path).completeBaseName() : id}};
        if (rows.contains(row)) return;
        rows << row;
        showRow(row);
        list->setCurrentRow(rows.size()-1);
        db.setValue("items", rows);
    };
    auto button = [&](QString text, auto fn) {
        auto btn = new QPushButton(text);
        bar->addWidget(btn);
        QObject::connect(btn, &QPushButton::clicked, &window, fn);
    };
    button("+ EXE", [&] {
        add("Windows", QFileDialog::getOpenFileName(&window, "Select a trusted EXE", {}, "*.exe"), {});
    });
    for (QString client : {"Steam", "GOG", "Epic"}) {
        button("+ " + client, [&, client] {
            auto id = QInputDialog::getText(&window,client,"Game ID").trimmed();
            if (id.isEmpty()) return;
            if (clientArgs(client,id).isEmpty()) {
                QMessageBox::warning(&window,client,"Invalid game ID");
                return;
            }
            auto filter = client=="Steam" ? "steam.exe" : "Heroic.exe";
            auto path = QFileDialog::getOpenFileName(&window,"Select your installed client",{},filter);
            if (QFileInfo(path).fileName().compare(filter, Qt::CaseInsensitive)==0) add(client,path,id);
        });
    }
    auto play = [&] {
        auto item = rows.value(list->currentRow()).toMap();
        if (item.isEmpty()) return;
        auto source = item["source"].toString(), path = item["path"].toString();
        const auto args = clientArgs(source, item["id"].toString());
        if (!QFileInfo(path).isFile() || !path.endsWith(".exe",Qt::CaseInsensitive) ||
            (source!="Windows" && args.isEmpty()) ||
            !QProcess::startDetached(path,args,QFileInfo(path).absolutePath()))
            QMessageBox::warning(&window,"Mirrors","Cannot launch this entry.");
    };
    button("Play",play);
    button("Remove entry",[&] {
        int i=list->currentRow();
        if (i<0) return;
        rows.removeAt(i);
        delete list->takeItem(i);
        db.setValue("items", rows);
    });
    QObject::connect(list,&QListWidget::itemActivated,&window,[&](QListWidgetItem*) { play(); });
    if (list->count()) list->setCurrentRow(0);
    auto toggle = [&] { if (window.isFullScreen()) window.showNormal(); else window.showFullScreen(); };
    new QShortcut(QKeySequence(Qt::Key_F11), &window, toggle);
    window.show();
    list->setFocus();
    bool ready = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    SDL_Gamepad *pad=nullptr;
    QTimer timer;
    bool held=false;
    QObject::connect(&timer,&QTimer::timeout,&window,[&] {
        SDL_UpdateGamepads();
        if (!pad || !SDL_GamepadConnected(pad)) {
            if (pad) SDL_CloseGamepad(pad);
            int count=0;
            auto ids=SDL_GetGamepads(&count);
            pad=count ? SDL_OpenGamepad(ids[0]) : nullptr;
            SDL_free(ids);
            return;
        }
        if (!window.isActiveWindow() || QApplication::activeModalWidget()) return;
        auto pressed=[&](auto key){return SDL_GetGamepadButton(pad,key);};
        int delta=pressed(SDL_GAMEPAD_BUTTON_DPAD_DOWN)-pressed(SDL_GAMEPAD_BUTTON_DPAD_UP);
        bool a=pressed(SDL_GAMEPAD_BUTTON_SOUTH), start=pressed(SDL_GAMEPAD_BUTTON_START);
        if (!held) {
            if (delta && list->count()) list->setCurrentRow(qBound(0,list->currentRow()+delta,list->count()-1));
            else if (start) toggle();
            else if (a) play();
        }
        held=delta || a || start;
    });
    if (ready && !smoke) timer.start(100);
    if (smoke) QTimer::singleShot(250,&window,[&] {
        auto path=temp.filePath("Test Game.exe");
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) { app.exit(4); return; }
        f.close();
        add("Windows",path,{});
        add("Windows",path,{});
        db.sync();
        app.exit(window.isVisible() && list->count()==1 && db.status()==QSettings::NoError &&
                 clientArgs("Steam","42")==QStringList{"-applaunch","42"} &&
                 clientArgs("Epic","x&arg").isEmpty() ? 0 : 5);
    });
    int result=app.exec();
    if (pad) SDL_CloseGamepad(pad);
    if (ready) SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    return result;
}
