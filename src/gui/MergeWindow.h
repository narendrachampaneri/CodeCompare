#pragma once

#include "Types.h"

#include <QMainWindow>

class MergeView;

class MergeWindow : public QMainWindow {
    Q_OBJECT
public:
    MergeWindow(const QString& leftPath, const QString& rightPath,
                const cc::CompareOptions& opts, QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* e) override;

private slots:
    void save();
    void saveAs();
    void onDirtyChanged(bool dirty);
    void onNavigationChanged();
    void onStatusChanged(const QString& text);

private:
    void setupToolbar();
    void updateTitle();

    MergeView* view_;
    QString leftPath_, rightPath_;

    QAction* saveAct_;
    QAction* saveAsAct_;
    QAction* undoAct_;
    QAction* redoAct_;
    QAction* prevAct_;
    QAction* nextAct_;
    QAction* useLeftAct_;
    QAction* useRightAct_;
};
