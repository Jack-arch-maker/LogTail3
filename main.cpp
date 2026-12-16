#include <QApplication>
#include "MainWindow.h"
#include "Theme.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("LogTail");
    QCoreApplication::setApplicationName("LogTail");
    Theme::apply(app);                 // fonts, palette and global style sheet

    MainWindow w;
    w.show();

    // Optional: LogTail <file-or-directory>
    const QStringList args = app.arguments();
    if (args.size() > 1) w.openPath(args.at(1));

    return app.exec();
}
