#include "window.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>

int main(int argc, char** argv) {
    QApplication app(argc,argv);
    app.setApplicationName("Mapamora");
    app.setApplicationVersion(MAPAMORA_VERSION);
    QCommandLineParser args;
    args.setApplicationDescription("Schreibgeschützter FreeMind-1.0.1-Viewer");
    args.addHelpOption();
    args.addVersionOption();
    args.addPositionalArgument("map", "Eine lokale .mm-Datei", "[map.mm]");
    args.process(app);
    mapamora::Window window;
    window.show();
    const auto files = args.positionalArguments();
    if (!files.isEmpty())
        QTimer::singleShot(0,&window,[&window,path=files.first()] { window.openFile(path); });
    return app.exec();
}
