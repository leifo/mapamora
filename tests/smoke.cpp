#include <QLineEdit>
#include <QAbstractButton>
#include <QFileInfo>
#include <QCheckBox>
#include <QTabBar>
#include <QSettings>
#include <QMenu>
#include "window.h"

#include <QApplication>
#include <QDropEvent>
#include <QFile>
#include <QKeyEvent>
#include <QMimeData>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QTimer>
#include <QInputDialog>
#include <QTemporaryDir>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace mapamora;

namespace {
void require(bool ok, const char* text) {
    if (!ok) throw std::runtime_error(text);
}
void key(QWidget* w, int code) {
    QKeyEvent press(QEvent::KeyPress,code,Qt::NoModifier);
    QApplication::sendEvent(w,&press);
    QKeyEvent release(QEvent::KeyRelease,code,Qt::NoModifier);
    QApplication::sendEvent(w,&release);
    QApplication::processEvents();
}
void mouse(QWidget* w, QEvent::Type type, QPoint where, Qt::MouseButton button, Qt::MouseButtons buttons) {
    QMouseEvent event(type,QPointF(where),QPointF(w->mapToGlobal(where)),button,buttons,Qt::NoModifier);
    QApplication::sendEvent(w,&event);
}
QByteArray readBytes(const QString& path) {
    QFile f(path);
    require(f.open(QIODevice::ReadOnly),"cannot read test input");
    return f.readAll();
}
void parserChecks() {
    Document doc;
    QString error;
    const QByteArray base = R"(<map version="1.0.1"><node TEXT="A &amp; B">
        <node POSITION="left" TEXT="Ger&#xe4;usche"><icon BUILTIN="full-1"/><icon BUILTIN="messagebox_warning"/>
        <node TEXT=""/></node><node TEXT="2" LINK="mailto:local"/></node></map>)";
    require(parseMap(base,doc,error),"basic parser");
    require(doc.count()==4 && doc.nodes[0].text=="A & B","entities");
    require(doc.nodes[1].text=="Geräusche" && doc.nodes[2].left && doc.nodes[2].text.isEmpty(),"left/text");
    require(doc.nodes[1].icons==QStringList{"full-1","messagebox_warning"},"icon order");
    require(doc.nodes[3].link=="mailto:local" && doc.nodes[3].id.isEmpty(),"optional ID or link");
    const QList<QByteArray> bad = {
        "", "<wrong/>", "<map version='1.0.1'/>", "<map version='1.0.1'><node>",
        "<map version='1.1.0'><node/></map>", "<map version='1.0.1'><node/><node/></map>",
        "<!DOCTYPE map><map version='1.0.1'><node/></map>",
        "<map version='1.0.1'>"+QByteArray("<node>").repeated(193)+QByteArray("</node>").repeated(193)+"</map>"
    };
    for (auto& bytes:bad) {
        require(!parseMap(bytes,doc,error) && !error.isEmpty(),"bad file accepted");
        require(doc.count()==4 && doc.nodes[0].text=="A & B","failed parse replaced prior document");
    }
    require(parseMap("<map version='1.0.1'><node><richcontent TYPE='NODE'><html><body>"
                     "<p>Ein &amp; zwei</p></body></html></richcontent></node></map>",doc,error),"rich label");
    require(doc.nodes.front().text=="Ein & zwei" && doc.simplified,"plain fallback");
}
void editChecks() {
    Document d;
    QString error;
    auto read=[&](const QByteArray& b) {
        const auto ok=parseMap(b,d,error);
        if (!ok) std::cerr<<error.toStdString()<<'\n';
        require(ok,"edit parser");
    };
    read(Document::blank());
    require(d.count()==1 && !d.nodes[0].id.isEmpty(),"blank root");
    int idx=0;
    read(d.insert(0,Placement::Child,"Rechts",idx));
    require(idx==1 && !d.nodes[1].left,"first root child");
    read(d.insert(0,Placement::Child,"Links",idx));
    require(idx==2 && d.nodes[2].left,"second root child");
    read(d.insert(idx,Placement::Before,"Davor",idx));
    require(idx==2 && d.nodes[2].left && d.nodes[3].text=="Links","before");
    read(d.rename(1,""));
    require(d.nodes[1].text.isEmpty() && d.xml.contains("TEXT=\"\""),"empty label");
    const QByteArray protectedBytes=R"(<richcontent TYPE="NOTE"><html><body><![CDATA[<node TEXT="?" />]]></body></html></richcontent><icon BUILTIN="full-3"/>)";
    const auto raw=QByteArray("<?xml version='1.0' encoding='utf-8'?>\r\n"
        "<map version='1.0.1'><!-- <node/> --><node TEXT='Ä >\"' CUSTOM=' > TEXT=\"oops\" '>\r\n")+
        protectedBytes+"<node TEXT='a' FOLDED='true'><node TEXT='b'/></node>"
        "<node TEXT='ä' LINK='https://example.org'></node><node TEXT='c'/>"
        "<node><richcontent TYPE='NODE'><html><body><p>Hallo</p></body></html></richcontent></node></node></map>";
    read(raw);
    require(d.count()==6 && d.nodes[0].editable() && !d.nodes[5].editable(),"rich label protection");
    require(raw==d.rename(5,"new"),"no destructive rich conversion");
    const QString tricky="Ö & Grüße ' \" <Z> \n\t 𝄞";
    read(d.rename(0,tricky));
    require(d.xml.contains(protectedBytes) && d.nodes[0].text==tricky && d.xml.contains("CUSTOM=' > TEXT=\"oops\" '"),"unknown content");
    read(d.insert(1,Placement::Child,tricky,idx));
    require(idx==3 && !d.nodes[1].folded && d.nodes[3].text==tricky,"unfold for insert");
    read(d.connectNodes({1,4,5},2));
    require(!d.nodes[2].id.isEmpty() && d.nodes[4].arrows.size()==1,"arrow target ID");
    for (int i:{1,4,5}) require(d.nodes[i].arrows[0].destination==d.nodes[2].id,"multi-source");
    require(d.xml==d.connectNodes({1,4,5},2),"duplicate arrow");
    read(d.removeArrow(4,0));
    require(d.nodes[4].arrows.empty(),"remove arrow");
    read(d.setLink(0,"#"+d.nodes[2].id));
    read(d.remove(1));
    require(d.count()==4 && d.nodes[0].link.isEmpty() && d.nodes[2].arrows.empty(),"remove dependencies");
    require(d.nodes[1].link=="https://example.org" && d.xml.contains(protectedBytes),"deleted unrelated data");
    read(d.setLink(1,{}));
    require(!d.xml.contains("LINK="),"link removal");
    QTemporaryDir tmp;
    const auto file=tmp.filePath("Äste.mm");
    require(writeMap(file,raw,{},error),"new file save");
    require(!writeMap(file,d.xml,"stale",error) && readBytes(file)==raw,"external overwrite");
    require(!writeMap(file,"<bad>",raw,error) && readBytes(file)==raw,"invalid write");
    require(writeMap(file,d.xml,raw,error),"save");
    require(readBytes(file+".bak")==raw && readBytes(file)==d.xml,"backup");
    require(writeMap(file,d.xml,d.xml,error) && readBytes(file+".bak")==raw,"unchanged save replaced backup");
}

