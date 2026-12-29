#include "mapview.h"
#include "symbols.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QIcon>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QMessageBox>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTextLayout>
#include <QToolTip>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace mapamora {
namespace {
constexpr qreal branchGap = 36;
constexpr qreal siblingGap = 6;
constexpr qreal iconSpace = 19;
constexpr qreal nodePadding = 5;
constexpr qreal maxLabelWidth = 600;
const QColor edge("#868f98");
const QColor accent("#07786e");

void drawBadge(QPainter& painter, const QString& id, const QRectF& rect) {
    const bool priority = id.size() == 6 && id.startsWith("full-") && id.back().isDigit();
    const bool important = id == "messagebox_warning" || id == "yes";
    const QString text = priority ? id.right(1) : important ? "!" : "?";
    const QColor fill = important ? QColor("#c3362c") : priority ? QColor("#256799") : QColor("#64717d");
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    if (important) painter.drawEllipse(rect);
    else painter.drawRoundedRect(rect,3,3);
    auto font = painter.font();
    font.setBold(true);
    font.setPixelSize(12);
    painter.setFont(font);
    painter.setPen(Qt::white);
    painter.drawText(rect,Qt::AlignCenter,text);
}
} // namespace

QIcon badgeIcon(const QString& id) {
    QIcon result;
    for (int size:{18,36,54}) {
        QPixmap pix(size,size);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(size/18.,size/18.);
        drawBadge(p,id,QRectF(1,1,16,16));
        p.end();
        result.addPixmap(pix);
    }
    return result;
}

// Text measurement and drawing share one layout. A wrapped node therefore
// reserves exactly the space used by its lines at every zoom factor.
class NodeItem final : public QGraphicsItem {
public:
    const Node& node;
    const int index;
    qreal heightNeeded = 0;
    bool active = false;
    bool hover = false, secondary=false;
    QRectF body;
    QRectF marker,linkRect;
    QTextLayout label;
    QPointF origin;
    int type() const override { return UserType + 1; }

