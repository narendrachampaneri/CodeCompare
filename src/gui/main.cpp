// CodeCompare - application entry point.
//   CodeCompare.exe                      open empty window
//   CodeCompare.exe <left> <right>       compare two folders or files immediately
//   CodeCompare.exe <folder>             open with <folder> as the left side

#include "DiffView.h"
#include "MainWindow.h"
#include "MergeWindow.h"
#include "Theme.h"
#include "Types.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>

namespace {

QMainWindow* createFileCompareWindow(const QString& leftPath, const QString& rightPath) {
    const QString name = QFileInfo(leftPath).fileName();
    auto* win = new QMainWindow;
    win->setAttribute(Qt::WA_DeleteOnClose);
    win->setWindowTitle(QObject::tr("CodeCompare - %1").arg(name));
    win->resize(1100, 700);

    auto* dv = new DiffView(win);
    win->setCentralWidget(dv);

    auto* tb = win->addToolBar(QObject::tr("Navigation"));
    tb->setMovable(false);
    tb->setIconSize(QSize(16, 16));

    QStyle* st = win->style();
    auto* prevAct = tb->addAction(st->standardIcon(QStyle::SP_ArrowUp), QObject::tr("Previous change"));
    prevAct->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F7));
    QObject::connect(prevAct, &QAction::triggered, dv, &DiffView::prevChange);

    auto* nextAct = tb->addAction(st->standardIcon(QStyle::SP_ArrowDown), QObject::tr("Next change"));
    nextAct->setShortcut(QKeySequence(Qt::Key_F7));
    QObject::connect(nextAct, &QAction::triggered, dv, &DiffView::nextChange);

    tb->addSeparator();

    auto* mergeAct = tb->addAction(QObject::tr("Open in Merge View"));
    mergeAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M));
    cc::CompareOptions opts;
    QObject::connect(mergeAct, &QAction::triggered, win, [leftPath, rightPath, opts, win] {
        auto* mw = new MergeWindow(leftPath, rightPath, opts, win);
        mw->show();
    });

    // View menu for theme
    auto* viewMenu = win->menuBar()->addMenu(QObject::tr("&View"));
    auto* tg = new QActionGroup(win);
    tg->setExclusive(true);
    const QStringList themeNames = {QObject::tr("System theme"), QObject::tr("Light"), QObject::tr("Dark")};
    for (int i = 0; i < themeNames.size(); ++i) {
        QAction* a = tg->addAction(themeNames[i]);
        a->setCheckable(true);
        a->setData(i);
        if (i == static_cast<int>(Theme::mode())) a->setChecked(true);
    }
    viewMenu->addActions(tg->actions());
    QObject::connect(tg, &QActionGroup::triggered, win, [](QAction* a) {
        Theme::setMode(static_cast<ThemeMode>(a->data().toInt()));
        Theme::saveSettings();
    });

    QObject::connect(dv, &DiffView::navigationChanged, win, [dv, prevAct, nextAct] {
        prevAct->setEnabled(dv->hasPrevChange());
        nextAct->setEnabled(dv->hasNextChange());
    });

    dv->showFiles(leftPath, rightPath, name, opts);
    return win;
}

} // namespace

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
        auto* win = createFileCompareWindow(lp, rp);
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