void guiEdits(Window& w,const QString& path,const QString& snapshot) {
    auto* v=w.mapView();
    const auto& d=v->document();
    const auto orig=d.xml;
    const int count=d.count();
    const auto scale=v->zoom();
    require(!v->dirty(),"start clean");
    auto stroke=[&](int code,Qt::KeyboardModifiers mods=Qt::NoModifier) {
        w.activateWindow();
        v->setFocus();
        QApplication::processEvents();
        QKeyEvent press(QEvent::KeyPress,code,mods);
        QApplication::sendEvent(v,&press);
        QKeyEvent release(QEvent::KeyRelease,code,mods);
        QApplication::sendEvent(v,&release);
        QApplication::processEvents();
    };
    auto edit=[&](int code,const QString& value,Qt::KeyboardModifiers mods=Qt::NoModifier,bool cancel=false) {
        bool opened=false;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer,&QTimer::timeout,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) return;
            if (auto* field=dialog->findChild<QPlainTextEdit*>()) {
                opened=true;
                field->selectAll();
                field->insertPlainText(value);
                if (!snapshot.isEmpty() && code==Qt::Key_F2) dialog->grab().save(snapshot+"-editor.png");
                key(field,cancel?Qt::Key_Escape:Qt::Key_Return);
            } else if (auto* input=qobject_cast<QInputDialog*>(dialog)) {
                opened=true;
                input->setTextValue(value);
                input->accept();
            } else dialog->reject();
        });
        timer.start(10);
        stroke(code,mods);
        if (!opened) std::cerr<<"editor shortcut: "<<code<<", modifiers "<<int(mods)<<", root "<<d.nodes.front().text.toStdString()<<", active "<<w.isActiveWindow()<<"\n";
        require(opened,"shortcut did not start editor");
    };
    edit(Qt::Key_F2,"Abbruch",Qt::NoModifier,true);
    require(d.xml==orig && !v->dirty(),"cancel edit");
    edit(Qt::Key_F2,"Planung & Ideen");
    require(d.nodes[0].text=="Planung & Ideen","edit root");
    edit(Qt::Key_Insert,"Überblick <A> & B\nNächste Schritte");
    const int src=v->selected();
    require(d.count()==count+1 && d.nodes[src].parent==0,"insert child");
    const QString url="https://example.org/?eins=1&zwei=2";
    edit(Qt::Key_K,url,Qt::ControlModifier);
    require(d.nodes[src].link==url,"Ctrl+K");
    edit(Qt::Key_Return,"Ziel 𝄞");
    const int dest=v->selected();
    require(dest==src+1 && d.nodes[dest].parent==0 && d.nodes[dest].left==d.nodes[src].left,"new sibling");
    edit(Qt::Key_Return,"Davor",Qt::ShiftModifier);
    require(d.nodes[dest].text=="Davor","new sibling before");
    stroke(Qt::Key_Delete);
    require(d.count()==count+2 && d.nodes[dest].text=="Ziel 𝄞","delete");
    const auto select=[&](int i,Qt::KeyboardModifiers mods) {
        const auto p=v->mapFromScene(v->nodeBounds(i).center());
        auto* area=v->viewport();
        for (auto type:{QEvent::MouseButtonPress,QEvent::MouseButtonRelease}) {
            QMouseEvent event(type,p,area->mapToGlobal(p),Qt::LeftButton,
                    type==QEvent::MouseButtonPress?Qt::LeftButton:Qt::NoButton,mods);
            QApplication::sendEvent(area,&event);
        }
    };
    select(dest,Qt::NoModifier);
    select(src,Qt::ControlModifier);
    stroke(Qt::Key_L,Qt::AltModifier);
    require(!d.nodes[src].id.isEmpty() && d.nodes[dest].link=="#"+d.nodes[src].id,"Alt+L direction");
    stroke(Qt::Key_Z,Qt::ControlModifier);
    require(d.nodes[dest].link.isEmpty(),"undo internal link");
    select(src,Qt::NoModifier);
    select(dest,Qt::ControlModifier);
    require(v->sources().size()==1 && v->sources().front()==src && v->selected()==dest,"Ctrl+click");
    stroke(Qt::Key_L,Qt::ControlModifier);
    require(d.nodes[src].arrows.size()==1 && d.nodes[src].arrows[0].destination==d.nodes[dest].id,"Ctrl+L direction");
    require(scale==v->zoom(),"edit triggered refit");
    const auto after=d.xml;
    stroke(Qt::Key_Z,Qt::ControlModifier);
    require(d.nodes[src].arrows.empty(),"undo");
    stroke(Qt::Key_Y,Qt::ControlModifier);
    require(d.xml==after && v->dirty(),"redo");
    stroke(Qt::Key_S,Qt::ControlModifier);
    require(!v->dirty() && readBytes(path)==after && readBytes(path+".bak")==orig,"save and backup");
    require(w.openFile(path,false) && d.xml==after,"reopen");
    if (!snapshot.isEmpty()) {
        w.resize(1320,800);
        QApplication::processEvents();
        v->fitMap();
        w.grab().save(snapshot+"-edited.png");
        require(QFile::copy(path,snapshot+"-edited.mm"),"copy snapshot");
    }
    v->jump(dest);
    stroke(Qt::Key_Delete);
    require(d.nodes[src].arrows.empty(),"delete dangling arrows");
    stroke(Qt::Key_Z,Qt::ControlModifier);
    require(!v->dirty() && d.xml==after,"undo to saved");
    stroke(Qt::Key_N,Qt::ControlModifier);
    auto* untitled=w.mapView();
    require(untitled!=v && untitled->dirty() && untitled->document().count()==1 && !v->dirty(),"new document");
    QTimer::singleShot(10,[] {
        if(auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->reject();
    });
    require(!w.close() && untitled->dirty() && w.mapView()==untitled,"unsaved close guard");
}