    NodeItem(const Node& n, int i, const QFont& base,bool collapsed) : node(n), index(i) {
        const bool root = i == 0;
        auto font = base;
        if (!n.fontName.isEmpty() && n.fontName!="SansSerif" && n.fontName!="Dialog")
            font.setFamily(n.fontName);
        font.setPixelSize(n.fontSize>0?qRound(std::clamp(n.fontSize,6,96)*1.25):(root?17:15));
        font.setBold(n.bold);
        font.setItalic(n.italic);
        font.setHintingPreference(QFont::PreferNoHinting);
        label.setFont(font);
        QString text = n.text;
        text.replace("\r\n","\n").replace('\r','\n').replace('\n',QChar::LineSeparator);
        if (text.isEmpty()) text = QStringLiteral(" ");
        label.setText(text);
        QTextOption options;
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        options.setUseDesignMetrics(true);
        label.setTextOption(options);
        label.setCacheEnabled(true);
        label.beginLayout();
        qreal w = 0, h = 0;
        while (true) {
            auto line = label.createLine();
            if (!line.isValid()) break;
            line.setLineWidth(root ? 420 : maxLabelWidth);
            line.setPosition(QPointF(0,h));
            h += std::ceil(line.height());
            w = std::max(w,std::ceil(line.naturalTextWidth()));
        }
        label.endLayout();
        const qreal badges = iconSpace * (n.icons.size() + int(!n.link.isEmpty()));
        const qreal contentW = std::max(qreal(12),w) + badges;
        const qreal contentH = std::max(qreal(18),h);
        const qreal width = root ? std::max(qreal(100),contentW * 1.42 + 14) : contentW + 2 * nodePadding;
        const qreal height = root ? std::max(qreal(48),contentH * 1.42 + 12) : contentH + 4;
        body = QRectF(0,0,std::ceil(width),std::ceil(height));
        origin = QPointF((body.width()-contentW)/2+badges,(body.height()-h)/2-1);
        if (!n.link.isEmpty()) linkRect=QRectF(origin.x()-iconSpace,body.center().y()-9,17,17);
        if (collapsed && !n.children.empty())
            marker = QRectF(n.left ? -8 : body.width(),body.height()-4,8,8);
        if (!n.link.isEmpty()) setToolTip(n.link.toHtmlEscaped().prepend("<p>").append("</p>"));
        setAcceptHoverEvents(true);
        setAcceptedMouseButtons(Qt::NoButton);
        setZValue(1);
    }
    QRectF boundingRect() const override {
        return body.united(marker).adjusted(-2,-2,2,2);
    }
    void hoverEnterEvent(QGraphicsSceneHoverEvent*) override { hover = true; update(); }
    void hoverLeaveEvent(QGraphicsSceneHoverEvent*) override { hover = false; update(); }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setRenderHint(QPainter::TextAntialiasing);
        const QColor paper(node.background), ink(node.foreground);
        const QColor fill = paper.isValid()?paper:secondary ? QColor("#ffebd4") : active ? QColor("#d7eeeb") : hover ? QColor("#ebf5f4") : Qt::white;
        if (!index) {
            p->setPen(QPen(active ? accent : QColor("#61717b"),1.4));
            p->setBrush(fill);
            p->drawEllipse(body);
        } else {
            if (active || hover || secondary || paper.isValid()) {
                p->setPen(paper.isValid() && (active || hover || secondary)
                          ? QPen(secondary?QColor("#d88332"):accent,1.5) : QPen(Qt::NoPen));
                p->setBrush(fill);
                p->drawRoundedRect(body,3,3);
            }
            else p->fillRect(body,Qt::white);
            p->setPen(QPen(secondary ? QColor("#d88332") : active ? accent : edge,active || secondary ? 1.6 : 1));
            p->drawLine(body.bottomLeft(),body.bottomRight());
        }
        if (!marker.isEmpty()) {
            p->setBrush(Qt::white);
            p->setPen(QPen(accent,1.3));
            p->drawEllipse(marker);
        }
        qreal x = origin.x() - iconSpace * (node.icons.size() + int(!node.link.isEmpty()));
        for (const auto& icon : node.icons) {
            drawBadge(*p,icon,QRectF(x,body.center().y()-8,16,16));
            x += iconSpace;
        }
        if (!node.link.isEmpty()) drawSymbol(*p,Symbol::Link,QRectF(x,body.center().y()-9,17,17),accent);
        p->setPen(ink.isValid()?ink:fill.lightness()<115?QColor(Qt::white):QColor("#18242c"));
        label.draw(p,origin);
        p->restore();
    }
};

MapView::MapView(QWidget* parent) : QGraphicsView(parent) {
    setScene(&canvas);
    setFrameShape(QFrame::NoFrame);
    setBackgroundBrush(Qt::white);
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setTransformationAnchor(NoAnchor);
    setResizeAnchor(AnchorViewCenter);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAcceptDrops(false);
    setAccessibleName("Mindmap");
}

void MapView::notify() { if (changed) changed(); }

void MapView::showMap(Document value,bool fresh) {
    cancelMove();
    cutMemory={};
    saved=fresh?QByteArray():value.xml;
    dirtyFlag=fresh;
    past.clear();
    future.clear();
    extra.clear();
    canvas.clear();
    items.clear();
    doc = std::move(value);
    temporary.assign(doc.nodes.size(),false);
    current = doc.count() ? 0 : -1;
    preferred.assign(doc.nodes.size(),-1);
    buildScene();
    fitMap();
}

void MapView::markSaved() {
    saved=doc.xml;
    dirtyFlag=false;
    notify();
}

