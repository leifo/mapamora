#include "window.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>

int main(int argc, char** argv) {
    QApplication app(argc,argv);
    app.setApplicationName("Mapamora");
    app.setApplicationVersion(MAPAMORA_VERSION);
    QCommandLineParser args;
    args.setApplicationDescription("Editor für FreeMind-1.0.1-Maps");
    args.addHelpOption();
    args.addVersionOption();
    args.addPositionalArgument("map", "Lokale .mm-Dateien", "[map.mm ...]");
    args.process(app);
    mapamora::Window window;
    window.show();
    const auto files = args.positionalArguments();
    if (!files.isEmpty())
        QTimer::singleShot(0,&window,[&window,files] {
            for (const auto& path:files) window.openFile(path);
        });
    return app.exec();
}
