#include "window.h"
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
QString droppedFile(const QMimeData* data) {
    if (!data->hasUrls()) return {};
    const auto files = data->urls();
    if (files.size()!=1 || !files.front().isLocalFile()) return {};
    const auto path = files.front().toLocalFile();
    if (QFileInfo(path).suffix().compare("mm",Qt::CaseInsensitive)!=0) return {};
    return path;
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
    view = new MapView;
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
    menu->addSeparator();
    undoAction=action("Rückgängig",{QKeySequence::Undo},[this]{view->undo();});
    redoAction=action("Wiederholen",{QKeySequence("Ctrl+Y"),QKeySequence("Ctrl+Shift+Z")},[this]{view->redo();});
    menu->addActions({undoAction,redoAction});
    auto* editMenu=menu->addMenu("Knoten");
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
    editMenu->addAction(action("Interner Link zum Ziel",{QKeySequence("Ctrl+Shift+K")},[this]{internalLink();}));
    followAction=action("Hyperlink öffnen",{QKeySequence("Ctrl+Return"),QKeySequence("Ctrl+Enter")},[this]{follow();});
    editMenu->addAction(followAction);
    editMenu->addAction(arrowAction);
    auto* arrows=editMenu->addMenu("Pfeil entfernen");
    connect(arrows,&QMenu::aboutToShow,this,[this,arrows]{fillArrows(arrows);});
    view->activateLink=[this]{follow();};
    view->typing=[this](const QString& text){edit(text);};
    view->context=[editMenu](const QPoint& point){editMenu->popup(point);};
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
            "Strg+L    Pfeil setzen. Erst Quelle, dann Strg+Klick aufs Ziel.\n"
            "Rechtsklick    Knotenmenü mit „Pfeil entfernen“\n\n"
            "Pfeiltasten    Navigieren    ·    Pos1    Zur Wurzel\n"
            "Leertaste oder Doppelklick    Zweig umschalten\n"
            "Mausrad    Zoomen    ·    Hintergrund ziehen    Verschieben\n"
            "Strg+0    Einmal einpassen    ·    Strg+1    100 %    ·    F11    Vollbild\n\n"
            "Strg+N    Neu    ·    Strg+O    Öffnen    ·    Strg+S    Speichern\n"
            "Strg+Umschalt+S    Speichern unter …\n"
            "Beim Überschreiben bleibt der letzte Stand als .mm.bak erhalten.");
    },false));
    menu->addAction(action("Über Mapamora",{},[this] {
        QMessageBox::about(this,"Über Mapamora",
            QStringLiteral("<b>Mapamora " MAPAMORA_VERSION "</b><br>For the love of ideas.<p>"
                           "Editor für einfache FreeMind-1.0.1-Maps.</p>Qt %1").arg(qVersion()));
    },false));
    menu->addSeparator();
    menu->addAction(action("Beenden",{QKeySequence("Ctrl+Q")},[this]{close();},false));
    more->setMenu(menu);
    row->addWidget(more);
    column->addWidget(bar);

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
    stack->addWidget(view);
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

    view->changed = [this]{ refresh(); };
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
    if (count>1 || !n.editable()) {
        QMessageBox box(QMessageBox::Question,"Zweig löschen",
            count>1?QString("Diesen Zweig mit %1 Knoten löschen?").arg(count):
                    QString("Diesen Knoten mit Zusatzinhalten löschen?"),QMessageBox::NoButton,this);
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
    const QUrl url(link);
    if (!url.isValid() || !QStringList{"https","http","mailto"}.contains(url.scheme())) {
        QMessageBox::information(this,"Hyperlink","Diese Adresse bleibt gespeichert. "
           "Mapamora öffnet nur Webadressen, E-Mail-Adressen und interne Verweise auf Knoten.");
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
    if (mayLeave()) e->accept(); else e->ignore();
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
    view->markSaved();
    return true;
}

void Window::newMap() {
    if (!mayLeave()) return;
    Document d;
    QString error;
    if (!parseMap(Document::blank(),d,error)) return;
    currentPath.clear();
    findBar->hide(); search->clear();
    stack->setCurrentWidget(view);
    view->showMap(std::move(d),true);
    view->setFocus();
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
    const auto title=(currentPath.isEmpty()?QString("Neue Mindmap"):QFileInfo(currentPath).fileName())+
                     (view->dirty()?" *":"");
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
    const QString path = QFileDialog::getOpenFileName(this,"Mindmap öffnen",currentPath,
                                                       "FreeMind (*.mm *.MM);;Alle Dateien (*)");
    if (!path.isEmpty()) openFile(path);
}
bool Window::openFile(const QString& path, bool report) {
    if (!mayLeave()) return false;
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
    const QFileInfo file(path);
    currentPath = file.absoluteFilePath();
    findBar->hide(); search->clear();
    stack->setCurrentWidget(view);
    view->showMap(std::move(doc));
    view->setFocus();
    return true;
}
void Window::toggleFullscreen() {
    if (isFullScreen()) showNormal(); else showFullScreen();
}
void Window::dragEnterEvent(QDragEnterEvent* e) {
    if (!droppedFile(e->mimeData()).isEmpty()) e->acceptProposedAction();
}
void Window::dropEvent(QDropEvent* e) {
    const auto path = droppedFile(e->mimeData());
    if (!path.isEmpty()) {
        e->setDropAction(Qt::CopyAction);
        e->accept();
        openFile(path);
    }
}
bool Window::eventFilter(QObject* object, QEvent* e) {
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
