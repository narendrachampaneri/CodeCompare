#pragma once

#include "DiffPane.h"

#include <QVector>
#include <QPair>

class MergePane : public DiffPane {
    Q_OBJECT
public:
    explicit MergePane(QWidget* parent = nullptr);

    void setMergeMode(bool enabled);
    bool mergeMode() const { return mergeMode_; }

    void setHunkRanges(const QVector<QPair<int, int>>& ranges, const QVector<bool>& resolved);

signals:
    void hunkAction(int hunkIndex, bool useLeft);

protected:
    void paintGutter(QPaintEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;

private:
    int hunkAtRow(int row) const;
    QRect arrowRect(int blockTop, int blockHeight) const;

    bool mergeMode_ = false;
    bool isLeftSide_ = false;
    QVector<QPair<int, int>> hunkRanges_;
    QVector<bool> resolved_;

    friend class MergeView;
    void setLeftSide(bool left) { isLeftSide_ = left; }
};