void MapView::restore(Document value,int next,bool reveal) {
    // Keep the viewport steady for insert/delete. When a branch changes
    // height, pin the same visible node to its prior position.
    cancelMove();
    const auto center=mapToScene(viewport()->rect().center());
    const bool pin=doc.count()==value.count() && next==current;
    const auto oldPosition=nodeBounds(current).center();
    canvas.clear();
    extra.clear();
    doc=std::move(value);
    dirtyFlag=doc.xml!=saved;
    current=next>=0 && next<doc.count()?next:0;
    temporary.assign(doc.nodes.size(),false);
    for (int p=doc.nodes[current].parent;p>=0;p=doc.nodes[p].parent)
        temporary[p]=doc.nodes[p].folded;
    buildScene();
    preferred.assign(doc.nodes.size(),-1);
    for (int i=current;i>0;i=doc.nodes[i].parent) preferred[doc.nodes[i].parent]=i;
    centerOn(pin ? center+(nodeBounds(current).center()-oldPosition) : center);
    if (reveal) ensureVisible(items[current],18,18);
    notify();
}

bool MapView::apply(QByteArray bytes,int next,bool reveal) {
    if (bytes==doc.xml) return false;
    Document result;
    QString error;
    if (!parseMap(bytes,result,error)) {
        QMessageBox::warning(this,"Änderung nicht übernommen",error);
        return false;
    }
    past.push_back({doc.xml,current});
    future.clear();
    const auto limit=std::clamp<qsizetype>((64*1024*1024)/std::max<qsizetype>(1,bytes.size()),4,100);
    while (past.size()>size_t(limit)) past.pop_front();
    restore(std::move(result),next,reveal);
    return true;
}
void MapView::history(std::deque<State>& from,std::deque<State>& to) {
    if (from.empty()) return;
    Document result;
    QString error;
    if (!parseMap(from.back().xml,result,error)) return;
    to.push_back({doc.xml,current});
    const auto index=from.back().selected;
    from.pop_back();
    restore(std::move(result),index,true);
}
void MapView::undo() { history(past,future); }
void MapView::redo() { history(future,past); }

void MapView::jump(int index) {
    if (index<0 || index>=doc.count()) return;
    if (!items[index]) {
        clearSelectionGroup();
        for (int p=doc.nodes[index].parent;p>=0;p=doc.nodes[p].parent)
            temporary[p]=doc.nodes[p].folded;
        buildScene();
    }
    select(index,true);
    centerOn(nodeBounds(index).center());
}

void MapView::drawArrows() {
    auto head=[&](QPointF end,QPointF control,const QColor& color) {
        QLineF axis(end,control);
        if (axis.length()<1) return;
        axis.setLength(10);
        auto normal=axis.normalVector();
        normal.setLength(4.5);
        const auto d=normal.p2()-normal.p1();
        QPolygonF shape{end,axis.p2()+d,axis.p2()-d};
        auto* tip=canvas.addPolygon(shape,Qt::NoPen,QBrush(color));
        tip->setZValue(.6);
        bounds=bounds.united(tip->sceneBoundingRect());
    };
    for (int i=0;i<doc.count();++i) if (items[i]) {
        const auto& src=doc.nodes[i];
        for (const auto& a:src.arrows) {
            const int j=doc.ids.value(a.destination,-1);
            if (j<0 || !items[j] || i==j) continue;
            const auto one=nodeBounds(i), two=nodeBounds(j);
            const qreal dy=std::abs(one.center().y()-two.center().y());
            const qreal direction=src.left?-1:1;
            QPointF p,q,c1,c2;
            if (src.left==doc.nodes[j].left && dy>=22 && i && j) {
                const auto px=src.left?one.left():one.right();
                const auto qx=src.left?two.left():two.right();
                p={px+direction*2,one.center().y()};
                q={qx+direction*2,two.center().y()};
                const auto flank=(src.left?std::min(px,qx):std::max(px,qx))+
                                  direction*std::clamp(34+dy*.43,48.,170.);
                c1={flank,p.y()}; c2={flank,q.y()};
            } else {
                const bool up=one.center().y()+two.center().y()<=0;
                const auto side=up?-1.:1.;
                p={one.center().x(),(up?one.top():one.bottom())+side*2};
                q={two.center().x(),(up?two.top():two.bottom())+side*2};
                const auto y=(up?std::min(p.y(),q.y()):std::max(p.y(),q.y()))+
                              side*std::clamp(std::abs(p.x()-q.x())*.27,48.,200.);
                c1={p.x(),y}; c2={q.x(),y};
            }
            QColor color(a.color);
            if (!color.isValid()) color=accent;
            QPainterPath curve(p);
            curve.cubicTo(c1,c2,q);
            auto* path=canvas.addPath(curve,QPen(color,1.7,Qt::SolidLine,Qt::RoundCap));
            path->setZValue(.5);
            bounds=bounds.united(path->sceneBoundingRect());
            if (a.startHead) head(p,c1,color);
            if (a.endHead) head(q,c2,color);
        }
    }
}

