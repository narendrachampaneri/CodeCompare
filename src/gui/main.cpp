// CodeCompare - application entry point.
//   CodeCompare.exe                      open empty window
//   CodeCompare.exe <left> <right>       compare two folders or files immediately
//   CodeCompare.exe <folder>             open with <folder> as the left side

#include "FileCompareWindow.h"
#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QTimer>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CodeCompare"));
    QApplication::setOrganizationName(QStringLiteral("CodeCompare"));
    QApplication::setApplicationVersion(QStringLiteral(CC_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));
    Theme::loadSettings();
    Theme::setMode(Theme::mode());

    const QStringList args = QApplication::arguments();

    // Two files: single-file compare
    if (args.size() >= 3 && QFileInfo(args.at(1)).isFile() && QFileInfo(args.at(2)).isFile()) {
        const QString lp = QFileInfo(args.at(1)).absoluteFilePath();
        const QString rp = QFileInfo(args.at(2)).absoluteFilePath();
        auto* win = createFileCompareWindow(lp, rp, cc::CompareOptions{});
        win->show();
        return QApplication::exec();
    }

    // Two directories: folder compare
    MainWindow w;
    if (args.size() >= 3 && QFileInfo(args.at(1)).isDir() && QFileInfo(args.at(2)).isDir()) {
        w.setFolders(QDir(args.at(1)).absolutePath(), QDir(args.at(2)).absolutePath());
        QTimer::singleShot(0, &w, &MainWindow::startCompare);
    } else if (args.size() == 2 && QFileInfo(args.at(1)).isDir()) {
        w.setLeftFolder(QDir(args.at(1)).absolutePath());
    }
    w.show();
    return QApplication::exec();
}
