QMap<Str,QPointer<QWidget>> anchors;
QStackedWidget *pages=nullptr;
QPushButton *modsBtn=nullptr, *systemsBtn=nullptr;
// Styled combo and check boxes lose their native marks, so the sheet needs image files.
static Str markImage(const Str &name, const char *shape, const char *color) {
    const Str path = root + "/cache/" + name + ".svg";
    const QByteArray data = QByteArray(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 12 12"><path d=")") + shape +
        R"(" fill="none" stroke=")" + color + R"(" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/></svg>)";
    QFile old(path);
    if (!old.open(QIODevice::ReadOnly) || old.readAll() != data) {
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(data);
            file.commit();
        }
    }
    return path;
}
void applyStyle(){
    accent = QColor(QStringList{"#6ee5c4", "#bda3ff", "#ffcc72", "#84cbff", "#ff9389"}.value(
        settings.value("color").toInt(), "#6ee5c4"));
    bool themed=!couch.value("theme").toString().isEmpty();
    if(themed) accent=skin.active;
    auto sheet=Str::fromUtf8(R"CSS(
  QWidget {color:#f1f3f7;font-family:"Noto Sans";font-size:14px;}
  #hub,QDialog,QMessageBox,QMenu,QInputDialog {background:#111419;}
  #sidebar {background:#181c22;border-right:1px solid #2b3039;}
  #sidebar QPushButton#tab {text-align:left;padding:9px 10px;font-size:13px;border-radius:7px;}
  #sidebar QPushButton#tab:checked {background:#263337;color:%1;}
  #sidebar QPushButton#tab:focus {border:1px solid %1;}
  #header {background:#181c22;border-bottom:1px solid #2b3039}
  #brand {font-size:25px;font-weight:850;letter-spacing:-1px}
  #h2 {font-size:24px;font-weight:760}
  #h3 {font-size:16px;font-weight:700}
  #muted {color:#a4aeba;font-size:13px;}
  #prefix {text-align:left; padding:11px 16px; font-size:14px; background:#1a2028;}
  #prefix:checked,#prefix:pressed,#prefix:hover {color:%1; border-color:%1;}
  #count {color:#87929e;font-size:13px;}
  #note {background:#212c31;color:%1;padding:10px 22px;}
  #status {border-top:1px solid #2b3039;background:#171b21;color:#a4afbb;padding:9px 25px;font-size:12px;}
  QPushButton,QComboBox,QLineEdit,QListWidget,QPlainTextEdit {border:1px solid #373e49;border-radius:8px;background:#222831;padding:8px 13px;min-height:20px;color:#f3f6fa;}
  QLineEdit,QListWidget,QPlainTextEdit {background:#13171c;selection-background-color:#376c65;}
  QPlainTextEdit:focus,QLineEdit:focus,QComboBox:focus,QPushButton:focus{border-color:%1;}
  QPushButton{font-size:13px;font-weight:630;}
  QPushButton:disabled{color:#727987;background:#23272d;}
  QPushButton:hover,QComboBox:hover{background:#303743;border-color:#545f70;}
  QPushButton:pressed{background:#353e4b;}
  QPushButton#primary{color:#101c20;background:%1;border-color:%1;font-weight:750;}
  QPushButton#primary:hover{background:%2;}
  QPushButton#danger{color:#ff9b93;background:#351f26;border-color:#583239;}
  QPushButton#danger:hover{background:#522732;}
  QPushButton#tab{border:none;background:transparent;color:#99a4b0;font-size:15px;padding:8px 12px;}
  QPushButton#tab:checked,QPushButton#tab:hover{background:#222b32;color:%1;}
  QPushButton#bare{background:transparent;border:none;color:#c2ccd7;}
  QPushButton#bare:hover{background:#2a313c;}
  QScrollArea,#page,#page QWidget#empty{background:#111419;border:none}
  QScrollBar:vertical{background:transparent;width:9px;}
  QScrollBar::handle:vertical{background:#404b57;border-radius:4px;min-height:40px;}
  QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0}
  #tools{background:#1a2028;border:1px solid #343f4b;border-radius:12px;}
  QMenu {background:#1c222b;border:1px solid #363f49;padding:6px;}
  QMenu::item {padding:7px 20px;}
  QMenu::item:selected,QListWidget::item:selected{background:#35404c;}
  QComboBox QAbstractItemView{background-color:#212832;color:white;selection-background-color:#34414d;}
  QTabWidget::pane{border:1px solid #303743;border-radius:10px;background:#181c22}
  QTabBar::tab{padding:10px 14px;border-bottom:2px solid #242c35;color:#acb4c2;}
  QTabBar::tab:selected{border-bottom-color:%1;color:%1;}
  QSpinBox{background:#222831;color:#f3f6fa;min-height:26px;}
  QComboBox::drop-down{border:none;width:24px;}
  QComboBox::down-arrow{image:url("%3");width:12px;height:12px;}
  QCheckBox{spacing:9px;min-height:24px}
  QCheckBox:disabled{color:#727987;}
  QCheckBox::indicator,QListWidget::indicator{width:16px;height:16px;border:1px solid #545f70;border-radius:4px;background:#222831;}
  QCheckBox::indicator:hover,QCheckBox:focus::indicator{border-color:%1;}
  QCheckBox::indicator:checked,QListWidget::indicator:checked{background:%1;border-color:%1;image:url("%4");}
  QCheckBox::indicator:disabled,QListWidget::indicator:disabled{background:#23272d;border-color:#373e49;}
  QCheckBox::indicator:checked:disabled,QListWidget::indicator:checked:disabled{background:#545f70;}
  QProgressBar{border:1px solid #3a4751;text-align:center;border-radius:5px;background:#25303b;}
  QProgressBar::chunk {background:#357968;border-radius:5px;}
  )CSS")
                      .arg(accent.name(), accent.lighter(110).name(),
                           markImage("arrow", "M2 4l4 4 4-4", "#a4aeba"), markImage("check", "M2.5 6.2l2.4 2.4 4.6-5", "#101c20"));
    if(themed) {
        sheet.replace("#111419",skin.bg.name()).replace("#181c22",skin.card.name())
             .replace("#1a2028",skin.card.name()).replace("#f1f3f7",skin.fg.name());
    }
    setStyleSheet(sheet);
    update();
}
void switchPage(int idx) {
    pages->setCurrentIndex(idx);
    modsBtn->setChecked(idx==1);
    systemsBtn->setChecked(idx==2);
    libraryBtn->setChecked(idx==0 && !trash && !hiddenView && !sandboxView);
    sandboxBtn->setChecked(idx==0 && sandboxView);
    hiddenBtn->setChecked(idx==0 && hiddenView);
    trashBtn->setChecked(idx==0 && trash);
}
QPushButton *libraryBtn = nullptr, *trashBtn = nullptr, *hiddenBtn = nullptr, *sandboxBtn = nullptr, *emptyBtn = nullptr, *scanBtn = nullptr;
void focusPrefix(Str b) {
    trash=false;
    sandboxView=made(b);
    hiddenView=boxes.value(b).hidden && !sandboxView;
    if (!hiddenView && !sandboxView && !matches(b) && filterBox) filterBox->setCurrentIndex(0);
    selected=b;
    if (search) search->clear();
}
void toggleHidden(Str b) {
    if(!boxes.contains(b) || boxes[b].trash) return;
    auto &box=boxes[b];
    box.hidden=!box.hidden;
    if(!save()) { box.hidden=!box.hidden; return; }
    if(selected==b) selected.clear();
    refresh();
    note(box.hidden ? t("Prefix Gizli sekmesine taşındı.","Prefix moved to Hidden.")
                    : t("Prefix kütüphaneye döndü.","Prefix returned to Library."));
}
QLabel *footer = nullptr, *count = nullptr;
void build() {
    uiLanguage = resolveLanguage(settings.value("lang").toInt(-1));
    if (couch.contains("theme") && !themeSelect(couch.value("theme").toString())) themeSelect({});
    applyStyle();
    while (auto x = base->takeAt(0)) {
        if (x->widget()) {
            x->widget()->hide();
            x->widget()->deleteLater();
        }
        delete x;
    }
    auto shell=new QWidget;
    auto split=line();
    split->setSpacing(0);
    shell->setLayout(split);
    base->addWidget(shell,1);
    auto side=new QWidget;
    side->setObjectName("sidebar");
    side->setMinimumWidth(184);
    auto rail=vbox(side,12);
    rail->setSpacing(5);
    split->addWidget(side);
    auto logo=line();
    logo->setContentsMargins(6,6,0,20);
    auto icon=label("");
    icon->setPixmap(windowIcon().pixmap(33,33));
    logo->addWidget(icon);
    logo->addWidget(label("Mirrors","brand"));
    logo->addStretch();
    rail->addLayout(logo);
    auto content=new QVBoxLayout;
    content->setContentsMargins(0,0,0,0);
    content->setSpacing(0);
    split->addLayout(content,1);
    auto head = new QWidget;
    head->setObjectName("header");
    auto h = line();
    head->setLayout(h);
    h->setContentsMargins(20, 14, 20, 14);
    search = new QLineEdit;
    search->setMinimumWidth(185);
    search->setMaximumWidth(340);
    search->setPlaceholderText(t("Oyun veya prefix ara…", "Search games or prefixes…"));
    search->setClearButtonEnabled(true);
    search->addAction(ico("search"), QLineEdit::LeadingPosition);
    search->setText(query);
    connect(search, &QLineEdit::textChanged, this, [this](auto s) {
        query = s;
        refresh();
    });
    h->addWidget(search, 1);
    h->addStretch();
    auto addBtn = button(t("＋  Ekle", "＋  Add"), [this] { chooseFile(); }, "primary");
    h->addWidget(addBtn);
    auto fullscreen = button("⛶", [this] { enterTV(); });
    fullscreen->setToolTip(t("Tam ekran · F11", "Fullscreen · F11"));
    h->addWidget(fullscreen);
    content->addWidget(head);
    auto nav = new QWidget;
    auto n = line();
    nav->setLayout(n);
    n->setContentsMargins(24, 18, 24, 14);
    libraryBtn = button(
        t("Kütüphane", "Library"),
        [this] {
            trash = hiddenView = sandboxView = false;
            switchPage(0);
            selected.clear();
            search->clear();
            refresh();
        },
        "tab");
    hiddenBtn = button(t("Gizli","Hidden"),[this]{
        trash=sandboxView=false;
        hiddenView=true;
        switchPage(0);
        selected.clear();
        search->clear();
        refresh();
    },"tab");
    trashBtn = button(
        t("Çöp", "Trash"),
        [this] {
            hiddenView = sandboxView = false;
            trash = true;
            switchPage(0);
            selected.clear();
            search->clear();
            refresh();
        },
        "tab");
    auto item=[&](QPushButton *btn,Str glyph,bool tab=false){
        btn->setIcon(ico(glyph));
        btn->setIconSize({19,19});
        btn->setCheckable(tab);
        btn->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        rail->addWidget(btn);
    };
    item(libraryBtn,"view-grid",true);
    systemsBtn=button(t("Emülatörler","Emulators"),[this]{switchPage(2); populateSystems();},"tab");
    modsBtn=button("Mods",[this]{switchPage(1); populateMods();},"tab");
    item(systemsBtn,"gamepad",true);
    item(modsBtn,"layers",true);
    item(button(t("Arkadaşla Oyna","Play with a friend"),[this]{playTogether();},"tab"),"people");
    sandboxBtn=button("Sandbox",[this]{
        trash=hiddenView=false;
        sandboxView=true;
        switchPage(0);
        selected.clear();
        search->clear();
        refresh();
    },"tab");
    item(sandboxBtn,"shield",true);
    if(!feature("sandbox")) sandboxBtn->hide();
    item(button(t("Kaynaklar","Sources"),[this]{sourcePanel();},"tab"),"sources");
    item(button(t("Eklentiler","Plugins"),[this]{pluginsPanel();},"tab"),"plugin");
    rail->addStretch();
    item(hiddenBtn,"hidden",true);
    item(trashBtn,"user-trash",true);
    trashBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(trashBtn,&QWidget::customContextMenuRequested,this,[this](QPoint pos){
        QMenu menu(this);
        auto clear=menu.addAction(ico("user-trash"),t("Çöpü boşalt","Empty trash"),[this]{emptyTrash();});
        clear->setObjectName("emptyTrash");
        clear->setEnabled(deleting.isEmpty() && std::any_of(boxes.cbegin(),boxes.cend(),[](const Box &b){return b.trash;}));
        menu.exec(trashBtn->mapToGlobal(pos));
    });
    auto gear=button(t("Ayarlar","Settings"),[this]{settingsPanel();},"tab");
    gear->setAccessibleName(t("Ayarlar","Settings"));
    item(gear,"settings-configure");
    n->setSpacing(3);
    n->setContentsMargins(15,10,15,10);
    filterBox=new QComboBox;
    filterBox->setAccessibleName(t("Kaynak filtresi","Source filter"));
    connect(filterBox,&QComboBox::currentIndexChanged,this,[this](int i){changeFilter(i);});
    n->addWidget(filterBox);
    count = label("", "count");
    n->addWidget(count);
    n->addStretch();
    auto again = button(t("↻  Yenile", "↻  Refresh"), [this] { scanLaunchers(true); }, "bare");
    again->setToolTip(t("Steam, Heroic, Lutris ve Wine oyunlarını yeniden tara", "Scan Steam, Heroic, Lutris and Wine again"));
    n->addWidget(scanBtn = again);
    n->addWidget(emptyBtn = button({}, [this] { if (sandboxView) newSandbox(); else newBox(); }, "bare"));
    auto order = new QComboBox;
    order->addItems(
        {t("Son oynanan", "Recent"), t("Ad  A – Z", "Title  A – Z"), t("Oyun süresi", "Playtime")});
    order->setCurrentIndex(sortBy);
    connect(order, &QComboBox::currentIndexChanged, this, [this](int index) {
        sortBy = index;
        refresh();
    });
    n->addWidget(order);
    order->setMaximumWidth(160);
    content->addWidget(nav);
    message = label("", "note");
    message->setWordWrap(true);
    message->hide();
    content->addWidget(message);
    scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pages=new QStackedWidget;
    pages->addWidget(scroll);
    pages->addWidget(modsPage());
    pages->addWidget(systemsPage());
    content->addWidget(pages,1);
    footer = label("", "status");
    content->addWidget(footer);
    if (tray) {
        auto old = tray->contextMenu();
        auto menu = new QMenu(this);
        menu->addAction(t("Göster / gizle", "Show / hide"), [this] { toggle(); });
        menu->addAction(t("Çıkış", "Quit"), [this] {
            front();
            close();
        });
        tray->setContextMenu(menu);
        if (old)
            old->deleteLater();
    }
    refresh();
    setFocusPolicy(Qt::StrongFocus);
    setFocus();
}
void context(Str b, Str id) {
    QMenu m(this);
    if (boxes.value(b).trash) {
        auto state=prefixState(b);
        if (state==PrefixState::Present)
            m.addAction(t("Geri yükle", "Restore"), [this, b] { restore(b); });
        else m.addAction(folderStatus(state))->setEnabled(false);
        if (state!=PrefixState::Blocked)
            m.addAction(trashAction(state), [this, b] { emptyAction(b); })->setEnabled(canPurge(b));
    } else {
        if (!id.isEmpty()) {
            m.addAction(busy(b) && !made(b) ? t("Prefixi durdur", "Stop prefix") : t("Oyna", "Play"), [=, this] {
                if (busy(b) && !made(b))
                    stop(b);
                else
                    launch(id);
            });
            m.addAction(t("Dosya konumu", "Open location"),
                        [=, this] { reveal(QFileInfo(games.value(id).file).absolutePath()); });
            auto options = m.addAction(t("Başlatma seçenekleri", "Launch options"), [=, this] { launchEditor(id); });
            options->setEnabled(!jobs.contains(id));
            auto file=games[id].file;
            auto undo=!undoKey(file).isEmpty();
            if (!made(b)) m.addAction(undo?t("Çeviriyi geri al","Undo translation"):
                QFileInfo::exists(translationJob(file)+"/job.json")?t("Çeviriye devam et","Resume translation"):
                t("Oyunu çevir","Translate game"),[this,id,undo]{
                    if(undo) undoTranslation(id); else translateGame(id);
                })->setEnabled(!busy(b));
            if (!made(b) && feature("sandbox")) m.addAction(t("Tek kullanımlık sandbox’ta aç", "Open in a throwaway sandbox"), [=, this] { tryProgram(games.value(id).file, b); })->setEnabled(!busy(b));
            m.addAction(t("Düzenle ve kapak", "Edit and artwork"), [=, this] { editGame(id); });
            m.addAction(t("Başka prefixe taşı", "Move to prefix"), [=, this] { chooseBox(id); });
        }
        m.addAction(t("Prefix ayarları", "Prefix settings"), [=, this] { editBox(b); });
        m.addAction(t("EXE ekle", "Add EXE"), [=, this] { chooseFile(b); });
        m.addAction(t("Klasör ekle", "Add folder"), [=, this] { chooseFolder(b); })->setEnabled(!busy(b));
        m.addAction(t("Dosya ekle", "Add files"), [=, this] { chooseFiles(b); })->setEnabled(!busy(b));
        m.addAction(t("Kurulu programları bul", "Find installed programs"), [=, this] { detect(b, true); })->setEnabled(!busy(b));
        auto hideAction=m.addAction(ico("hidden"), boxes.value(b).hidden ?
            t("Kütüphanede göster","Show in library") : t("Prefixi gizle","Hide prefix"),
            [this,b]{toggleHidden(b);});
        hideAction->setObjectName("toggleHidden");
        hideAction->setVisible(!made(b));
        if (made(b)) m.addAction(ico("user-trash"), t("Yok et", "Destroy"), [this, b] { destroy(b); });
        if (!id.isEmpty() || members(b).isEmpty()) {
            m.addSeparator();
            m.addAction(t("Kaldır", "Remove"), [=, this] {
                if (id.isEmpty())
                    emptyAction(b);
                else
                    removeGame(id);
            });
        }
    }
    m.exec(QCursor::pos());
}
void restore(Str b) {
    if (!boxes.contains(b) || deleting.contains(b) || prefixState(b)!=PrefixState::Present)
        return;
    boxes[b].trash = false;
    focusPrefix(b);
    commit();
}
void activateSelected() {
    if (selected.isEmpty() || !shown.contains(selected)) {
        selected = shown.value(0);
        refresh();
        return;
    }
    if (trash) {
        restore(selected);
        return;
    }
    if (sources.contains(selected)) { playTitle(selected); return; }
    auto g = picked(selected);
    if (g.isEmpty())
        chooseFile(selected);
    else if (!jobs.contains(g))
        launch(g);
}
void cycleGame() {
    auto ids = members(selected);
    if (ids.size() > 1) {
        chosen[selected] = ids[(ids.indexOf(picked(selected)) + 1) % ids.size()];
        refresh();
    }
}
void navigate(int delta) {
    if (shown.isEmpty())
        return;
    int i = shown.indexOf(selected);
    i = i < 0 ? 0 : qBound(0, i + delta, int(shown.size() - 1));
    selected = shown[i];
    refresh();
    QTimer::singleShot(0, this, [this, i] {
        if (auto item = anchors.value(shown.value(i)))
            scroll->ensureWidgetVisible(item, 15, 90);
    });
}
void keyPressEvent(QKeyEvent *e) override {
    switch (e->key()) {
    case Qt::Key_PageUp: cycleFilter(-1); break;
    case Qt::Key_PageDown: cycleFilter(1); break;
    case Qt::Key_Left:
        navigate(-1);
        break;
    case Qt::Key_Right:
        navigate(1);
        break;
    case Qt::Key_Up:
        navigate(boxes.contains(selected) || headed(selected) ? -1 : -cols);
        break;
    case Qt::Key_Down:
        navigate(boxes.contains(selected) || headed(selected) ? 1 : cols);
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        activateSelected();
        break;
    case Qt::Key_Escape:
        search->clear();
        selected.clear();
        setFocus();
        refresh();
        break;
    case Qt::Key_Delete:
        if (!selected.isEmpty() && boxes.contains(selected)) {
            auto id = picked(selected);
            if (id.isEmpty())
                emptyAction(selected);
            else
                removeGame(id);
        }
        break;
    case Qt::Key_F:
        if (e->modifiers() & Qt::ControlModifier)
            search->setFocus();
        break;
    default:
        QWidget::keyPressEvent(e);
    }
}
void dragEnterEvent(QDragEnterEvent *e) override {
    if (!filesOf(e->mimeData()).isEmpty()) {
        e->setDropAction(Qt::CopyAction);
        e->accept();
    }
}
void dropEvent(QDropEvent *e) override {
    auto paths = filesOf(e->mimeData());
    if (paths.isEmpty())
        return;
    e->setDropAction(Qt::CopyAction);
    e->accept();
    auto b = sandboxTarget();
    if (sandboxView && b.isEmpty()) return;
    drop(b, paths);
}
int columns() const { return qMax(1, (width() - 240) / 250); }
void resizeEvent(QResizeEvent *) override {
    if (tv) tv->setGeometry(rect());
    if (scroll && columns() != cols)
        refresh();
}
QWidget *details(Str b) {
    auto w = new QWidget;
    w->setObjectName("tools");
    auto l = vbox(w, 13);
    auto id = picked(b);
    auto g = games.value(id);
    auto ids = members(b);
    auto head = line();
    head->addWidget(label(boxes[b].name, "h3"));
    head->addStretch();
    if (!trash && !undoKey(g.file).isEmpty()){
        auto undo=button(t("Çeviriyi geri al","Undo translation"),[this,id]{undoTranslation(id);},"bare");
        undo->setEnabled(!busy(b));
        head->addWidget(undo);
    }
    if (hiddenView) head->addWidget(button(t("Kütüphanede göster","Show in library"),[this,b]{toggleHidden(b);},"bare"));
    head->addWidget(label(boxes[b].runner, "muted"));
    l->addLayout(head);
    if (trash) {
        auto a = line();
        auto state=prefixState(b);
        if (state==PrefixState::Present) {
            a->addWidget(button(t("Geri yükle", "Restore"), [=, this] { restore(b); }, "primary"));
            a->addWidget(button(t("Klasörü aç", "Open folder"), [this,b] {
                if (prefixState(b)==PrefixState::Present) reveal(pref(b));
                else refresh();
            }));
        } else a->addWidget(label(folderStatus(state),"muted"));
        a->addStretch();
        if (state!=PrefixState::Blocked) {
            auto remove=button(trashAction(state), [=, this] { emptyAction(b); }, "danger");
            remove->setObjectName("trashRemove");
            remove->setEnabled(canPurge(b));
            a->addWidget(remove);
        }
        l->addLayout(a);
        return w;
    }
    auto row = line();
    if (!id.isEmpty()) {
        auto start = button(
            jobs.contains(id) && made(b) ? t("●  Çalışıyor", "●  Running") : jobs.contains(id) ? t("■  Durdur", "■  Stop") : t("▶  Oyna", "▶  Play"),
            [=, this] {
                if (!jobs.contains(id))
                    launch(id);
                else if (made(b))
                    note(closeInside());
                else
                    stop(b);
            },
            "primary");
        if (jobs.contains(id)) {
            start->setToolTip(t("Bu prefixte çalışan tüm uygulamaları kapatır.",
                                "Stops all applications in this prefix."));
        }
        row->addWidget(start);
        row->addWidget(
            button(t("Dosya konumu", "Location"), [=] { reveal(QFileInfo(g.file).absolutePath()); }));
        auto edit = button(t("Düzenle", "Edit"), [=, this] { editGame(id); });
        edit->setEnabled(!jobs.contains(id));
        row->addWidget(edit);
        if (!made(b)) row->addWidget(button(t("Taşı", "Move"), [=, this] { chooseBox(id); }));
        if (!made(b) && undoKey(g.file).isEmpty()) {
            auto tr = button(t("Çevir", "Translate"), [=, this] { translateGame(id); });
            tr->setEnabled(!busy(b));
            row->addWidget(tr);
        }
    }
    if (made(b)) {
        bool open = jobs.contains(deskJob(b));
        row->insertWidget(id.isEmpty() ? 0 : 1, button(open ? t("Sandbox’ı kapat", "Close sandbox") : t("Masaüstünü aç", "Open desktop"),
            [=, this] { if (open) stop(b); else openDesk(b); }, id.isEmpty() ? "primary" : ""));
    }
    row->addWidget(button(made(b) ? t("Sandbox ayarları", "Sandbox settings") : t("Prefix ayarları", "Prefix settings"), [this, b] { editBox(b); }));
    row->addWidget(button(t("＋ EXE", "＋ EXE"), [=, this] { chooseFile(b); }));
    auto folder = button(t("＋ Klasör", "＋ Folder"), [=, this] { chooseFolder(b); });
    folder->setEnabled(!busy(b));
    row->addWidget(folder);
    row->addStretch();
    auto rem = button(
        t("Kaldır", "Remove"),
        [=, this] {
            if (id.isEmpty())
                emptyAction(b);
            else
                removeGame(id);
        },
        "danger");
    rem->setEnabled(!busy(b));
    if (!made(b)) row->addWidget(rem);
    else {
        rem->deleteLater();
        row->addWidget(button(t("Yok et", "Destroy"), [this, b] { destroy(b); }, "danger"));
    }
    l->addLayout(row);
    return w;
}
void refresh() {
    if (!scroll) return;
    syncFilters();
    if (tv) {
        fillShelf(shelf.value(cursor));
        tv->update();
    }
    int oldPos = scroll->verticalScrollBar()->value();
    if (auto old = scroll->takeWidget()) {
        old->hide();
        old->deleteLater();
    }
    auto page = new QWidget;
    page->setObjectName("page");
    auto v = vbox(page, 0);
    v->setContentsMargins(20, 6, 20, 18);
    v->setSpacing(16);
    shown.clear();
    tiles.clear();
    anchors.clear();
    cols = columns();
    QMap<Str, qint64> usage, recent;
    int bin = 0, hiddenCount = 0, boxed = 0;
    const auto needle = searchKey(query);
    for (auto b : boxes) {
        if (b.trash)
            bin++;
        else if (made(b.id)) boxed++;
        else if (b.hidden) hiddenCount++;
        if (b.trash != trash || (!trash && (made(b.id) != sandboxView || (!sandboxView && (b.hidden!=hiddenView || (!hiddenView && !matches(b.id)))))))
            continue;
        bool match = searchKey(b.name).contains(needle);
        for (auto id : members(b.id)) {
            auto &g = games[id];
            if (searchKey(g.name).contains(needle)) {
                if (!match && !query.isEmpty())
                    chosen[b.id] = id;
                match = true;
            }
            usage[b.id] += g.seconds;
            recent[b.id] = std::max(recent.value(b.id), g.last);
        }
        if (match)
            shown << b.id;
    }
    if(!trash && !hiddenView && !sandboxView)for(auto id:sources.keys())
        if(matches(id) && searchKey(sourceName(id)).contains(needle)) shown<<id;
    libraryBtn->setChecked(pages->currentIndex()==0 && !trash && !hiddenView && !sandboxView);
    sandboxBtn->setChecked(pages->currentIndex()==0 && sandboxView);
    scanBtn->setVisible(!sandboxView);
    emptyBtn->setText(sandboxView ? t("＋  Yeni sandbox", "＋  New sandbox") : t("＋  Boş prefix", "＋  Empty prefix"));
    hiddenBtn->setChecked(pages->currentIndex()==0 && hiddenView);
    trashBtn->setChecked(pages->currentIndex()==0 && trash);
    trashBtn->setText(t("Çöp", "Trash") + (bin ? "  " + Str::number(bin) : ""));
    count->setText(Str::number(shown.size()));
    footer->setText(
        "●   " + standard() + "       ·       " + Str::number(trash ? bin : hiddenView ? hiddenCount : sandboxView ? boxed : boxes.size() - bin - hiddenCount - boxed) +
        (sandboxView ? " sandbox       ·       " : " prefix       ·       ") + Str::number(jobs.size()) + t(" çalışıyor", " running") +
        "       ·       " +
        (flag("pad", true) && pad ? padFamily(SDL_GetGamepadID(pad)) + t(" bağlı", " connected") : opt("hot", "Meta+Alt+M")));
    std::sort(shown.begin(), shown.end(), [&](auto a, auto b) {
        if (sources.contains(a) != sources.contains(b)) return boxes.contains(a);
        if (sources.contains(a)) {
            if (headed(a) != headed(b)) return headed(a);
            if (headed(a) && steamPrefix(a) != steamPrefix(b)) {
                int order = prefixTitle(steamPrefix(a)).localeAwareCompare(prefixTitle(steamPrefix(b)));
                return order ? order < 0 : steamPrefix(a) < steamPrefix(b);
            }
        }
        if (sortBy == 0 && recent[a] != recent[b])
            return recent[a] > recent[b];
        if (sortBy == 2 && usage[a] != usage[b])
            return usage[a] > usage[b];
        auto title=[&](Str id){return sources.contains(id)?sourceName(id):boxes.value(id).name;};
        int cmp=title(a).localeAwareCompare(title(b));
        return cmp ? cmp<0 : a<b;
    });
    if (shown.isEmpty()) {
        v->addStretch();
        if (!trash && !hiddenView && !sandboxView && query.isEmpty())
            v->addWidget(new Poster);
        v->addWidget(label(!query.isEmpty() ? t("Eşleşme yok", "No matches")
                           : sandboxView ? t("Sandbox yok", "No sandboxes")
                           : hiddenView ? t("Gizli prefix yok","No hidden prefixes")
                           : trash          ? t("Çöp boş", "Trash is empty")
                                            : t("İlk kartuşunu ekle", "Add your first cartridge"),
                           "h2"),
                     0, Qt::AlignHCenter);
        if (sandboxView && query.isEmpty()) {
            auto text = label(t("Güvenmediğin EXE’leri buraya bırak. Ayrı bir Windows masaüstünde birlikte çalışırlar, dosyalarını göremezler. İşin bitince Yok et.",
                                "Drop EXEs you do not trust here. They run together on a Windows desktop of their own and cannot see your files. Destroy it when you are done."), "muted");
            text->setWordWrap(true);
            text->setAlignment(Qt::AlignCenter);
            text->setFixedWidth(520);
            text->ensurePolished();
            text->setMinimumHeight(text->heightForWidth(520));
            v->addWidget(text, 0, Qt::AlignHCenter);
            v->addWidget(button(t("＋  Yeni sandbox", "＋  New sandbox"), [this] { newSandbox(); }, "primary"), 0, Qt::AlignHCenter);
        }
        if (!trash && !hiddenView && !sandboxView && query.isEmpty()) {

            v->addWidget(button(
                             t("＋  EXE seç", "＋  Choose EXE"), [this] { chooseFile(); }, "primary"),
                         0, Qt::AlignHCenter);
            v->addWidget(button(t("Steam, Heroic ve Lutris oyunlarımı bul", "Find my Steam, Heroic and Lutris games"),
                                [this] { scanLaunchers(true); }), 0, Qt::AlignHCenter);
        }
        v->addStretch();
    }
    QStringList external;
    for (const auto &b : shown) {
        if (sources.contains(b)) {
            external << b;
            continue;
        }
        auto ids = members(b);
        bool expanded = selected == b || (!needle.isEmpty() && !trash);
        auto header = new PrefixHeader;
        header->setObjectName("prefix");
        header->setCheckable(true);
        header->setChecked(expanded);
        header->setCursor(Qt::PointingHandCursor);
        header->setAcceptDrops(!trash);
        auto title = boxes[b].name + "     ·     " + Str::number(ids.size()) + " EXE";
        if (trash) {
            const auto status=folderStatus(prefixState(b));
            if (!status.isEmpty()) title=status+"   ·   "+title;
        }
        if (sandboxed(b) && !sandboxView) title += "     ·     Sandbox";
        if (!boxes[b].runner.isEmpty()) title += "     ·     " + boxes[b].runner;
        if (busy(b)) title += t("     ●  Çalışıyor", "     ●  Running");
        header->setText((expanded ? Str("▾    ") : Str("▸    ")) + (sandboxView ? "SANDBOX     /     " : "PREFIX     /     ") +
                        header->fontMetrics().elidedText(title, Qt::ElideRight, width()-225).replace("&","&&"));
        header->setAccessibleName("Prefix " + title);
        header->setToolTip(title);
        header->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(header,&QWidget::customContextMenuRequested,this,[this,b]{context(b,{});});
        connect(header,&QPushButton::clicked,this,[this,b]{
            selected = selected == b ? Str() : b;
            setFocus();
            refresh();
        });
        auto receive = [this,b](Str id) {
            QTimer::singleShot(0, this, [this,id,b]{
                if (sources.contains(id)) shareSteam(id,"box:"+b);
                else move(id,b);
            });
        };
        auto addFiles = [this,b](QStringList paths) {
            drop(b,paths);
        };
        header->receive = receive;
        header->addFiles = addFiles;
        anchors[b] = header;
        v->addWidget(header);
        if (!expanded) continue;
        if (!trash) {
            QHBoxLayout *cards = nullptr;
            int index = 0;
            for (const auto &id : ids) {
                if (index++ % cols == 0) {
                    if (cards) cards->addStretch();
                    cards = line();
                    cards->setSpacing(18);
                    v->addLayout(cards);
                }
                auto tile = new Tile;
                tile->b = b;
                tile->id = id;
                tile->title = games[id].name;
                tile->origin = badgeText(b);
                tile->setAccessibleName(tile->title + " · " + filterLabel("local") + " · " + boxes[b].name);
                tile->setToolTip(games[id].file);
                tile->active = jobs.contains(id);
                tile->current = selected == b && picked(b) == id;
                tile->subtitle = timeLabel(games[id].seconds);
                if (tile->active) tile->badge = t("●  Çalışıyor","●  Running");
                tile->art = artFor(id);
                tile->pick = [this,b,id]{ setFocus(); selected=b; chosen[b]=id; refresh(); };
                tile->action = [this,b,id]{
                    selected=b;
                    chosen[b]=id;
                    if (!jobs.contains(id)) launch(id);
                    else if (made(b)) note(closeInside());
                    else stop(b);
                };
                tile->menu = [this,b,id]{context(b,id);};
                tile->dropped = receive;
                tile->external = addFiles;
                cards->addWidget(tile);
                tiles << tile;
            }
            if (cards) cards->addStretch();
        }
        if (selected == b) v->addWidget(details(b));
    }
    showSources(v, external);
    if (!shown.isEmpty())
        v->addStretch();
    scroll->setWidget(page);
    scroll->verticalScrollBar()->setValue(oldPos);
}