qreal MapView::groupHeight(int index, bool left) const {
    const auto& parent = doc.nodes[index];
    if (folded(index)) return 0;
    qreal total = 0;
    for (int c : parent.children) {
        if (doc.nodes[c].left == left) {
            if (total) total += siblingGap;
            total += items[c]->heightNeeded;
        }
    }
    return total;
}

void MapView::buildScene() {
    canvas.clear();
    items.assign(doc.nodes.size(),nullptr);
    shown = 0;
    bounds = {};
    if (!doc.count()) return;
    // The parser emits preorder. Only instantiate visible nodes, then measure
    // bottom-up. Left and right first-level branches use independent columns.
    for (int i=0; i<doc.count(); ++i) {
        const int parent = doc.nodes[i].parent;
        if (parent >= 0 && (!items[parent] || folded(parent))) continue;
        auto* item = new NodeItem(doc.nodes[i],i,font(),folded(i));
        canvas.addItem(item);
        item->active = i == current;
        items[i] = item;
        ++shown;
    }
    for (int i=doc.count()-1; i>=0; --i) {
        if (auto* item = items[i])
            item->heightNeeded = std::max({item->body.height(),groupHeight(i,false),groupHeight(i,true)});
    }
    place(0,-items[0]->body.width()/2,0);
    drawArrows();
    canvas.setSceneRect(bounds.adjusted(-8,-8,8,8));
    updateRange();
}

void MapView::place(int index, qreal x, qreal centerY) {
    auto* item = items[index];
    item->setPos(x,centerY - item->body.height()/2);
    bounds = bounds.united(item->sceneBoundingRect());
    if (folded(index)) return;
    if (!index || doc.nodes[index].left) placeChildren(index,true);
    if (!index || !doc.nodes[index].left) placeChildren(index,false);
}

void MapView::placeChildren(int index, bool left) {
    const qreal sign = left ? -1 : 1;
    const QRectF parent = nodeBounds(index);
    const QPointF from(left ? parent.left() : parent.right(), index ? parent.bottom() : parent.center().y());
    const qreal gap = index ? branchGap : 59;
    qreal y = parent.center().y() - groupHeight(index,left)/2;
    for (int c : doc.nodes[index].children) {
        if (doc.nodes[c].left != left) continue;
        auto* child = items[c];
        const qreal nearX = from.x() + sign*gap;
        place(c, nearX - (left ? child->body.width() : 0), y + child->heightNeeded/2);
        y += child->heightNeeded + siblingGap;
        const QPointF to(nearX,nodeBounds(c).bottom());
        QPainterPath edgePath(from);
        edgePath.cubicTo(from+QPointF(sign*gap*.44,0),to-QPointF(sign*gap*.54,0),to);
        canvas.addPath(edgePath,QPen(edge,1,Qt::SolidLine,Qt::RoundCap));
    }
}