void clipboardChecks() {
    Document d,clip;
    QString error;
    const QByteArray xml=R"(<map version="1.0.1"><node TEXT="Root">
<node ID="A" TEXT="Branch" POSITION="left" LINK="#B"><icon BUILTIN="full-1"/>
<arrowlink DESTINATION="B" ID="Arrow_ID_9"/><node TEXT="Inside" ID="B"><font NAME="Arial" SIZE="14"/></node></node>
<node ID="C" TEXT="Second" POSITION="right" LINK="#A"><arrowlink DESTINATION="B"/></node>
<node ID="D" TEXT="Third" POSITION="right"/>
</node></map>)";
    require(parseMap(xml,d,error),"transfer fixture");
    int chosen;
    require(d.move(1,2,Placement::Child,false,chosen)==xml,"cycle guard");
    require(d.move(0,1,Placement::Child,false,chosen)==xml,"root guard");
    require(parseMap(d.fragment({1}),clip,error),"copy subtree");
    Document copy;
    require(parseMap(d.paste(clip,3,Placement::Child,false,chosen),copy,error),"paste subtree");
    require(chosen==4 && copy.count()==7 && !copy.nodes[chosen].left,"paste position");
    require(copy.nodes[4].id!="A" && copy.nodes[5].id!="B" &&
            copy.nodes[4].link=="#"+copy.nodes[5].id &&
            copy.nodes[4].arrows.front().destination==copy.nodes[5].id &&
            copy.nodes[4].arrows.front().id!="Arrow_ID_9" && copy.xml.count("<font ")==2,"remap references");
    require(parseMap(Document::fromText("One\r\n\tTwo\r\nThree"),clip,error) &&
            clip.count()==4 && clip.nodes[2].parent==1 && clip.nodes[3].parent==0,"text outline");
    MapView v;
    v.resize(900,600);
    v.show();
    v.showMap(d);
    v.jump(1);
    v.copyBranch(true);
    require(v.document().count()==3,"cut");
    v.jump(1);
    v.pasteBranch();
    const auto& m=v.document();
    require(m.count()==5 && m.nodes[1].link=="#A" && m.nodes[2].id=="A" &&
            m.nodes[1].arrows.front().destination=="B","cut/paste preserves inbound references");
    v.undo(); v.undo();
    require(m.xml==xml,"undo cut and paste");
    v.jump(3);
    v.reorder(1);
    require(m.nodes[3].id=="D" && m.nodes[4].id=="C","reorder");
    v.undo();
    v.fitMap();
    auto pt=[&](int i){return v.mapFromScene(v.nodeBounds(i).center());};
    mouse(v.viewport(),QEvent::MouseButtonPress,pt(1),Qt::LeftButton,Qt::LeftButton);
    mouse(v.viewport(),QEvent::MouseMove,pt(4),Qt::NoButton,Qt::LeftButton);
    mouse(v.viewport(),QEvent::MouseButtonRelease,pt(4),Qt::LeftButton,Qt::NoButton);
    require(m.nodes[m.ids.value("A")].parent==m.ids.value("D"),"mouse move");
    v.undo();
    require(m.xml==xml,"undo drag");
    v.redo();
    require(m.nodes[m.ids.value("A")].parent==m.ids.value("D"),"redo drag");
    v.hide();
}

