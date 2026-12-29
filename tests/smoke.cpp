#include "window.h"

#include <QApplication>
#include <QDropEvent>
#include <QFile>
#include <QKeyEvent>
#include <QMimeData>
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
        window.resize(size);
        QApplication::processEvents();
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
    require(view->zoom()>s && !view->fitsWindow(),"wheel zoom");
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
    std::cout << "OK: " << count << " nodes, Qt " << qVersion() << ", " << before.size() << " bytes unchanged\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "Test failed: " << e.what() << '\n';
    return 1;
}
