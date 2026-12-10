#include "MergeWindow.h"
#include "MergeModel.h"
#include "MergeView.h"

#include "Theme.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QFileDialog>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QToolBar>

MergeWindow::MergeWindow(const QString& leftPath, const QString& rightPath,
                         const cc::CompareOptions& opts, QWidget* parent)
    : QMainWindow(parent), leftPath_(leftPath), rightPath_(rightPath)
{
    setAttribute(Qt::WA_DeleteOnClose);
    resize(1100, 700);

    view_ = new MergeView(this);
    setCentralWidget(view_);

    // View menu with theme toggle
    auto* viewMenu = menuBar()->addMenu(tr("&View"));
    auto* tg = new QActionGroup(this);
    tg->setExclusive(true);
    const QStringList themeNames = {tr("System theme"), tr("Light"), tr("Dark")};
    for (int i = 0; i < themeNames.size(); ++i) {
        QAction* a = tg->addAction(themeNames[i]);
        a->setCheckable(true);
        a->setData(i);
        if (i == static_cast<int>(Theme::mode())) a->setChecked(true);
    }
    viewMenu->addActions(tg->actions());
    connect(tg, &QActionGroup::triggered, this, [](QAction* a) {
        Theme::setMode(static_cast<ThemeMode>(a->data().toInt()));
        Theme::saveSettings();
    });
    connect(qApp, &QApplication::paletteChanged, this, [tg]() {
        int cur = static_cast<int>(Theme::mode());
        for (QAction* a : tg->actions()) {
            if (a->data().toInt() == cur && !a->isChecked())
                a->setChecked(true);
        }
    });

    setupToolbar();

    connect(view_, &MergeView::dirtyChanged, this, &MergeWindow::onDirtyChanged);
    connect(view_, &MergeView::navigationChanged, this, &MergeWindow::onNavigationChanged);
    connect(view_, &MergeView::statusChanged, this, &MergeWindow::onStatusChanged);

    view_->loadFiles(leftPath, rightPath, opts);
    updateTitle();
}

void MergeWindow::setupToolbar() {
    auto* tb = addToolBar(tr("Merge"));
    tb->setMovable(false);
    tb->setIconSize(QSize(16, 16));

    saveAct_ = tb->addAction(tr("Save"));
    saveAct_->setShortcut(QKeySequence::Save);
    saveAct_->setToolTip(tr("Save merged file (Ctrl+S)"));
    connect(saveAct_, &QAction::triggered, this, &MergeWindow::save);

    saveAsAct_ = tb->addAction(tr("Save As..."));
    saveAsAct_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    saveAsAct_->setToolTip(tr("Save merged file to a new location"));
    connect(saveAsAct_, &QAction::triggered, this, &MergeWindow::saveAs);

    tb->addSeparator();

    undoAct_ = tb->addAction(tr("Undo"));
    undoAct_->setShortcut(QKeySequence::Undo);
    undoAct_->setToolTip(tr("Undo last merge action (Ctrl+Z)"));
    connect(undoAct_, &QAction::triggered, view_, &MergeView::undo);

    redoAct_ = tb->addAction(tr("Redo"));
    redoAct_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z));
    redoAct_->setToolTip(tr("Redo last undone action (Ctrl+Shift+Z)"));
    connect(redoAct_, &QAction::triggered, view_, &MergeView::redo);

    tb->addSeparator();

    prevAct_ = tb->addAction(tr("Prev"));
    prevAct_->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F7));
    prevAct_->setToolTip(tr("Previous change (Shift+F7)"));
    connect(prevAct_, &QAction::triggered, view_, &MergeView::prevChange);

    nextAct_ = tb->addAction(tr("Next"));
    nextAct_->setShortcut(QKeySequence(Qt::Key_F7));
    nextAct_->setToolTip(tr("Next change (F7)"));
    connect(nextAct_, &QAction::triggered, view_, &MergeView::nextChange);

    tb->addSeparator();

    useLeftAct_ = tb->addAction(tr("Use Left"));
    useLeftAct_->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Left));
    useLeftAct_->setToolTip(tr("Apply left side for current change (Alt+Left)"));
    connect(useLeftAct_, &QAction::triggered, view_, &MergeView::applyLeftCurrent);

    useRightAct_ = tb->addAction(tr("Use Right"));
    useRightAct_->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Right));
    useRightAct_->setToolTip(tr("Keep right side for current change (Alt+Right)"));
    connect(useRightAct_, &QAction::triggered, view_, &MergeView::applyRightCurrent);

    statusBar()->showMessage(tr("Ready"));
}

void MergeWindow::save() {
    if (!view_->model()) return;
    if (view_->save()) {
        statusBar()->showMessage(tr("Saved"), 3000);
        updateTitle();
    } else {
        QMessageBox::warning(this, tr("Save Failed"),
                             tr("Could not write to the file. Check permissions."));
    }
}

void MergeWindow::saveAs() {
    if (!view_->model()) return;
    const QString path = QFileDialog::getSaveFileName(this, tr("Save Merged File"), rightPath_);
    if (path.isEmpty()) return;
    if (view_->saveAs(path)) {
        rightPath_ = path;
        statusBar()->showMessage(tr("Saved as %1").arg(path), 3000);
        updateTitle();
    } else {
        QMessageBox::warning(this, tr("Save Failed"),
                             tr("Could not write to the file. Check permissions."));
    }
}

void MergeWindow::onDirtyChanged(bool /*dirty*/) {
    updateTitle();
}

void MergeWindow::onNavigationChanged() {
    if (!view_->model()) {
        undoAct_->setEnabled(false);
        redoAct_->setEnabled(false);
        prevAct_->setEnabled(false);
        nextAct_->setEnabled(false);
        useLeftAct_->setEnabled(false);
        useRightAct_->setEnabled(false);
        return;
    }
    undoAct_->setEnabled(view_->model()->canUndo());
    redoAct_->setEnabled(view_->model()->canRedo());
    prevAct_->setEnabled(view_->hasPrevChange());
    nextAct_->setEnabled(view_->hasNextChange());
    const bool hasChange = view_->changeCount() > 0 && view_->currentChange() >= 0;
    useLeftAct_->setEnabled(hasChange);
    useRightAct_->setEnabled(hasChange);
}

void MergeWindow::onStatusChanged(const QString& text) {
    statusBar()->showMessage(text);
}

void MergeWindow::updateTitle() {
    QString title = tr("Merge — %1").arg(rightPath_);
    if (view_->model() && view_->model()->isDirty())
        title += QStringLiteral(" *");
    setWindowTitle(title);
}

void MergeWindow::closeEvent(QCloseEvent* e) {
    if (view_->model() && view_->model()->isDirty()) {
        const int ret = QMessageBox::question(
            this, tr("Unsaved Changes"),
            tr("You have unsaved merge changes.\n\nDo you want to save before closing?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
            QMessageBox::Save);
        if (ret == QMessageBox::Save) {
            save();
            if (view_->model() && view_->model()->isDirty()) {
                e->ignore();
                return;
            }
        } else if (ret == QMessageBox::Cancel) {
            e->ignore();
            return;
        }
    }
    e->accept();
}
