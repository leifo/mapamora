#pragma once
#include "mapview.h"
#include <QMainWindow>
class QLabel;
class QStackedWidget;
class QToolButton;
class QLineEdit;
class QTabBar;
class QSettings;

namespace mapamora {
class Window final : public QMainWindow {
public:
    Window();
    bool openFile(const QString& path, bool report = true);
    MapView* mapView() const { return view; }
protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;
    void closeEvent(QCloseEvent*) override;
    bool eventFilter(QObject*,QEvent*) override;
private:
    MapView* view=nullptr;
    QTabBar* tabs;
    QMenu* editMenu;
    int untitled=0;
    QSettings* settings;
    bool fitOnOpen=true,wheelScroll=false,confirmLeaf=false,rememberWindow=false;
    void preferences();
    MapView* makeView();
    void addMap(Document d,const QString& path);
    int tabFor(const QString& path) const;
    void selectTab(int index);
    void closeTab(int index);
    QStackedWidget* stack;
    QLabel *filename,*details,*info,*state;
    QToolButton* scale;
    QList<QAction*> mapActions;
    QAction *cutAction,*undoAction,*redoAction,*eraseAction,*followAction;
    QString currentPath;

    QAction *boldAction,*italicAction;
    QToolButton* formatButton;
    QMenu* iconMenu;
    QWidget* findBar;
    QLineEdit* search;
    QLabel* hits;
    void showSearch();
    void findText(int direction);
    void internalLink();
    void chooseFile();
    void newMap();
    bool save(bool as=false);
    bool mayLeave();
    void edit(const QString& typed={},bool create=false,Placement where=Placement::Child);
    void eraseNode();
    void link();
    void follow();
    void arrow();
    void fillArrows(QMenu* menu);
    void refresh();
    void toggleFullscreen();
};
} // namespace mapamora
