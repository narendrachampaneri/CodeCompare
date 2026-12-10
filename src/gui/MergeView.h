#pragma once

#include "Types.h"
#include "MergeModel.h"

#include <QTextEdit>
#include <QWidget>
#include <memory>

class FindBar;
class MergePane;
class OverviewBar;
class QLabel;

class MergeView : public QWidget {
    Q_OBJECT
public:
    explicit MergeView(QWidget* parent = nullptr);
    ~MergeView() override;

    void loadFiles(const QString& leftPath, const QString& rightPath,
                   const cc::CompareOptions& opts);
    void clear();

    cc::MergeModel* model() { return model_.get(); }
    bool save();
    bool saveAs(const QString& path);

    int changeCount() const;
    int currentChange() const { return current_; }
    bool hasNextChange() const;
    bool hasPrevChange() const;

    void applyLeftCurrent();
    void applyRightCurrent();

public slots:
    void nextChange();
    void prevChange();
    void undo();
    void redo();

signals:
    void dirtyChanged(bool dirty);
    void statusChanged(const QString& text);
    void navigationChanged();

protected:
    void changeEvent(QEvent* e) override;

private:
    void onHunkAction(int hunkIndex, bool useLeft);
    void refresh();
    void render();
    void goToChange(int index, bool center);
    void setHeaders();
    void updateOverviewViewport();
    void emitStatus();

    QLabel* leftHeader_;
    QLabel* rightHeader_;
    QLabel* banner_;
    MergePane* left_;
    MergePane* right_;
    OverviewBar* overview_;
    FindBar* findBar_;

    std::unique_ptr<cc::MergeModel> model_;
    QString leftPath_, rightPath_, displayName_;
    cc::CompareOptions options_;
    int current_ = -1;
    bool wasDirty_ = false;

    void performSearch(const QString& text, bool forward, bool caseSensitive);
    void clearSearchHighlights();
    struct SearchState {
        QList<QTextEdit::ExtraSelection> leftSelections;
        QList<QTextEdit::ExtraSelection> rightSelections;
        QString lastText;
        int currentMatch = -1;
        int totalMatches = 0;
    } search_;
};