void toolChecks() {
    Document d;
    QString error;
    const QByteArray raw=R"(<map version="1.0.1"><node TEXT="Start"><node TEXT="Zweig" FOLDED="true">
<node TEXT="Überblick"><icon BUILTIN="idea"/></node></node><node TEXT="Web" LINK="https://example.org/überblick"/></node></map>)";
    require(parseMap(raw,d,error),"search fixture");
    require(d.matches("ÜBERBLICK")==std::vector<int>({2,3}),"unicode link search");
    MapView v;
    v.showMap(d);
    v.jump(2);
    require(!v.dirty() && v.document().xml==raw && v.selected()==2 && v.visibleCount()==4,"search reveal");
    require(parseMap(d.addIcon({2,3},"full-2"),d,error),"add priority");
    require(parseMap(d.addIcon({2},"messagebox_warning"),d,error),"add warning");
    require(d.nodes[2].icons==QStringList({"idea","full-2","messagebox_warning"}),"icon order");
    require(parseMap(d.removeIcons({2},false),d,error) && d.nodes[2].icons.size()==2,"remove last");
    require(parseMap(d.removeIcons({2},true),d,error) && d.nodes[2].icons.isEmpty(),"remove all");
    require(parseMap(d.linkTo(1,2),d,error) && !d.nodes[2].id.isEmpty() &&
        d.nodes[1].link=="#"+d.nodes[2].id,"link to anonymous node");
}

