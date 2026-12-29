#pragma once
#include "document.h"

#include <QGraphicsScene>
#include <QGraphicsView>
#include <functional>

namespace mapamora {
class NodeItem;

class MapView final : public QGraphicsView {
public:
    explicit MapView(QWidget* parent = nullptr);
    void showMap(Document value);
    void fitMap();
    void zoomBy(qreal factor);
    void actualSize();
    void centerRoot();
    void copyText() const;
    void toggleSelected();
    void expandAll();
    const Document& document() const { return doc; }
    QRectF mapBounds() const { return bounds; }
    QRectF nodeBounds(int index) const;
    int visibleCount() const { return shown; }
    int selected() const { return current; }
    qreal zoom() const { return transform().m11(); }
    bool fitsWindow() const { return autoFit; }
    std::function<void()> changed;

protected:
    void resizeEvent(QResizeEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    bool viewportEvent(QEvent*) override;

private:
    Document doc;
    QGraphicsScene canvas;
    std::vector<NodeItem*> items;
    std::vector<int> preferred;
    QRectF bounds;
    int current = -1;
    int shown = 0;
    bool autoFit = true;
    bool dragging = false;
    QPoint lastDrag;
    QPointF panRemainder;

    void notify();
    void buildScene();
    void place(int index, qreal x, qreal centerY);
    void placeChildren(int index, bool left);
    qreal groupHeight(int index, bool left) const;
    void zoomAt(qreal value, const QPoint& anchor);
    void updateRange();
    void pan(const QPointF& offset);
    void select(int index, bool reveal);
    void moveHorizontal(bool left);
    void moveVertical(int direction);
    int hit(const QPoint& pos) const;
};
} // namespace mapamora
