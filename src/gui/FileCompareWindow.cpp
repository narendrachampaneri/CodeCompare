// CodeCompare - shared single-file compare window builder.
#include "FileCompareWindow.h"
#include "DiffView.h"
#include "MergeWindow.h"
#include "Theme.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QFileInfo>
#include <QMenu>
#include <QMenuBar>
#include <QStatusBar>
#include <QStyle>
#include <QToolBar>

QMainWindow* createFileCompareWindow(const QString& leftPath, const QString& rightPath,
                                     const cc::CompareOptions& opts,
                                     QWidget* parent) {
    const QString name = QFileInfo(leftPath).fileName();
    auto* win = new QMainWindow(parent);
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
    QObject::connect(qApp, &QApplication::paletteChanged, win, [tg]() {
        int cur = static_cast<int>(Theme::mode());
        for (QAction* a : tg->actions()) {
            if (a->data().toInt() == cur && !a->isChecked())
                a->setChecked(true);
        }
    });

    QObject::connect(dv, &DiffView::navigationChanged, win, [dv, prevAct, nextAct] {
        prevAct->setEnabled(dv->hasPrevChange());
        nextAct->setEnabled(dv->hasNextChange());
    });

    // Status bar for diff summary
    win->statusBar()->showMessage(QObject::tr("Ready"));
    QObject::connect(dv, &DiffView::statusChanged, win->statusBar(), &QStatusBar::showMessage);

    dv->showFiles(leftPath, rightPath, name, opts);
    return win;
}