void guiSearch(Window& window) {
    auto* v=window.mapView();
    window.activateWindow();
    v->setFocus();
    QApplication::processEvents();
    QKeyEvent f(QEvent::KeyPress,Qt::Key_F,Qt::ControlModifier);
    QApplication::sendEvent(v,&f);
    auto* line=window.findChild<QLineEdit*>("search");
    require(line && line->isVisible(),"Ctrl+F");
    line->setText("Maustaste");
    line->setText("Zweige auf-");
    require(v->selected()==13 && !v->dirty(),"live matching in folded branch");
    key(line,Qt::Key_Return);
    require(v->document().count()==15,"search shortcut collision");
    key(line,Qt::Key_Escape);
    require(!line->isVisible(),"close search");
    auto* icons=window.findChild<QMenu*>("icons");
    require(icons!=nullptr,"badge popup");
    key(icons,Qt::Key_3);
    require(v->document().nodes[13].icons.contains("full-3"),"icon shortcut");
    key(icons,Qt::Key_Delete);
    require(v->document().nodes[13].icons.isEmpty() && v->document().count()==15,"remove icons only");
    v->undo();
    v->undo();
    require(!v->dirty(),"undo badge");
    for (auto k:{Qt::Key_B,Qt::Key_I}) {
        QKeyEvent press(QEvent::KeyPress,k,Qt::ControlModifier);
        QApplication::sendEvent(v,&press);
    }
    require(v->document().nodes[13].bold && v->document().nodes[13].italic,"font shortcuts");
    v->undo();
    v->undo();
    require(!v->dirty(),"undo font");
}

void styleChecks() {
    Document d;
    QString error;
    const QByteArray raw=R"(<map version="1.0.1"><node TEXT="A" BACKGROUND_COLOR="#ffffff"><font NAME="Verdana" SIZE="14" ITALIC="true"/><node TEXT="B"/><!--keep--></node></map>)";
    require(parseMap(raw,d,error) && d.nodes[0].italic,"font parser");
    require(parseMap(d.format({0,1},Style::Bold,"true"),d,error),"bold");
    require(d.nodes[0].bold && d.nodes[0].italic && d.nodes[1].bold && d.nodes[1].fontSize==12,"font flags");
    require(parseMap(d.format({1},Style::Italic,"true"),d,error) && d.nodes[1].italic,"italic");
    require(parseMap(d.format({0,1},Style::Foreground,"#abc123"),d,error),"text colour");
    require(parseMap(d.format({1},Style::Background,"#ffeedd"),d,error),"background");
    require(d.nodes[0].foreground=="#abc123" && d.nodes[1].background=="#ffeedd","colours");
    require(parseMap(d.format({0,1},Style::Reset),d,error),"reset");
    require(d.nodes[0].fontName=="Verdana" && d.nodes[0].fontSize==14 && !d.nodes[0].italic &&
        d.nodes[1].foreground.isEmpty() && d.nodes[1].background.isEmpty() && !d.nodes[1].bold &&
        d.xml.contains("<!--keep-->") && !d.xml.contains("false"),"retain font and unknown content");
}

void layoutChecks(MapView* view) {
    require(view->mapToScene(view->viewport()->rect()).boundingRect().contains(view->mapBounds()),"fit clipped content");
    int n = 0;
    for (int i=0; i<view->document().count(); ++i) {
        const auto bounds = view->nodeBounds(i);
        if (bounds.isEmpty()) continue;
        ++n;
        if (i) {
            const auto& node = view->document().nodes[i];
            const auto parent = view->nodeBounds(node.parent);
            require(node.left ? bounds.right()<parent.left() : bounds.left()>parent.right(),"wrong side");
        }
        for (int j=0; j<i; ++j) require(!bounds.intersects(view->nodeBounds(j)),"overlap");
    }
    require(n==view->visibleCount(),"visibility mismatch");
}
}

