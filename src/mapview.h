#pragma once
#include "document.h"
#include <QGraphicsScene>
#include <QGraphicsView>
#include <functional>
#include <deque>

namespace mapamora {
class NodeItem;
QIcon badgeIcon(const QString& id);

class MapView final : public QGraphicsView {
public:
    explicit MapView(QWidget* parent = nullptr);
    bool wheelScroll=false;
    void showMap(Document value, bool fresh=false);
    void fitMap();
    void zoomBy(qreal factor);
    void actualSize();
    void centerRoot();
    void copyText() const;
    std::vector<int> selection() const;
    void copyBranch(bool cut=false);
    void pasteBranch(bool plain=false);
    void reorder(int direction);
    void cancelMove();
    void toggleSelected();
    void expandAll();
    const Document& document() const { return doc; }
    QRectF mapBounds() const { return bounds; }
    QRectF nodeBounds(int index) const;
    int visibleCount() const { return shown; }
    int selected() const { return current; }
    qreal zoom() const { return transform().m11(); }
    const std::vector<int>& sources() const { return extra; }
    void clearSelectionGroup();
    bool apply(QByteArray bytes,int next,bool reveal=true);
    void undo();
    void redo();
    bool canUndo() const { return !past.empty(); }
    bool canRedo() const { return !future.empty(); }
    bool dirty() const { return dirtyFlag; }
    void markSaved();
    const QByteArray& savedBytes() const { return saved; }
    void jump(int index);
    std::function<void()> changed;
    std::function<void()> activateLink;
    std::function<void(const QString&)> typing;
    std::function<void(const QPoint&)> context;

protected:
    void drawForeground(QPainter*,const QRectF&) override;
    void resizeEvent(QResizeEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    bool viewportEvent(QEvent*) override;

private:
    struct State { QByteArray xml; int selected; };
    std::deque<State> past,future;
    QByteArray saved;
    std::vector<int> extra;
    bool dirtyFlag=false;
    Document doc;
    QGraphicsScene canvas;
    std::vector<NodeItem*> items;
    std::vector<int> preferred;
    QRectF bounds;
    int current = -1;
    int shown = 0;
    struct Cut { QByteArray before,after,fragment; int source=-1; } cutMemory;
    bool dragging = false;
    bool moving=false,dropLeft=false;
    int pending=-1,dropTarget=-1;
    Placement dropWhere=Placement::Child;
    void updateDrop(const QPoint& pos,bool copy);
    QPoint lastDrag;
    QPointF panRemainder;

    void restore(Document value,int next,bool reveal);
    void history(std::deque<State>& from,std::deque<State>& to);
    std::vector<bool> temporary;
    bool folded(int i) const { return doc.nodes[i].folded && !temporary[i]; }
    void notify();
    void buildScene();
    void drawArrows();
    void place(int index, qreal x, qreal centerY);
    void placeChildren(int index, bool left);
    qreal groupHeight(int index, bool left) const;
    void zoomAt(qreal value, const QPoint& anchor);
    void updateRange();
    void pan(const QPointF& offset);
    void select(int index, bool reveal,bool add=false);
    void moveHorizontal(bool left);
    void moveVertical(int direction);
    int hit(const QPoint& pos) const;
};
} // namespace mapamora
