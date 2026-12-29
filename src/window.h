#pragma once
#include "mapview.h"
#include <QMainWindow>

class QLabel;
class QStackedWidget;
class QToolButton;

namespace mapamora {
class Window final : public QMainWindow {
public:
    Window();
    bool openFile(const QString& path, bool report = true);
    MapView* mapView() const { return view; }
protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;
    bool eventFilter(QObject*,QEvent*) override;

private:
    MapView* view;
    QStackedWidget* stack;
    QLabel* filename;
    QLabel* details;
    QLabel* info;
    QToolButton* scale;
    QToolButton* fit;
    QList<QAction*> mapActions;
    QString currentPath;

    void chooseFile();
    void refresh();
    void toggleFullscreen();
};
} // namespace mapamora