int main(int argc, char** argv) try {
    QApplication app(argc,argv);
    app.setApplicationName("Mapamora");
    const auto args = app.arguments();
    require(args.size()>=2,"pass a .mm fixture");
    const QString file = args[1];
    const QByteArray before = readBytes(file);
    parserChecks();
    editChecks();
    styleChecks();
    toolChecks();
    clipboardChecks();
    QTemporaryDir preferences;
    require(preferences.isValid(),"preferences path");
    qputenv("MAPAMORA_SETTINGS_DIR",preferences.path().toUtf8());
    Window window;
    window.resize(1440,940);
    window.show();
    QApplication::processEvents();
    const int shot = args.indexOf("--snapshot");
    const auto capture = [&](const QString& name) {
        if (shot>0 && shot+1<args.size()) {
            require(window.grab().save(args[shot+1]+name+".png"),"snapshot failed");
        }
    };
    capture("-welcome");
    require(window.openFile(file,false),"load");
    QApplication::processEvents();
    MapView* view = window.mapView();
    const auto& doc = view->document();
    require(doc.version=="1.0.1" && view->selected()==0,"version/root");
    layoutChecks(view);
    capture("-fit");
    {
        require(doc.count()==15 && view->visibleCount()==13,"demo count");
        key(view,Qt::Key_Left);
        require(view->selected()>0 && doc.nodes[view->selected()].left,"left branch");
        key(view,Qt::Key_Right);
        require(view->selected()==0,"back from left");
    }
    const int shown = view->visibleCount();
    key(view,Qt::Key_Right);
    const int branch=view->selected();
    require(branch>0 && !doc.nodes[branch].left,"right branch");
    key(view,Qt::Key_Left);
    key(view,Qt::Key_Right);
    require(view->selected()==branch,"preferred child");
    key(view,Qt::Key_Space);
    require(view->visibleCount()<shown,"collapse");
    key(view,Qt::Key_Right);
    require(view->visibleCount()==shown && view->selected()==branch,"unfold in place");
    view->expandAll();
    const int count = doc.count();
    require(view->visibleCount()==count,"expand all");
    for (const QSize& size : {QSize(800,500),QSize(1366,768),QSize(1920,1080)}) {
        const auto scaleBefore=view->zoom();
        window.resize(size);
        QApplication::processEvents();
        require(view->zoom()==scaleBefore,"fit mode is sticky");
        view->fitMap();
        layoutChecks(view);
    }
    const auto center = view->mapFromScene(view->nodeBounds(0).center());
    mouse(view->viewport(),QEvent::MouseButtonPress,center,Qt::LeftButton,Qt::LeftButton);
    mouse(view->viewport(),QEvent::MouseButtonRelease,center,Qt::LeftButton,Qt::NoButton);
    require(view->selected()==0,"mouse selection");
    const auto s = view->zoom();
    QPoint pivot(332,233);
    const auto focus = view->mapToScene(pivot);
    QWheelEvent wheel(pivot,view->viewport()->mapToGlobal(pivot),{},QPoint(0,120),Qt::NoButton,
                      Qt::NoModifier,Qt::NoScrollPhase,false);
    QApplication::sendEvent(view->viewport(),&wheel);
    require(view->zoom()>s,"wheel zoom");
    require((view->mapFromScene(focus)-pivot).manhattanLength()<=3,"anchor moved");
    const auto pos = view->mapFromScene(focus);
    mouse(view->viewport(),QEvent::MouseButtonPress,{3,3},Qt::MiddleButton,Qt::MiddleButton);
    mouse(view->viewport(),QEvent::MouseMove,{55,34},Qt::NoButton,Qt::MiddleButton);
    mouse(view->viewport(),QEvent::MouseButtonRelease,{55,34},Qt::MiddleButton,Qt::NoButton);
    require(view->mapFromScene(focus)-pos==QPoint(52,31),"pan");
    view->actualSize();
    require(std::abs(view->zoom()-1.)<1e-6,"actual size");
    view->fitMap();
    layoutChecks(view);
    while(view->canUndo()) view->undo();
    require(!view->dirty(),"undo to clean state");
    require(!window.openFile(file+".does-not-exist",false) && doc.count()==count,"failed open");
    QTemporaryDir tmp;
    require(tmp.isValid(),"temporary dir");
    const QString copy = tmp.filePath("Äste mit Leerzeichen.mm");
    require(QFile::copy(file,copy),"temporary copy");
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(copy)});
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    QDragEnterEvent drag(QPointF(50,60),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
#else
    QDragEnterEvent drag(QPoint(50,60),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
#endif
    QApplication::sendEvent(&window,&drag);
    require(drag.isAccepted(),"drag rejected");
    QDropEvent drop(QPointF(50,60),Qt::CopyAction,&mime,Qt::LeftButton,Qt::NoModifier);
    QApplication::sendEvent(&window,&drop);
    require(drop.isAccepted() && window.windowTitle().contains("Äste mit Leerzeichen"),"drop");
    require(readBytes(file)==before && readBytes(copy)==before,"file changed");
    guiSearch(window);
    auto* tabs=window.findChild<QTabBar*>("documents");
    auto* second=window.mapView();
    require(tabs && tabs->count()==2 && view!=second,"separate tabs");
    auto control=[&](int code) {
        window.activateWindow();
        window.mapView()->setFocus();
        QApplication::processEvents();
        QKeyEvent press(QEvent::KeyPress,code,Qt::ControlModifier);
        QApplication::sendEvent(window.mapView(),&press);
        QApplication::processEvents();
    };
    second->zoomBy(1.25);
    const auto mag=second->zoom();
    second->apply(second->document().rename(0,"Second"),0);
    control(Qt::Key_PageUp);
    require(window.mapView()==view && !view->dirty() && view->document().xml==before,"previous tab");
    control(Qt::Key_PageDown);
    require(window.mapView()==second && second->dirty() && second->zoom()==mag,"next tab preserves zoom");
    require(window.openFile(copy,false) && tabs->count()==2 && second->dirty(),"reopen preserves edits");
    control(Qt::Key_Z);
    require(!second->dirty() && second->document().xml==before,"per-tab undo");
    control(Qt::Key_W);
    require(window.mapView()==view && tabs->count()==1,"close tab");
    control(Qt::Key_W);
    require(!tabs->isVisible() && !window.mapView()->document().count(),"welcome after closing last tab");
    require(window.openFile(file,false),"restore demo");
    bool accepted=false;
    QTimer::singleShot(20,[&]{
        if (auto* panel=qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            auto* fit=panel->findChild<QCheckBox*>("fit");
            auto* scroll=panel->findChild<QCheckBox*>("scroll");
            if (fit && scroll) {
                fit->setChecked(false);
                scroll->setChecked(true);
                accepted=true;
            }
            panel->accept();
        }
    });
    control(Qt::Key_Comma);
    require(accepted && window.mapView()->wheelScroll,"settings shortcut");
    require(window.openFile(copy,false),"reset test fixture");
    require(window.mapView()->zoom()==1 && window.mapView()->wheelScroll,"settings on new tab");
    auto* source=window.mapView();
    const auto url=QUrl::fromLocalFile(QFileInfo(file).absoluteFilePath()).toString(QUrl::FullyEncoded);
    source->apply(source->document().setLink(0,url+"#ID_2"),0);
    QTimer::singleShot(20,[]{
        if (auto* box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            for (auto* button:box->buttons()) {
                if (box->buttonRole(button)==QMessageBox::AcceptRole) { button->click(); return; }
            }
            box->reject();
        }
    });
    control(Qt::Key_Return);
    require(window.mapView()!=source && window.mapView()->document().nodes[window.mapView()->selected()].id=="ID_2",
            "local file link with anchor");
    require(window.openFile(copy,false) && window.mapView()==source && source->dirty(),"back to link source");
    source->undo();
    {
        Window restarted;
        require(restarted.mapView()->wheelScroll,"settings persisted");
    }
    guiEdits(window,copy,shot>0 && shot+1<args.size()?args[shot+1]:QString());
    require(readBytes(file)==before,"original changed");
    std::cout << "OK: " << count << " nodes, Qt " << qVersion() << ", " << before.size() << " bytes unchanged\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Test failed: " << e.what() << '\n';
    return 1;
}
