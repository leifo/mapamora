#include "window.h"
#include "symbols.h"

#include <algorithm>
#include <QAction>
#include <QApplication>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QFrame>
#include <QKeySequence>
#include <QHBoxLayout>
#include <QLabel>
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

QWidget* welcome(QAction* open) {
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
    box->addWidget(start,0,Qt::AlignCenter);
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
)QSS";
} // namespace

Window::Window() {
    setWindowTitle("Mapamora");
    setWindowIcon(symbolIcon(Symbol::Brand));
    setAcceptDrops(true);
    setMinimumSize(580,360);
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
    filename = label({},"filename");
    filename->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    row->addWidget(filename,1);

    auto* smaller = action("Verkleinern",{QKeySequence("Ctrl+-"),QKeySequence("-"),QKeySequence("Alt+Down")},[this]{view->zoomBy(1/1.2);});
    smaller->setIcon(symbolIcon(Symbol::Minus));
    row->addWidget(tool(smaller));
    auto* reset = action("Originalgröße",{QKeySequence("1"),QKeySequence("Ctrl+1")},[this]{view->actualSize();});
    scale = tool(reset);
    scale->setToolButtonStyle(Qt::ToolButtonTextOnly);
    scale->setFixedWidth(65);
    row->addWidget(scale);
    auto* larger = action("Vergrößern",{QKeySequence("Ctrl++"),QKeySequence("+"), QKeySequence("="), QKeySequence("Alt+Up")},[this]{view->zoomBy(1.2);});
    larger->setIcon(symbolIcon(Symbol::Plus));
    row->addWidget(tool(larger));
    auto* fitAction = action("Einpassen",{QKeySequence("Ctrl+0"),QKeySequence("0"),QKeySequence("F")},[this]{view->fitMap();});
    fitAction->setIcon(symbolIcon(Symbol::Fit));
    fitAction->setCheckable(true);
    fit = tool(fitAction,true);
    row->addWidget(fit);
    row->addSpacing(4);
    row->addWidget(separator());

    auto* more = new QToolButton;
    more->setIcon(symbolIcon(Symbol::More));
    more->setAccessibleName("Menü");
    more->setToolTip("Menü");
    more->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(this);
    menu->addAction(open);
    menu->addSeparator();
    menu->addAction(action("Knotentext kopieren",{QKeySequence::Copy},[this]{view->copyText();}));
    auto* fold = action("Zweig umschalten",{},[this]{view->toggleSelected();});
    fold->setText("Zweig umschalten\tLeertaste");
    menu->addAction(fold);
    menu->addAction(action("Alle Zweige öffnen",{QKeySequence("Ctrl+Shift+O")},[this]{view->expandAll();}));
    menu->addSeparator();
    menu->addAction(fitAction);
    menu->addAction(reset);
    menu->addAction(action("Zur Wurzel",{QKeySequence("Home")},[this]{view->centerRoot();}));
    menu->addAction(action("Vollbild",{QKeySequence("F11")},[this]{toggleFullscreen();},false));
    action("Vollbild verlassen",{QKeySequence("Esc")},[this]{if (isFullScreen()) showNormal();},false);
    menu->addSeparator();
    menu->addAction(action("Bedienung",{QKeySequence("F1")},[this] {
        QMessageBox::information(this,"Mapamora · Bedienung",
            "Mausrad oder + / −    Am Zeiger bzw. in der Mitte zoomen\n"
            "Hintergrund ziehen    Map verschieben\n"
            "0 oder F    Ganze Map einpassen\n1    Originalgröße\n"
            "Pfeiltasten    Zwischen Knoten wechseln\nPos1    Zur Wurzel\n"
            "Doppelklick oder Leertaste    Zweig auf- und zuklappen\n"
            "Doppelklick auf den Hintergrund    Einpassen\n"
            "Kopierbefehl    Ausgewählten Knotentext kopieren\n"
            "F11    Vollbild umschalten\n\nDie Originaldatei bleibt unverändert.");
    },false));
    menu->addAction(action("Über Mapamora",{},[this] {
        QMessageBox::about(this,"Über Mapamora",
            QStringLiteral("<b>Mapamora " MAPAMORA_VERSION "</b><br>For the love of ideas.<p>"
                           "Schreibgeschützter Viewer für einfache FreeMind-1.0.1-Maps.</p>Qt %1").arg(qVersion()));
    },false));
    menu->addSeparator();
    menu->addAction(action("Beenden",{QKeySequence("Ctrl+Q")},[this]{close();},false));
    more->setMenu(menu);
    row->addWidget(more);
    column->addWidget(bar);

    stack->addWidget(welcome(open));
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
    auto* lock = new QLabel;
    lock->setPixmap(symbolIcon(Symbol::Lock).pixmap(15,15));
    bottom->addWidget(lock);
    bottom->addWidget(label("Nur Lesen","status"));
    column->addWidget(status);

    view->changed = [this]{ refresh(); };
    refresh();
    qApp->installEventFilter(this);
}

void Window::refresh() {
    const auto& doc = view->document();
    const int count = doc.count();
    for (auto* a : mapActions) a->setEnabled(count > 0);
    scale->setText(count ? QString("%1 %").arg(qRound(view->zoom()*100)) : QString("—"));
    fit->defaultAction()->setChecked(count && view->fitsWindow());
    if (!count) {
        details->setText("FreeMind 1.0.1");
        return;
    }
    const auto branches = doc.nodes.front().children.size();
    QString msg = QString("FreeMind %1    ·    %2 Knoten    ·    ").arg(doc.version).arg(count);
    msg += branches == 1 ? "1 Hauptast" : QString("%1 Hauptäste").arg(qulonglong(branches));
    if (view->visibleCount() != count) msg += QString("    ·    %1 sichtbar").arg(view->visibleCount());
    details->setText(msg);
    info->setText(doc.simplified ? "    ·    Vereinfachte Ansicht" : "");
    info->setToolTip(doc.simplified ? "Formatierungen oder Zusatzinhalte werden teilweise ausgelassen." : "");
}

void Window::chooseFile() {
    const QString path = QFileDialog::getOpenFileName(this,"Mindmap öffnen",currentPath,
                                                       "FreeMind (*.mm *.MM);;Alle Dateien (*)");
    if (!path.isEmpty()) openFile(path);
}
bool Window::openFile(const QString& path, bool report) {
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
    filename->setText(file.fileName());
    filename->setToolTip(currentPath.toHtmlEscaped().prepend("<p>").append("</p>"));
    setWindowTitle(file.fileName()+" — Mapamora");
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
    if (object==qApp && e->type()==QEvent::FileOpen) {
        auto* file = static_cast<QFileOpenEvent*>(e);
        if (!file->file().isEmpty()) return openFile(file->file());
    }
    return QMainWindow::eventFilter(object,e);
}
} // namespace mapamora