QRectF MapView::nodeBounds(int index) const {
    if (index < 0 || index >= doc.count() || !items[index]) return {};
    return items[index]->body.translated(items[index]->pos());
}

void MapView::updateRange() {
    // Additional scrollable space keeps a one-sided map movable even at fit.
    const qreal dx = viewport()->width()/zoom(), dy = viewport()->height()/zoom();
    setSceneRect(bounds.adjusted(-dx,-dy,dx,dy));
}

void MapView::fitMap() {
    if (bounds.isEmpty() || viewport()->width()<2 || viewport()->height()<2) return;
    const qreal margin = std::min(32.,std::min(viewport()->width(),viewport()->height())*.055);
    const qreal s = std::min({(viewport()->width()-2*margin)/bounds.width(),
                              (viewport()->height()-2*margin)/bounds.height(),1.35});
    setTransform(QTransform::fromScale(s,s));
    updateRange();
    centerOn(bounds.center());
    notify();
}

void MapView::zoomAt(qreal scale, const QPoint& anchor) {
    if (!doc.count()) return;
    const auto focus = mapToScene(anchor);
    const qreal s = std::clamp(scale, std::min(0.06,zoom()), 6.);
    setTransform(QTransform::fromScale(s,s));
    updateRange();
    const auto d = QPointF(anchor) - QRectF(viewport()->rect()).center();
    centerOn(focus - d/s);
    notify();
}
void MapView::zoomBy(qreal factor) { zoomAt(zoom()*factor,viewport()->rect().center()); }
void MapView::actualSize() { zoomAt(1.,viewport()->rect().center()); }
void MapView::centerRoot() {
    if (!doc.count()) return;
    select(0,false);
    centerOn(nodeBounds(0).center());
    notify();
}
void MapView::resizeEvent(QResizeEvent* e) {
    QGraphicsView::resizeEvent(e);
    updateRange();
}
void MapView::pan(const QPointF& offset) {
    panRemainder += offset;
    const auto delta = panRemainder.toPoint();
    panRemainder -= delta;
    horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
    verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
    notify();
}
void MapView::wheelEvent(QWheelEvent* e) {
    if ((wheelScroll || !e->pixelDelta().isNull()) && !(e->modifiers() & Qt::ControlModifier)) {
        pan(e->pixelDelta().isNull()?e->angleDelta():e->pixelDelta());
    } else {
        const qreal steps = !e->angleDelta().isNull() ? e->angleDelta().y()/120. : e->pixelDelta().y()/80.;
        zoomAt(zoom()*std::pow(1.15, steps), e->position().toPoint());
    }
    e->accept();
}
bool MapView::viewportEvent(QEvent* e) {
    if (e->type()==QEvent::NativeGesture) {
        const auto* gesture = static_cast<QNativeGestureEvent*>(e);
        if (gesture->gestureType()==Qt::ZoomNativeGesture) {
            zoomAt(zoom()*(1+gesture->value()),gesture->position().toPoint());
            return true;
        }
    }
    return QGraphicsView::viewportEvent(e);
}

int MapView::hit(const QPoint& pos) const {
    const auto* item = itemAt(pos);
    if (item && item->type()==QGraphicsItem::UserType+1)
        return static_cast<const NodeItem*>(item)->index;
    return -1;
}

void MapView::clearSelectionGroup() {
    for (int i:extra) {
        items[i]->secondary=false;
        items[i]->update();
    }
    extra.clear();
    notify();
}

void MapView::select(int index, bool reveal,bool add) {
    if (index < 0 || index >= doc.count() || !items[index]) return;
    if (!add) clearSelectionGroup();
    else {
        const auto it=std::find(extra.begin(),extra.end(),index);
        if (it!=extra.end()) {
            extra.erase(it);
            items[index]->secondary=false;
            items[index]->update();
            notify();
            return;
        }
        if (index==current && !extra.empty()) {
            index=extra.back();
            extra.pop_back();
            items[index]->secondary=false;
        } else if (current>=0 && index!=current) {
            extra.push_back(current);
            items[current]->secondary=true;
        }
    }
    if (current>=0) {
        items[current]->active=false;
        items[current]->update();
    }
    current=index;
    items[index]->active=true;
    items[index]->update();
    const int parent=doc.nodes[index].parent;
    if (parent>=0) preferred[parent]=index;
    if (reveal) ensureVisible(items[index],18,18);
    notify();
}

