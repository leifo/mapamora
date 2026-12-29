#include "window.h"
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QSettings>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QTabBar>
#include <QColorDialog>
#include <QPainter>
#include <QPixmap>
#include "symbols.h"

#include <algorithm>
#include <QAction>
#include <QApplication>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QInputDialog>
#include <QKeyEvent>
#include <QPlainTextEdit>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QFrame>
#include <QKeySequence>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QScreen>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace mapamora {
namespace {
QStringList droppedFiles(const QMimeData* data) {
    QStringList paths;
    for (const auto& url:data->urls()) {
        const auto path=url.toLocalFile();
        if (url.isLocalFile() && QFileInfo(path).suffix().compare("mm",Qt::CaseInsensitive)==0)
            paths << path;
    }
    return paths;
}

QLabel* label(const QString& text, const char* name) {
    auto* l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(name);
    return l;
}

QToolButton* tool(QAction* action, bool withText=false) {
    auto* b = new QToolButton;
    b->setDefaultAction(action);
    b->setToolButtonStyle(withText ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    b->setIconSize(QSize(18,18));
    b->setAutoRaise(true);
    b->setFocusPolicy(Qt::NoFocus);
    b->setAccessibleName(action->text());
    return b;
}

QFrame* separator() {
    auto* f = new QFrame;
    f->setObjectName("separator");
    f->setFixedSize(1,21);
    return f;
}

QWidget* welcome(QAction* open,QAction* fresh) {
    auto* page = new QWidget;
    page->setObjectName("welcome");
    auto* box = new QVBoxLayout(page);
    box->setSpacing(10);
    auto* art = new QLabel;
    art->setPixmap(symbolIcon(Symbol::Brand).pixmap(64,64));
    auto* start = new QPushButton("Mindmap öffnen …");
    start->setCursor(Qt::PointingHandCursor);
    QObject::connect(start,&QPushButton::clicked,open,&QAction::trigger);
    box->addStretch();
    box->addWidget(art,0,Qt::AlignCenter);
    box->addWidget(label("Mapamora","title"),0,Qt::AlignCenter);
    box->addWidget(label("For the love of ideas.","tagline"),0,Qt::AlignCenter);
    box->addSpacing(14);
    auto* create=new QPushButton("Neue Mindmap");
    create->setObjectName("new");
    create->setCursor(Qt::PointingHandCursor);
    QObject::connect(create,&QPushButton::clicked,fresh,&QAction::trigger);
    auto* both=new QHBoxLayout;
    both->setSpacing(10);
    both->addStretch();
    both->addWidget(start);
    both->addWidget(create);
    both->addStretch();
    box->addLayout(both);
    box->addWidget(label("Oder eine .mm-Datei hierher ziehen","hint"),0,Qt::AlignCenter);
    box->addStretch();
    return page;
}

const char* windowCss = R"QSS(
    QWidget#main, QWidget#welcome { background: white; }
    QFrame#top { background: #f7f9fa; border-bottom: 1px solid #dfe5e8; }
    QFrame#bottom { background: #f7f9fa; border-top: 1px solid #e1e6e9; }
    QFrame#separator { background: #d7dfe3; }
    QLabel { color: #53636e; font-size: 13px; background: transparent; }
    QLabel#brand { font-size: 16px; font-weight: 600; color: #20343d; }
    QLabel#filename { color: #3b505e; padding-left: 7px; }
    QLabel#title { font-size: 30px; color: #183541; font-weight: 600; }
    QLabel#tagline { color: #56747a; font-size: 16px; }
    QLabel#hint { font-size: 13px; color: #64737b; }
    QLabel#status, QLabel#notice { font-size: 12px; color: #53646f; }
    QToolButton { font-size: 13px; color: #273f4a; padding: 6px 8px; border: 0; border-radius: 5px; background: transparent; }
    QToolButton:hover { background: #e6ecef; }
    QToolButton:pressed { background: #dce5eb; }
    QToolButton:checked { background: #dcefeb; color: #045e55; }
    QToolButton:disabled { color: #96a4ad; }
    QToolButton::menu-indicator { image: none; width: 0; }
    QPushButton { font-size: 14px; padding: 10px 24px; color: white; background: #08796f; border: 0; border-radius: 6px; }
    QPushButton:hover { background: #05665e; }
    QPushButton:focus { border: 2px solid #73bcb3; padding: 8px 22px; }
    QPushButton:pressed { background: #04544d; }
    QPushButton#new { background:#e4f2f1; color:#075e56; }
    QPushButton#new:hover { background:#d2eae7; }
)QSS";
} // namespace

Window::Window() {
    setWindowTitle("Mapamora");
    setWindowIcon(symbolIcon(Symbol::Brand));
    setAcceptDrops(true);
    setMinimumSize(720,360);
    const auto room = screen()->availableGeometry().size();
    resize(std::min(1360,int(room.width()*.91)),std::min(920,int(room.height()*.91)));

    QString dir=qEnvironmentVariable("MAPAMORA_SETTINGS_DIR");
    const QDir application(QCoreApplication::applicationDirPath());
    if (dir.isEmpty() && QFileInfo(application.filePath("portable.flag")).isFile())
        dir=application.filePath("settings");
    if (dir.isEmpty()) dir=QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    settings=new QSettings(QDir(dir).filePath("Mapamora.ini"),QSettings::IniFormat,this);
    fitOnOpen=settings->value("fitOnOpen",true).toBool();
    wheelScroll=settings->value("wheelScroll",false).toBool();
    confirmLeaf=settings->value("confirmLeaf",false).toBool();
    rememberWindow=settings->value("rememberWindow",false).toBool();
    if (rememberWindow) restoreGeometry(settings->value("geometry").toByteArray());

    auto* main = new QWidget;
    main->setObjectName("main");
    main->setStyleSheet(QString::fromLatin1(windowCss));
    setCentralWidget(main);
    auto* column = new QVBoxLayout(main);
    column->setSpacing(0);
    column->setContentsMargins(0,0,0,0);

    auto* bar = new QFrame;
    bar->setObjectName("top");
    auto* row = new QHBoxLayout(bar);
    row->setContentsMargins(16,8,10,8);
    row->setSpacing(5);
    auto* logo = new QLabel;
    logo->setPixmap(windowIcon().pixmap(24,24));
    row->addWidget(logo);
    row->addWidget(label("Mapamora","brand"));
    row->addSpacing(10);
    row->addWidget(separator());
    row->addSpacing(4);

    stack = new QStackedWidget;
    tabs=new QTabBar;
    tabs->setObjectName("documents");
    tabs->setExpanding(false);
    tabs->setElideMode(Qt::ElideMiddle);
    tabs->setTabsClosable(true);
    tabs->setFocusPolicy(Qt::NoFocus);
    tabs->setSelectionBehaviorOnRemove(QTabBar::SelectPreviousTab);
    tabs->setStyleSheet(
        "QTabBar { background:#edf2f4; }"
        "QTabBar::tab { background:#edf2f4; color:#48606c; padding:6px 12px; border-bottom:2px solid #dfe7ea; }"
        "QTabBar::tab:hover { background:#e2edee; }"
        "QTabBar::tab:selected { background:white; color:#075d56; border-bottom:2px solid #07786e; }");
    tabs->hide();
    connect(tabs,&QTabBar::currentChanged,this,&Window::selectTab);
    connect(tabs,&QTabBar::tabCloseRequested,this,&Window::closeTab);
    auto action = [this](const QString& name, const QList<QKeySequence>& keys, auto handler, bool forMap=true) {
        auto* a = new QAction(name,this);
        a->setShortcuts(keys);
        if (!keys.isEmpty()) a->setToolTip(name+"  ("+keys.first().toString(QKeySequence::NativeText)+")");
        connect(a,&QAction::triggered,this,handler);
        addAction(a);
        if (forMap) mapActions << a;
        return a;
    };
    auto* open = action("Öffnen",{QKeySequence::Open},[this]{chooseFile();},false);
    open->setIcon(symbolIcon(Symbol::Folder));
    row->addWidget(tool(open,true));
    auto* fresh=action("Neue Mindmap",{QKeySequence::New},[this]{newMap();},false);
    auto* store=action("Speichern",{QKeySequence::Save},[this]{save();});
    store->setIcon(symbolIcon(Symbol::Save));
    row->addWidget(tool(store,true));
    auto* saveAs=action("Speichern unter …",{QKeySequence("Ctrl+Shift+S")},[this]{save(true);});
    row->addWidget(separator());
    auto* change=action("Knoten bearbeiten",{QKeySequence("F2"),QKeySequence("Alt+Return")},[this]{edit();});
    change->setIcon(symbolIcon(Symbol::Edit));
    row->addWidget(tool(change));
    auto* formatMenu=new QMenu("Format",this);
    formatButton=new QToolButton;
    formatButton->setText("Aa");
    formatButton->setAccessibleName("Format");
    formatButton->setToolTip("Schrift und Farben");
    formatButton->setPopupMode(QToolButton::InstantPopup);
    formatButton->setMenu(formatMenu);
    formatButton->setFocusPolicy(Qt::NoFocus);
    row->addWidget(formatButton);
    auto applyStyle=[this](Style style,const QString& value) {
        view->apply(view->document().format(view->selection(),style,value),view->selected());
    };
    boldAction=action("Fett",{QKeySequence("Ctrl+B")},[applyStyle](bool on){applyStyle(Style::Bold,on?"true":"false");});
    italicAction=action("Kursiv",{QKeySequence("Ctrl+I")},[applyStyle](bool on){applyStyle(Style::Italic,on?"true":"false");});
    for (auto* toggle:{boldAction,italicAction}) {
        toggle->setCheckable(true);
        auto f=toggle->font();
        f.setBold(toggle==boldAction);
        f.setItalic(toggle==italicAction);
        toggle->setFont(f);
        formatMenu->addAction(toggle);
    }
    formatMenu->addSeparator();
    struct Swatch { const char *name,*ink,*paper; };
    const Swatch colors[]={
        {"Petrol","#07786e","#d6f1e9"},{"Blau","#21559a","#dcecff"},
        {"Violett","#6c46a5","#eee4ff"},{"Rot","#b32637","#fbdcde"},
        {"Orange","#aa460d","#ffe6cd"},{"Gold","#865f04","#fff0b8"},
        {"Grau","#53616c","#e5e9ec"},{"Schwarz","#000000","#000000"},
        {"Weiß","#ffffff","#ffffff"}
    };
    for (const auto style:{Style::Foreground,Style::Background}) {
        const bool ink=style==Style::Foreground;
        auto* choices=formatMenu->addMenu(ink?"Textfarbe":"Hintergrundfarbe");
        choices->addAction("Standard",this,[applyStyle,style]{applyStyle(style,{});});
        choices->addSeparator();
        for (const auto& color:colors) {
            const QString hex=ink?color.ink:color.paper;
            QPixmap image(18,18);
            image.fill(Qt::transparent);
            {
                QPainter painter(&image);
                painter.setRenderHint(QPainter::Antialiasing);
                painter.setBrush(QColor(hex));
                painter.setPen(QColor(0,0,0,45));
                painter.drawRoundedRect(QRectF(1,1,16,16),4,4);
            }
            choices->addAction(QIcon(image),color.name,this,[applyStyle,style,hex]{applyStyle(style,hex);});
        }
        choices->addSeparator();
        choices->addAction(action(ink?"Eigene Textfarbe …":"Eigene Hintergrundfarbe …",
            ink?QList<QKeySequence>{QKeySequence("Alt+Shift+F")}:QList<QKeySequence>{},
            [this,applyStyle,ink,style]{
                const auto& n=view->document().nodes[view->selected()];
                QColor initial(ink?n.foreground:n.background);
                if (!initial.isValid()) initial=ink?QColor("#18242c"):QColor(Qt::white);
                const auto color=QColorDialog::getColor(initial,this,ink?"Textfarbe":"Hintergrundfarbe");
                if (color.isValid()) applyStyle(style,color.name());
            }));
    }
    formatMenu->addSeparator();
    formatMenu->addAction(action("Farben und Schriftstil zurücksetzen",{},[applyStyle]{applyStyle(Style::Reset,{});}));
    connect(formatMenu,&QMenu::aboutToShow,this,[this]{
        if (view->selected()<0) return;
        const auto& n=view->document().nodes[view->selected()];
        boldAction->setChecked(n.bold);
        italicAction->setChecked(n.italic);
    });

    auto* linkAction=action("Hyperlink bearbeiten",{QKeySequence("Ctrl+K")},[this]{link();});
    linkAction->setIcon(symbolIcon(Symbol::Link));
    row->addWidget(tool(linkAction));
    auto* arrowAction=action("Pfeil zum zuletzt gewählten Knoten",{QKeySequence("Ctrl+L")},[this]{arrow();});
    arrowAction->setIcon(symbolIcon(Symbol::Arrow));
    row->addWidget(tool(arrowAction));
    iconMenu=new QMenu("Symbole",this);
    iconMenu->setObjectName("icons");
    auto* badges=action("Symbol wählen",{QKeySequence("Alt+I")},[this]{
        const auto point=view->mapFromScene(view->nodeBounds(view->selected()).bottomLeft());
        iconMenu->popup(view->viewport()->mapToGlobal(point));
    });
    badges->setIcon(badgeIcon("messagebox_warning"));
    row->addWidget(tool(badges));
    for (int i=-1;i<=9;++i) {
        const QString id=i<0?"messagebox_warning":"full-"+QString::number(i);
        auto* pick=iconMenu->addAction(badgeIcon(id),i<0?"Wichtig\t!":QString("Priorität %1\t%1").arg(i));
        pick->setData(id);
        connect(pick,&QAction::triggered,this,[this,id]{
            view->apply(view->document().addIcon(view->selection(),id),view->selected());
        });
    }
    iconMenu->addSeparator();
    iconMenu->addAction(action("Letztes Symbol entfernen",{QKeySequence("Backspace")},[this]{
        view->apply(view->document().removeIcons(view->selection(),false),view->selected());
    }));
    iconMenu->addAction(action("Alle Symbole entfernen",{},[this]{
        view->apply(view->document().removeIcons(view->selection(),true),view->selected());
    }));
    auto* find=action("Suchen",{QKeySequence::Find},[this]{showSearch();});
    find->setIcon(symbolIcon(Symbol::Find));
    row->addWidget(tool(find));
    auto* nextHit=action("Weitersuchen",{QKeySequence("Ctrl+G"),QKeySequence("F3")},[this]{findText(1);});
    auto* prevHit=action("Vorheriger Treffer",{QKeySequence("Ctrl+Shift+G"),QKeySequence("Shift+F3")},[this]{findText(-1);});
    filename = label({},"filename");
    filename->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    row->addWidget(filename,1);

    auto* smaller = action("Verkleinern",{QKeySequence("Ctrl+-"),QKeySequence("Alt+Down")},[this]{view->zoomBy(1/1.2);});
    smaller->setIcon(symbolIcon(Symbol::Minus));
    row->addWidget(tool(smaller));
    auto* reset = action("Originalgröße",{QKeySequence("Ctrl+1")},[this]{view->actualSize();});
    scale = tool(reset);
    scale->setToolButtonStyle(Qt::ToolButtonTextOnly);
    scale->setFixedWidth(65);
    row->addWidget(scale);
    auto* larger = action("Vergrößern",{QKeySequence("Ctrl++"),QKeySequence("Ctrl+="), QKeySequence("Alt+Up")},[this]{view->zoomBy(1.2);});
    larger->setIcon(symbolIcon(Symbol::Plus));
    row->addWidget(tool(larger));
    auto* fitAction = action("Einpassen",{QKeySequence("Ctrl+0")},[this]{view->fitMap();});
    fitAction->setIcon(symbolIcon(Symbol::Fit));
    row->addWidget(tool(fitAction,true));
    row->addSpacing(4);
    row->addWidget(separator());

    auto* more = new QToolButton;
    more->setIcon(symbolIcon(Symbol::More));
    more->setAccessibleName("Menü");
    more->setToolTip("Menü");
    more->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(this);
    menu->addActions({fresh,open,store,saveAs});
    menu->addAction(action("Tab schließen",{QKeySequence("Ctrl+W")},[this]{closeTab(tabs->currentIndex());}));
    auto cycle=[this](int step){
        if (tabs->count()>1) tabs->setCurrentIndex((tabs->currentIndex()+step+tabs->count())%tabs->count());
    };
    menu->addAction(action("Vorherige Map",{QKeySequence("Ctrl+PgUp"),QKeySequence("Ctrl+Shift+Tab")},[cycle]{cycle(-1);}));
    menu->addAction(action("Nächste Map",{QKeySequence("Ctrl+PgDown"),QKeySequence("Ctrl+Tab")},[cycle]{cycle(1);}));
    menu->addSeparator();
    undoAction=action("Rückgängig",{QKeySequence::Undo},[this]{view->undo();});
    redoAction=action("Wiederholen",{QKeySequence("Ctrl+Y"),QKeySequence("Ctrl+Shift+Z")},[this]{view->redo();});
    menu->addActions({undoAction,redoAction});
    editMenu=menu->addMenu("Knoten");
    editMenu->addAction(change);
    editMenu->addAction(action("Unterknoten einfügen",{QKeySequence("Ins")},[this]{edit({},true);}));
    editMenu->addAction(action("Knoten danach",{QKeySequence("Return"),QKeySequence("Enter")},
                               [this]{edit({},true,Placement::After);}));
    editMenu->addAction(action("Knoten davor",{QKeySequence("Shift+Return"),QKeySequence("Shift+Enter")},
                               [this]{edit({},true,Placement::Before);}));
    eraseAction=action("Löschen",{QKeySequence("Del")},[this]{eraseNode();});
    editMenu->addAction(eraseAction);
    editMenu->addSeparator();
    cutAction=action("Zweig ausschneiden",{QKeySequence::Cut},[this]{view->copyBranch(true);});
    editMenu->addAction(cutAction);
    editMenu->addAction(action("Zweige kopieren",{QKeySequence::Copy},[this]{view->copyBranch();}));
    editMenu->addAction(action("Einfügen",{QKeySequence::Paste},[this]{view->pasteBranch();}));
    editMenu->addAction(action("Als Text einfügen",{QKeySequence("Ctrl+Shift+V")},[this]{view->pasteBranch(true);}));
    editMenu->addAction(action("Nach oben verschieben",{QKeySequence("Ctrl+Up")},[this]{view->reorder(-1);}));
    editMenu->addAction(action("Nach unten verschieben",{QKeySequence("Ctrl+Down")},[this]{view->reorder(1);}));
    editMenu->addAction(action("Knotentext kopieren",{QKeySequence("Ctrl+Shift+C")},[this]{view->copyText();}));
    editMenu->addSeparator();
    editMenu->addMenu(formatMenu);
    editMenu->addMenu(iconMenu);
    editMenu->addAction(linkAction);
    editMenu->addAction(action("Datei verlinken …",{QKeySequence("Ctrl+Shift+K")},[this] {
        const int index=view->selected();
        if (index<0 || view->document().nodes[index].encrypted) return;
        const auto file=QFileDialog::getOpenFileName(this,"Datei verlinken",
            currentPath.isEmpty()?QString():QFileInfo(currentPath).absolutePath(),
            "FreeMind (*.mm *.MM);;Alle Dateien (*)");
        if (file.isEmpty()) return;
        const auto url=QUrl::fromLocalFile(file).toString(QUrl::FullyEncoded);
        view->apply(view->document().setLink(index,url),index);
    }));
    editMenu->addAction(action("Interner Link zum Ziel",{QKeySequence("Alt+L")},[this]{internalLink();}));
    followAction=action("Hyperlink öffnen",{QKeySequence("Ctrl+Return"),QKeySequence("Ctrl+Enter")},[this]{follow();});
    editMenu->addAction(followAction);
    editMenu->addAction(arrowAction);
    auto* arrows=editMenu->addMenu("Pfeil entfernen");
    connect(arrows,&QMenu::aboutToShow,this,[this,arrows]{fillArrows(arrows);});
    menu->addSeparator();
    menu->addActions({find,nextHit,prevHit});
    menu->addSeparator();
    auto* fold = action("Zweig umschalten",{},[this]{view->toggleSelected();});
    fold->setText("Zweig umschalten\tLeertaste");
    menu->addAction(fold);
    menu->addAction(action("Alle Zweige öffnen",{QKeySequence("Ctrl+Shift+O")},[this]{view->expandAll();}));
    menu->addSeparator();
    menu->addAction(fitAction);
    menu->addAction(reset);
    menu->addAction(action("Zur Wurzel",{QKeySequence("Home")},[this]{view->centerRoot();}));
    menu->addAction(action("Vollbild",{QKeySequence("F11")},[this]{toggleFullscreen();},false));
    action("Vollbild verlassen",{QKeySequence("Esc")},[this]{if (findBar->isVisible()) { findBar->hide(); view->setFocus(); return; } view->cancelMove(); if (!view->sources().empty()) view->clearSelectionGroup(); else if (isFullScreen()) showNormal();},false);
    menu->addSeparator();
    menu->addAction(action("Einstellungen …",{QKeySequence("Ctrl+,")},[this]{preferences();},false));
    menu->addAction(action("Bedienung",{QKeySequence("F1")},[this] {
        QMessageBox::information(this,"Mapamora · Bedienung",
            "F2    Knoten bearbeiten    ·    Tippen ersetzt den Text\n"
            "Einfg    Unterknoten    ·    Enter    Knoten danach\n"
            "Umschalt+Enter    Knoten davor, im Text Zeilenumbruch\n"
            "Entf    Löschen    ·    Strg+Z / Strg+Y    Rückgängig / Wiederholen\n"
            "Strg+X / C / V    Zweig ausschneiden, kopieren, einfügen\n"
            "Strg+↑ / ↓    Zweig verschieben    ·    Ziehen mit Strg kopiert\n"
            "Alt+I    Symbol, dann ! oder Ziffer    ·    Rücktaste    Letztes Symbol entfernen\n"
            "Strg+B / I    Fett / kursiv    ·    Alt+Umschalt+F    Textfarbe\n"
            "Strg+F    Suchen    ·    Strg+G oder F3    Weiter    ·    Umschalt+F3    Zurück\n"
            "Strg+K    Hyperlink ändern    ·    Strg+Enter    Link öffnen\n"
            "Alt+L    Interner Link    ·    Strg+Umschalt+K    Datei verlinken\n"
            "Strg+L    Pfeil setzen. Erst Quelle, dann Strg+Klick aufs Ziel.\n"
            "Rechtsklick    Knotenmenü mit „Pfeil entfernen“\n\n"
            "Pfeiltasten    Navigieren    ·    Pos1    Zur Wurzel\n"
            "Leertaste oder Doppelklick    Zweig umschalten\n"
            "Mausrad    Zoomen    ·    Hintergrund ziehen    Verschieben\n"
            "Strg+0    Einmal einpassen    ·    Strg+1    100 %    ·    F11    Vollbild\n\n"
            "Strg+N    Neu    ·    Strg+O    Öffnen    ·    Strg+S    Speichern\n"
            "Strg+Bild auf / ab    Tab wechseln    ·    Strg+W    Tab schließen\n"
            "Strg+,    Einstellungen    ·    Strg+Umschalt+S    Speichern unter …\n"
            "Beim Überschreiben bleibt der letzte Stand als .mm.bak erhalten.");
    },false));
    menu->addAction(action("Über Mapamora",{},[this] {
        const QString sha=QStringLiteral(MAPAMORA_COMMIT);
        const auto revision=sha.isEmpty()?QString("Lokaler Build"):
            QString("<a href='https://github.com/leifo/mapamora/commit/%1'>%2</a>").arg(sha,sha.left(8));
        QMessageBox::about(this,"Über Mapamora",
            QStringLiteral("<b>Mapamora " MAPAMORA_VERSION "." MAPAMORA_BUILD "</b><br>For the love of ideas."
                           "<p>Editor für einfache FreeMind-1.0.1-Maps.</p>"
                           "<p>Qt %1 · " MAPAMORA_DATE " · %2</p>"
                           "<p>Einstellungen<br>%3</p>").arg(QString::fromLatin1(qVersion()),revision,
                               QDir::toNativeSeparators(settings->fileName()).toHtmlEscaped()));
    },false));
    menu->addSeparator();
    menu->addAction(action("Beenden",{QKeySequence("Ctrl+Q")},[this]{close();},false));
    more->setMenu(menu);
    row->addWidget(more);
    column->addWidget(bar);
    column->addWidget(tabs);

    findBar=new QFrame;
    findBar->setObjectName("top");
    auto* line=new QHBoxLayout(findBar);
    line->setContentsMargins(15,5,12,5);
    line->addWidget(label("Suchen","status"));
    search=new QLineEdit;
    search->setObjectName("search");
    search->setPlaceholderText("Text oder Hyperlink");
    search->setClearButtonEnabled(true);
    search->setStyleSheet("QLineEdit { padding:5px; background:white; color:#1e3640; border:1px solid #9db5ba; border-radius:4px; }");
    line->addWidget(search,1);
    hits=label({},"status");
    hits->setObjectName("hits");
    line->addWidget(hits);
    for (auto* a:{prevHit,nextHit}) {
        auto* button=tool(a);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        line->addWidget(button);
    }
    auto* closeSearch=new QToolButton;
    closeSearch->setText("×");
    closeSearch->setAccessibleName("Suche schließen");
    line->addWidget(closeSearch);
    connect(closeSearch,&QToolButton::clicked,this,[this]{findBar->hide();view->setFocus();});
    connect(search,&QLineEdit::textChanged,this,[this]{findText(0);});
    column->addWidget(findBar);
    findBar->hide();
    stack->addWidget(welcome(open,fresh));
    view=makeView();
    column->addWidget(stack,1);
    auto* status = new QFrame;
    status->setObjectName("bottom");
    auto* bottom = new QHBoxLayout(status);
    bottom->setContentsMargins(16,6,16,6);
    bottom->setSpacing(7);
    auto* tree = new QLabel;
    tree->setPixmap(symbolIcon(Symbol::Tree).pixmap(15,15));
    bottom->addWidget(tree);
    details = label({},"status");
    bottom->addWidget(details);
    info = label({},"notice");
    info->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    bottom->addWidget(info,1);
    state=label({},"status");
    bottom->addWidget(state);
    column->addWidget(status);

    refresh();
    qApp->installEventFilter(this);
}

namespace {
class Editor final : public QPlainTextEdit {
public:
    bool saveNow=false;
    void keyPressEvent(QKeyEvent* e) override {
        if (e->key()==Qt::Key_Escape) { static_cast<QDialog*>(window())->reject(); return; }
        if (e->matches(QKeySequence::Save) ||
            ((e->key()==Qt::Key_Return || e->key()==Qt::Key_Enter) && !(e->modifiers()&Qt::ShiftModifier))) {
            saveNow=e->matches(QKeySequence::Save);
            static_cast<QDialog*>(window())->accept();
            return;
        }
        QPlainTextEdit::keyPressEvent(e);
    }
};
}

void Window::edit(const QString& typed,bool create,Placement where) {
    const auto& d=view->document();
    const auto index=view->selected();
    if (index<0) return;
    const auto& n=d.nodes[index];
    if (!index) where=Placement::Child;
    if ((!create && !n.editable()) || (create && d.nodes[where==Placement::Child?index:n.parent].encrypted)) {
        QMessageBox::information(this,"Geschützter Inhalt",
            "Rich-Text-Beschriftungen und verschlüsselte Inhalte bleiben im Original erhalten. "
            "Mapamora bearbeitet in dieser Version nur einfache Texte.");
        return;
    }
    const auto title=!create?"Knoten bearbeiten":where==Placement::Child?"Unterknoten einfügen":
                     where==Placement::Before?"Knoten davor einfügen":"Knoten danach einfügen";
    QDialog panel(this,Qt::Dialog|Qt::FramelessWindowHint);
    panel.setObjectName("editor");
    panel.setWindowTitle(title);
    panel.setStyleSheet(
        "QDialog#editor { background:#f6faf9; border: 2px solid #08796f; }"
        "QLabel { color:#435862; font-size:12px; } QLabel#caption {font-weight:600; color:#075d56; font-size:13px;}"
        "QPlainTextEdit { background:white; color:#18242c; border:1px solid #b6d2cf; padding:4px;"
        "font-size:15px; selection-background-color:#05776f; selection-color:white; }"
        "QPushButton { background:#e5efee; color:#154540; border:0; border-radius:4px; padding:6px 12px; }"
        "QPushButton#ok {background:#07786e; color:white;} QPushButton:hover {background:#c9e6e3;}"
        "QPushButton#ok:hover {background:#005e58;}");
    auto* layout=new QVBoxLayout(&panel);
    layout->setContentsMargins(12,10,12,10);
    layout->addWidget(label(title,"caption"));
    auto* field=new Editor;
    field->setAccessibleName(title);
    field->setTabChangesFocus(true);
    field->setAcceptDrops(false);
    const auto text=!typed.isNull()?typed:create?QString():n.text;
    field->setPlainText(text);
    field->moveCursor(QTextCursor::End);
    layout->addWidget(field);
    auto* buttons=new QHBoxLayout;
    buttons->addWidget(label("Umschalt+Enter für Zeilenumbruch","hint"));
    buttons->addStretch();
    auto* cancel=new QPushButton("Abbrechen");
    auto* ok=new QPushButton("OK");
    ok->setObjectName("ok");
    ok->setDefault(true);
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    layout->addLayout(buttons);
    connect(cancel,&QPushButton::clicked,&panel,&QDialog::reject);
    connect(ok,&QPushButton::clicked,&panel,&QDialog::accept);
    const auto loc=view->viewport()->mapToGlobal(view->mapFromScene(view->nodeBounds(index).topLeft()));
    auto* monitor=QGuiApplication::screenAt(loc);
    const auto room=(monitor?monitor:screen())->availableGeometry().adjusted(6,6,-6,-6);
    const auto width=std::min(room.width(),text.size()>100?600:480);
    const auto lines=std::min(16,int(text.count('\n')+text.size()/54));
    panel.resize(width,std::min(room.height(),133+lines*21));
    panel.move(std::clamp(loc.x()-16,room.x(),std::max(room.x(),room.right()-panel.width())),
               std::clamp(loc.y()-39,room.y(),std::max(room.y(),room.bottom()-panel.height())));
    field->setFocus();
    if (panel.exec()!=QDialog::Accepted) return;
    const auto value=field->toPlainText();
    if (!create && typed.isNull() && !field->document()->isModified()) {
        if (field->saveNow) save();
        return;
    }
    int next=index;
    const auto bytes=create?d.insert(index,where,value,next):d.rename(index,value);
    view->apply(bytes,next);
    if (field->saveNow) save();
}
void Window::eraseNode() {
    const auto& d=view->document();
    const auto index=view->selected();
    if (index<=0) return;
    const auto& n=d.nodes[index];
    const int count=n.after-index;
    if (count>1 || !n.editable() || confirmLeaf) {
        QMessageBox box(QMessageBox::Question,"Zweig löschen",
            count>1?QString("Diesen Zweig mit %1 Knoten löschen?").arg(count):
                    n.editable()?QString("Diesen Knoten löschen?"):QString("Diesen Knoten mit Zusatzinhalten löschen?"),QMessageBox::NoButton,this);
        auto* remove=box.addButton("Löschen",QMessageBox::DestructiveRole);
        box.setDefaultButton(box.addButton("Abbrechen",QMessageBox::RejectRole));
        box.exec();
        if (box.clickedButton()!=remove) return;
    }
    int next=n.parent;
    for (int i:d.nodes[n.parent].children) {
        if (d.nodes[i].left!=n.left || i==index) continue;
        if (i>index) { next=i-count; break; }
        next=i;
    }
    view->apply(d.remove(index),next);
}
void Window::showSearch() {
    if (!view->document().count()) return;
    findBar->show();
    search->setFocus();
    search->selectAll();
    findText(0);
}
void Window::findText(int direction) {
    if (direction && search->text().isEmpty()) { showSearch(); return; }
    const auto found=view->document().matches(search->text());
    if (found.empty()) {
        hits->setText(search->text().isEmpty()?QString():QStringLiteral("Keine Treffer"));
        if (direction) findBar->show();
        return;
    }
    const int selected=view->selected();
    int next=int(std::lower_bound(found.begin(),found.end(),selected)-found.begin());
    const int total=int(found.size());
    if (direction<0) next=(next+total-1)%total;
    else if (direction>0 && next<total && found[next]==selected) ++next;
    next%=total;
    hits->setText(QString("%1 / %2").arg(next+1).arg(total));
    if (found[next]!=selected) view->jump(found[next]);
}
void Window::internalLink() {
    if (view->sources().size()!=1) {
        QMessageBox::information(this,"Interner Link","Quelle anklicken und das Ziel mit Strg+Klick hinzufügen.");
        return;
    }
    const auto& d=view->document();
    const int source=view->sources().front();
    const int target=view->selected();
    if (!d.nodes[source].link.isEmpty() && QMessageBox::question(this,"Hyperlink",
          "Vorhandenen Link an der Quelle ersetzen?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
    view->apply(d.linkTo(source,target),source);
}

void Window::link() {
    const auto& d=view->document();
    const int index=view->selected();
    if (index<0) return;
    if (d.nodes[index].encrypted) {
        QMessageBox::information(this,"Hyperlink","Dieser Knoten ist verschlüsselt.");
        return;
    }
    QInputDialog input(this);
    input.setInputMode(QInputDialog::TextInput);
    input.setWindowTitle("Hyperlink bearbeiten");
    input.setLabelText("Adresse oder #Knoten-ID eingeben. Leer lassen entfernt den Link.");
    input.setTextValue(d.nodes[index].link);
    input.setOkButtonText("Übernehmen");
    input.setCancelButtonText("Abbrechen");
    input.resize(540,input.sizeHint().height());
    if (input.exec()==QDialog::Accepted)
        view->apply(d.setLink(index,input.textValue().trimmed()),index);
}
void Window::follow() {
    const auto& d=view->document();
    const auto link=d.nodes[view->selected()].link;
    if (link.isEmpty()) return;
    if (link.startsWith('#')) {
        const auto target=d.ids.value(link.mid(1),-1);
        if (target>=0) view->jump(target);
        else QMessageBox::information(this,"Hyperlink","Zielknoten nicht gefunden.");
        return;
    }
    QUrl url(link);
    if (url.isRelative() && !currentPath.isEmpty())
        url=QUrl::fromLocalFile(currentPath).resolved(url);
    if (url.isValid() && url.isLocalFile() && url.host().isEmpty() && !url.hasQuery()) {
        const QString path=QDir::fromNativeSeparators(url.toLocalFile());
        if (!path.startsWith("//") && QDir::isAbsolutePath(path) &&
            path.endsWith(".mm",Qt::CaseInsensitive)) {
            QMessageBox box(QMessageBox::Question,"Verknüpfte Map",{},QMessageBox::NoButton,this);
            box.setTextFormat(Qt::PlainText);
            box.setText("Diese Map in Mapamora öffnen?\n\n"+QDir::toNativeSeparators(path));
            auto* open=box.addButton("Öffnen",QMessageBox::AcceptRole);
            box.setDefaultButton(box.addButton("Abbrechen",QMessageBox::RejectRole));
            box.exec();
            if (box.clickedButton()==open && openFile(path) && url.hasFragment()) {
                const int target=view->document().ids.value(url.fragment(QUrl::FullyDecoded),-1);
                if (target>=0) view->jump(target);
                else QMessageBox::information(this,"Hyperlink","Zielknoten nicht gefunden.");
            }
            return;
        }
    }
    if (!url.isValid() || !QStringList{"https","http","mailto"}.contains(url.scheme())) {
        QMessageBox::information(this,"Hyperlink","Diese Adresse bleibt gespeichert. "
           "Mapamora öffnet lokale .mm-Dateien, Webadressen, E-Mail-Adressen und interne Knotenverweise.");
        return;
    }
    QMessageBox box(QMessageBox::Question,"Hyperlink öffnen",{},QMessageBox::NoButton,this);
    box.setTextFormat(Qt::PlainText);
    box.setText("Mit der Standardanwendung öffnen?\n\n"+url.toString(QUrl::FullyEncoded));
    auto* open=box.addButton("Öffnen",QMessageBox::AcceptRole);
    box.setDefaultButton(box.addButton("Abbrechen",QMessageBox::RejectRole));
    box.exec();
    if (box.clickedButton()==open && !QDesktopServices::openUrl(url))
        QMessageBox::warning(this,"Hyperlink","Die Adresse konnte nicht geöffnet werden.");
}
void Window::arrow() {
    const auto& d=view->document();
    const auto target=view->selected();
    if (view->sources().empty()) {
        QMessageBox::information(this,"Knoten verbinden",
            "Quelle anklicken und das Ziel mit Strg+Klick hinzufügen. Dann Strg+L drücken.\n\n"
            "Bei mehreren Quellen zeigen alle Pfeile zum zuletzt gewählten Knoten.");
        return;
    }
    if (!view->apply(d.connectNodes(view->sources(),target),target))
        view->clearSelectionGroup();
}
void Window::fillArrows(QMenu* menu) {
    menu->clear();
    const auto& d=view->document();
    const int index=view->selected();
    if (index<0) return;
    for (int i=0;i<d.count();++i) {
        const auto& n=d.nodes[i];
        for (int j=0;j<int(n.arrows.size());++j) {
            const auto& a=n.arrows[j];
            const int to=d.ids.value(a.destination,-1);
            if (i!=index && to!=index) continue;
            auto title=(n.text.left(34)+" → "+(to>=0?d.nodes[to].text.left(34):a.destination)).simplified();
            title.replace("&","&&");
            menu->addAction(title,this,[this,i,j,index]{
                view->apply(view->document().removeArrow(i,j),index);
            });
        }
    }
    if (menu->actions().isEmpty()) menu->addAction("Keine Pfeile an diesem Knoten")->setEnabled(false);
}

MapView* Window::makeView() {
    auto* page=new MapView;
    page->wheelScroll=wheelScroll;
    page->activateLink=[this]{follow();};
    page->typing=[this](const QString& text){edit(text);};
    page->context=[this](const QPoint& point){editMenu->popup(point);};
    page->changed=[this,page]{if (view==page) refresh();};
    stack->addWidget(page);
    return page;
}

int Window::tabFor(const QString& path) const {
    for (int i=0;i<tabs->count();++i) {
        const auto other=tabs->tabData(i).toString();
        if (!other.isEmpty() && (path==other || QFileInfo(path)==QFileInfo(other))) return i;
    }
    return -1;
}

void Window::selectTab(int index) {
    if (index<0 || index>=tabs->count()) return;
    view->cancelMove();
    findBar->hide();
    const QSignalBlocker silence(search);
    search->clear();
    hits->clear();
    currentPath=tabs->tabData(index).toString();
    view=static_cast<MapView*>(stack->widget(index+1));
    stack->setCurrentWidget(view);
    view->setFocus();
    refresh();
}

void Window::addMap(Document d,const QString& path) {
    const QSignalBlocker blocked(tabs);
    if (tabs->count()) makeView();
    const int i=tabs->addTab(QString());
    tabs->setTabData(i,path);
    if (path.isEmpty()) stack->widget(i+1)->setProperty("number",++untitled);
    tabs->setCurrentIndex(i);
    tabs->show();
    centralWidget()->layout()->activate();
    selectTab(i);
    view->showMap(std::move(d),path.isEmpty());
    if (!fitOnOpen) {
        view->actualSize();
        view->centerRoot();
    }
}

void Window::closeTab(int index) {
    if (index<0 || index>=tabs->count()) return;
    tabs->setCurrentIndex(index);
    if (!mayLeave()) return;
    const QSignalBlocker blocked(tabs);
    auto* closing=view;
    closing->changed={};
    stack->removeWidget(closing);
    closing->deleteLater();
    tabs->removeTab(index);
    if (tabs->count()) {
        selectTab(tabs->currentIndex());
    } else {
        currentPath.clear();
        view=makeView();
        tabs->hide();
        findBar->hide();
        stack->setCurrentIndex(0);
        filename->clear();
        filename->setToolTip({});
        info->clear();
        info->setToolTip({});
        state->setStyleSheet({});
        setWindowTitle("Mapamora");
        refresh();
    }
}

void Window::preferences() {
    QDialog panel(this);
    panel.setWindowTitle("Einstellungen");
    auto* layout=new QVBoxLayout(&panel);
    layout->setContentsMargins(18,16,18,16);
    layout->setSpacing(12);
    auto toggle=[layout](const QString& title,const char* name,bool value){
        auto* check=new QCheckBox(title);
        check->setObjectName(name);
        check->setChecked(value);
        layout->addWidget(check);
        return check;
    };
    auto* fit=toggle("Map beim Öffnen einmal einpassen (sonst 100 %)","fit",fitOnOpen);
    auto* scroll=toggle("Mausrad zum Scrollen verwenden (Strg+Mausrad zoomt)","scroll",wheelScroll);
    auto* confirm=toggle("Auch beim Löschen einzelner Knoten nachfragen","confirm",confirmLeaf);
    auto* remember=toggle("Fenstergröße und Position merken","geometry",rememberWindow);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Cancel)->setText("Abbrechen");
    connect(buttons,&QDialogButtonBox::accepted,&panel,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&panel,&QDialog::reject);
    layout->addWidget(buttons);
    if (panel.exec()!=QDialog::Accepted) return;
    settings->setValue("fitOnOpen",fitOnOpen=fit->isChecked());
    settings->setValue("wheelScroll",wheelScroll=scroll->isChecked());
    settings->setValue("confirmLeaf",confirmLeaf=confirm->isChecked());
    settings->setValue("rememberWindow",rememberWindow=remember->isChecked());
    if (!rememberWindow) settings->remove("geometry");
    for (int i=1;i<stack->count();++i)
        static_cast<MapView*>(stack->widget(i))->wheelScroll=wheelScroll;
    settings->sync();
    if (settings->status()!=QSettings::NoError)
        QMessageBox::warning(this,"Einstellungen","Die Einstellungen gelten nur für diese Sitzung. Schreibzugriff fehlt.");
}
bool Window::mayLeave() {
    if (!view->dirty()) return true;
    QMessageBox box(QMessageBox::Question,"Ungespeicherte Änderungen",{},QMessageBox::NoButton,this);
    box.setTextFormat(Qt::PlainText);
    box.setText(QString("Änderungen an „%1“ speichern?").arg(currentPath.isEmpty()?"Neue Mindmap":QFileInfo(currentPath).fileName()));
    auto* yes=box.addButton("Speichern",QMessageBox::AcceptRole);
    auto* no=box.addButton("Verwerfen",QMessageBox::DestructiveRole);
    box.addButton("Abbrechen",QMessageBox::RejectRole);
    box.setDefaultButton(yes);
    box.exec();
    if (box.clickedButton()==no) return true;
    return box.clickedButton()==yes && save();
}
void Window::closeEvent(QCloseEvent* e) {
    for (int i=0;i<tabs->count();++i) {
        if (!static_cast<MapView*>(stack->widget(i+1))->dirty()) continue;
        tabs->setCurrentIndex(i);
        if (!mayLeave()) { e->ignore(); return; }
    }
    if (rememberWindow && !isFullScreen()) settings->setValue("geometry",saveGeometry());
    e->accept();
}

bool Window::save(bool as) {
    if (!view->document().count()) return false;
    QString target=currentPath;
    if (as || target.isEmpty()) {
        QFileDialog dialog(this,"Mindmap speichern",target.isEmpty()?"Mindmap.mm":target,"FreeMind (*.mm)");
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix("mm");
        if (dialog.exec()!=QDialog::Accepted || dialog.selectedFiles().isEmpty()) return false;
        target=dialog.selectedFiles().first();
        if (QFileInfo(target).suffix().compare("mm",Qt::CaseInsensitive)!=0) {
            QMessageBox::warning(this,"Speichern","Bitte einen Dateinamen mit der Endung .mm wählen.");
            return false;
        }
    }
    const int other=tabFor(target);
    if (other>=0 && other!=tabs->currentIndex()) {
        QMessageBox::warning(this,"Speichern","Die Zieldatei ist bereits in einem anderen Tab geöffnet.");
        return false;
    }
    QByteArray expected;
    if (!currentPath.isEmpty() && (target==currentPath || QFileInfo(target)==QFileInfo(currentPath)))
        expected=view->savedBytes();
    else if (QFileInfo::exists(target)) {
        QFile file(target);
        if (!file.open(QIODevice::ReadOnly) || file.size()>16*1024*1024) {
            QMessageBox::warning(this,"Speichern","Die Zieldatei kann nicht gesichert werden.");
            return false;
        }
        expected=file.readAll();
        if (expected.isNull()) expected=QByteArray("");
    }
    QString error;
    if (!writeMap(target,view->document().xml,expected,error)) {
        QMessageBox box(QMessageBox::Warning,"Speichern fehlgeschlagen",{},QMessageBox::Ok,this);
        box.setTextFormat(Qt::PlainText);
        box.setText(error);
        box.exec();
        return false;
    }
    currentPath=QFileInfo(target).absoluteFilePath();
    tabs->setTabData(tabs->currentIndex(),currentPath);
    view->markSaved();
    return true;
}

void Window::newMap() {
    Document d;
    QString error;
    if (!parseMap(Document::blank(),d,error)) return;
    addMap(std::move(d),{});
}

void Window::refresh() {
    const auto& doc=view->document();
    const int count=doc.count();
    for (auto* a:mapActions) a->setEnabled(count>0);
    formatButton->setEnabled(count>0);
    boldAction->setChecked(count && doc.nodes[view->selected()].bold);
    italicAction->setChecked(count && doc.nodes[view->selected()].italic);
    undoAction->setEnabled(view->canUndo());
    redoAction->setEnabled(view->canRedo());
    eraseAction->setEnabled(view->selected()>0 && view->sources().empty());
    cutAction->setEnabled(eraseAction->isEnabled());
    followAction->setEnabled(count && !doc.nodes[view->selected()].link.isEmpty());
    scale->setText(count?QString("%1 %").arg(qRound(view->zoom()*100)):QString("—"));
    if (!count) {
        details->setText("FreeMind 1.0.1");
        state->setText("Mapamora " MAPAMORA_VERSION);
        return;
    }
    const auto title=(currentPath.isEmpty()?QString("Neue Mindmap %1").arg(view->property("number").toInt()):QFileInfo(currentPath).fileName())+
                     (view->dirty()?" *":"");
    tabs->setTabText(tabs->currentIndex(),QString(title).replace("&","&&"));
    tabs->setTabToolTip(tabs->currentIndex(),QString("<p>%1</p>").arg(currentPath.toHtmlEscaped()));
    if (filename->text()!=title) {
        filename->setText(title);
        setWindowTitle(title+" — Mapamora");
    }
    filename->setToolTip(currentPath.toHtmlEscaped().prepend("<p>").append("</p>"));
    QString msg=QString("FreeMind %1    ·    %2 Knoten").arg(doc.version).arg(count);
    if (view->visibleCount()!=count) msg+=QString("    ·    %1 sichtbar").arg(view->visibleCount());
    details->setText(msg);
    if (!view->sources().empty()) {
        info->setText(QString("    ·    Strg+L verbindet %1 mit dem türkis markierten Ziel")
                 .arg(view->sources().size()==1?"die Quelle":"die Quellen"));
    } else {
        const auto& n=doc.nodes[view->selected()];
        info->setText(!n.link.isEmpty()?"    ·    Strg+Enter    "+n.link:
            doc.simplified?"    ·    Vereinfachte Ansicht    ·    F1 Hilfe":
            "    ·    F2 Bearbeiten    ·    Einfg Unterknoten    ·    Enter Geschwisterknoten");
    }
    info->setToolTip(doc.simplified?"Formatierungen und Zusatzinhalte werden vereinfacht angezeigt.":"");
    state->setText(view->dirty()?"Ungespeichert":"Gespeichert");
    const QString style=view->dirty()?"color:#a6551a; font-weight:600;":"color:#07786e;";
    if (state->styleSheet()!=style) state->setStyleSheet(style);
}

void Window::chooseFile() {
    const auto paths = QFileDialog::getOpenFileNames(this,"Mindmap öffnen",currentPath,
                                                       "FreeMind (*.mm *.MM);;Alle Dateien (*)");
    for (const auto& path:paths) openFile(path);
}
bool Window::openFile(const QString& path, bool report) {
    const int existing=tabFor(path);
    if (existing>=0) {
        tabs->setCurrentIndex(existing);
        view->setFocus();
        return true;
    }
    Document doc;
    QString error;
    if (!loadMap(path,doc,error)) {
        if (report) {
            QMessageBox box(QMessageBox::Warning,"Öffnen fehlgeschlagen",{},QMessageBox::Ok,this);
            box.setTextFormat(Qt::PlainText);
            box.setText(QFileInfo(path).fileName()+"\n\n"+error);
            box.exec();
        }
        return false;
    }
    addMap(std::move(doc),QFileInfo(path).absoluteFilePath());
    return true;
}
void Window::toggleFullscreen() {
    if (isFullScreen()) showNormal(); else showFullScreen();
}
void Window::dragEnterEvent(QDragEnterEvent* e) {
    if (!droppedFiles(e->mimeData()).isEmpty()) e->acceptProposedAction();
}
void Window::dropEvent(QDropEvent* e) {
    const auto paths = droppedFiles(e->mimeData());
    if (!paths.isEmpty()) {
        e->setDropAction(Qt::CopyAction);
        e->accept();
        for (const auto& path:paths) openFile(path);
    }
}
bool Window::eventFilter(QObject* object, QEvent* e) {
    if (object==iconMenu && (e->type()==QEvent::ShortcutOverride || e->type()==QEvent::KeyPress)) {
        const auto key=static_cast<QKeyEvent*>(e)->key();
        if (key==Qt::Key_Delete || key==Qt::Key_Backspace) {
            e->accept();
            if (e->type()==QEvent::KeyPress) {
                iconMenu->hide();
                view->apply(view->document().removeIcons(view->selection(),key==Qt::Key_Delete),view->selected());
            }
            return true;
        }
    }
    if (object==iconMenu && e->type()==QEvent::KeyPress) {
        const auto key=static_cast<QKeyEvent*>(e)->key();
        if (key==Qt::Key_Exclam || (key>=Qt::Key_0 && key<=Qt::Key_9)) {
            iconMenu->hide();
            iconMenu->actions().at(key==Qt::Key_Exclam?0:key-Qt::Key_0+1)->trigger();
            return true;
        }
    }
    if (object==search && (e->type()==QEvent::ShortcutOverride || e->type()==QEvent::KeyPress)) {
        auto* key=static_cast<QKeyEvent*>(e);
        const int code=key->key();
        if (code==Qt::Key_Return || code==Qt::Key_Enter || code==Qt::Key_Escape) {
            e->accept();
            if (e->type()==QEvent::KeyPress) {
                if (code==Qt::Key_Escape) { findBar->hide();view->setFocus(); }
                else findText((key->modifiers()&Qt::ShiftModifier)?-1:1);
            }
            return true;
        }
    }
    if (object==qApp && e->type()==QEvent::FileOpen) {
        auto* file = static_cast<QFileOpenEvent*>(e);
        if (!file->file().isEmpty()) return openFile(file->file());
    }
    return QMainWindow::eventFilter(object,e);
}
} // namespace mapamora