void MapView::toggleSelected() {
    if (current>=0 && temporary[current]) {
        clearSelectionGroup();
        temporary[current]=false;
        buildScene();
        notify();
        return;
    }
    if (current>=0) apply(doc.fold(current),current,false);
}
void MapView::expandAll() {
    if (current>=0) apply(doc.fold(-1),current,false);
}

void MapView::copyText() const {
    if (current >= 0) QApplication::clipboard()->setText(doc.nodes[current].text);
}

namespace {
constexpr auto branchMime="application/x-mapamora-branches+xml";
}
std::vector<int> MapView::selection() const {
    auto list=extra;
    if (current>=0) list.push_back(current);
    std::sort(list.begin(),list.end());
    return list;
}
void MapView::copyBranch(bool cut) {
    if (current<0 || (cut && (current==0 || !extra.empty()))) return;
    std::vector<int> roots;
    for (int i:selection()) {
        if (roots.empty() || i>=doc.nodes[roots.back()].after) roots.push_back(i);
    }
    QString text;
    auto* data=new QMimeData;
    const auto fragment=doc.fragment(roots,&text);
    data->setData(branchMime,fragment);
    data->setText(text);
    QApplication::clipboard()->setMimeData(data);
    cutMemory={};
    if (cut) {
        const auto old=doc.xml;
        const int from=current;
        if (QApplication::clipboard()->mimeData()->data(branchMime)==fragment &&
            apply(doc.remove(from),doc.nodes[from].parent))
            cutMemory={old,doc.xml,fragment,from};
    }
}
void MapView::pasteBranch(bool plain) {
    if (current<0 || doc.nodes[current].encrypted) return;
    const auto* data=QApplication::clipboard()->mimeData();
    if (!data) return;
    QByteArray bytes=plain?QByteArray():data->data(branchMime);
    if (bytes.isEmpty() && data->hasText()) bytes=Document::fromText(data->text());
    if (bytes.isEmpty()) return;
    int next=current;
    QString error;
    Document clip;
    if (!parseMap(bytes,clip,error)) {
        QMessageBox::warning(this,"Einfügen fehlgeschlagen",error);
        return;
    }
    bool left=false;
    if (!current) {
        int balance=0;
        for (int c:doc.nodes.front().children) balance+=doc.nodes[c].left?-1:1;
        left=balance>0;
    }
    // A cut followed immediately by paste in this map is a move. Keep
    // references from other nodes, including arrows into the cut branch.
    if (bytes==cutMemory.fragment && doc.xml==cutMemory.after) {
        Document original;
        if (parseMap(cutMemory.before,original,error)) {
            const int from=cutMemory.source;
            const int to=current<from?current:current+original.nodes[from].after-from;
            auto changed=original.move(from,to,Placement::Child,left,next);
            if (apply(changed,next)) cutMemory={};
            return;
        }
    }
    const auto changed=doc.paste(clip,current,Placement::Child,left,next);
    apply(changed,next);
}
void MapView::reorder(int direction) {
    if (current<=0 || !extra.empty()) return;
    const auto& n=doc.nodes[current];
    const auto& siblings=doc.nodes[n.parent].children;
    int neighbor=-1;
    for (int i:siblings) if (doc.nodes[i].left==n.left) {
        if (direction<0 && i<current) neighbor=i;
        if (direction>0 && i>current) { neighbor=i; break; }
    }
    if (neighbor<0) return;
    int next=current;
    auto changed=doc.move(current,neighbor,direction<0?Placement::Before:Placement::After,n.left,next);
    apply(changed,next);
}
void MapView::cancelMove() {
    pending=-1;
    if (moving) {
        moving=false;
        viewport()->unsetCursor();
        viewport()->update();
    }
}
void MapView::updateDrop(const QPoint& pos,bool copy) {
    const auto point=mapToScene(pos);
    dropTarget=hit(pos);
    if (dropTarget>=0) {
        const auto& src=doc.nodes[pending];
        const QRectF target=nodeBounds(dropTarget);
        const auto ratio=(point.y()-target.top())/target.height();
        dropWhere=!dropTarget?Placement::Child:ratio<.25?Placement::Before:
                  ratio>.75?Placement::After:Placement::Child;
        dropLeft=point.x()<target.center().x();
        const int dest=dropWhere==Placement::Child?dropTarget:doc.nodes[dropTarget].parent;
        if ((dropTarget>=pending && dropTarget<src.after) || dest<0 ||
            doc.nodes[dest].encrypted) dropTarget=-1;
    }
    viewport()->setCursor(dropTarget<0?Qt::ForbiddenCursor:copy?Qt::DragCopyCursor:Qt::DragMoveCursor);
    viewport()->update();
}
void MapView::drawForeground(QPainter* p,const QRectF&) {
    if (!moving || dropTarget<0) return;
    const QRectF r=nodeBounds(dropTarget);
    p->save();
    p->setPen(QPen(accent,2./zoom(),Qt::SolidLine,Qt::RoundCap));
    if (dropWhere==Placement::Child) {
        p->setBrush(QColor(8,121,111,30));
        if (dropTarget) p->drawRoundedRect(r,4,4);
        else {
            p->drawEllipse(r);
            p->setBrush(accent);
            p->drawEllipse(QPointF(dropLeft?r.left():r.right(),r.center().y()),4,4);
        }
    } else {
        const qreal y=dropWhere==Placement::Before?r.top():r.bottom();
        p->drawLine(QPointF(r.left(),y),QPointF(r.right(),y));
    }
    p->restore();
}

void MapView::moveHorizontal(bool left) {
    const auto& node = doc.nodes[current];
    if (current != 0 && node.left != left) {
        select(node.parent,true);
        return;
    }
    if (folded(current)) {
        toggleSelected();
        return;
    }
    const int last = preferred[current];
    if (last >= 0 && doc.nodes[last].left == left) {
        select(last,true);
        return;
    }
    int best = -1;
    qreal distance = 1e15;
    for (int child : node.children) {
        if (doc.nodes[child].left != left) continue;
        const qreal dy = std::abs(nodeBounds(child).center().y()-nodeBounds(current).center().y());
        if (dy < distance) { best = child; distance = dy; }
    }
    select(best,true);
}

void MapView::moveVertical(int direction) {
    const auto& node = doc.nodes[current];
    if (node.parent < 0) return;
    int previous = -1;
    bool passed = false;
    for (int sibling : doc.nodes[node.parent].children) {
        if (doc.nodes[sibling].left != node.left) continue;
        if (sibling == current) {
            if (direction < 0) { select(previous,true); return; }
            passed = true;
        } else if (passed) {
            select(sibling,true);
            return;
        }
        previous = sibling;
    }
}

void MapView::keyPressEvent(QKeyEvent* e) {
    if (current >= 0 && e->modifiers() == Qt::NoModifier) {
        switch (e->key()) {
        case Qt::Key_Left: moveHorizontal(true); return;
        case Qt::Key_Right: moveHorizontal(false); return;
        case Qt::Key_Up: moveVertical(-1); return;
        case Qt::Key_Down: moveVertical(1); return;
        case Qt::Key_Space: if (!e->isAutoRepeat()) toggleSelected(); return;
        case Qt::Key_Home: centerRoot(); return;
        default: break;
        }
    }
    if (typing && current>=0 && !(e->modifiers()&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier))
            && !e->text().isEmpty() && e->text().front().isPrint() && e->key()!=Qt::Key_Space) {
        typing(e->text());
        e->accept();
        return;
    }
    QGraphicsView::keyPressEvent(e);
}

void MapView::mousePressEvent(QMouseEvent* e) {
    cancelMove();
    const auto pos = e->position().toPoint();
    const int index = hit(pos);
    if (e->button()==Qt::RightButton && index>=0 && context) {
        if (index!=current) select(index,false);
        context(e->globalPosition().toPoint());
        e->accept();
    } else if (e->button()==Qt::LeftButton && index>=0) {
        const bool ctrl=e->modifiers()&Qt::ControlModifier;
        select(index,false,ctrl);
        if (index>0 && !ctrl) {
            pending=index;
            lastDrag=pos;
        }
        if (ctrl) { e->accept(); return; }
        const auto* item = items[index];
        if (!item->linkRect.isEmpty() && item->linkRect.contains(item->mapFromScene(mapToScene(pos))) && activateLink) {
            cancelMove();
            activateLink();
            e->accept();
            return;
        }
        if (!item->marker.isEmpty() && item->marker.adjusted(-2,-2,2,2).contains(
                item->mapFromScene(mapToScene(pos)))) toggleSelected();
        e->accept();
    } else if (e->button()==Qt::LeftButton || e->button()==Qt::MiddleButton) {
        dragging = true;
        lastDrag = pos;
        viewport()->setCursor(Qt::ClosedHandCursor);
        e->accept();
    } else QGraphicsView::mousePressEvent(e);
}
void MapView::mouseMoveEvent(QMouseEvent* e) {
    if (pending>0 && (e->buttons()&Qt::LeftButton)) {
        const auto pos=e->position().toPoint();
        if (moving || (pos-lastDrag).manhattanLength()>=QApplication::startDragDistance()) {
            moving=true;
            const int dx=pos.x()<18?-1:pos.x()>viewport()->width()-18?1:0;
            const int dy=pos.y()<18?-1:pos.y()>viewport()->height()-18?1:0;
            if (dx||dy) pan(QPointF(-dx*12,-dy*12));
            updateDrop(pos,e->modifiers()&Qt::ControlModifier);
        }
        e->accept();
        return;
    }
    if (dragging) {
        const auto pos = e->position().toPoint();
        pan(pos-lastDrag);
        lastDrag = pos;
        e->accept();
    } else QGraphicsView::mouseMoveEvent(e);
}
void MapView::mouseReleaseEvent(QMouseEvent* e) {
    if (pending>0 && e->button()==Qt::LeftButton) {
        const int from=pending;
        const bool copy=e->modifiers()&Qt::ControlModifier;
        if (moving) updateDrop(e->position().toPoint(),copy);
        const int to=moving?dropTarget:-1;
        cancelMove();
        if (to>=0) {
            int next=from;
            QByteArray bytes;
            if (copy) {
                Document part;
                QString error;
                if (!parseMap(doc.fragment({from}),part,error)) return;
                bytes=doc.paste(part,to,dropWhere,dropLeft,next);
            } else bytes=doc.move(from,to,dropWhere,dropLeft,next);
            apply(bytes,next);
        }
        e->accept();
        return;
    }
    if (dragging && (e->button()==Qt::LeftButton || e->button()==Qt::MiddleButton)) {
        dragging = false;
        viewport()->unsetCursor();
        e->accept();
    } else QGraphicsView::mouseReleaseEvent(e);
}
void MapView::mouseDoubleClickEvent(QMouseEvent* e) {
    if (e->button()!=Qt::LeftButton) { QGraphicsView::mouseDoubleClickEvent(e); return; }
    const int index = hit(e->position().toPoint());
    if (index<0) fitMap();
    else { select(index,false); toggleSelected(); }
    e->accept();
}
} // namespace mapamora
