#include "MergePane.h"
#include "Theme.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>

MergePane::MergePane(QWidget* parent) : DiffPane(parent) {
    gutter_->installEventFilter(this);
}

void MergePane::setMergeMode(bool enabled) {
    mergeMode_ = enabled;
    viewport()->update();
    gutter_->update();
}

void MergePane::setHunkRanges(const QVector<QPair<int, int>>& ranges, const QVector<bool>& resolved) {
    hunkRanges_ = ranges;
    resolved_ = resolved;
    viewport()->update();
    gutter_->update();
}

int MergePane::hunkAtRow(int row) const {
    for (int i = 0; i < hunkRanges_.size(); ++i) {
        if (row >= hunkRanges_[i].first && row <= hunkRanges_[i].second)
            return i;
    }
    return -1;
}

QRect MergePane::arrowRect(int blockTop, int blockHeight) const {
    const int sz = qMin(16, blockHeight);
    const int y = blockTop + (blockHeight - sz) / 2;
    if (isLeftSide_)
        return QRect(gutter_->width() - sz - 2, y, sz, sz);
    else
        return QRect(2, y, sz, sz);
}

void MergePane::paintGutter(QPaintEvent* e) {
    DiffPane::paintGutter(e);

    if (!mergeMode_) return;

    const Theme& th = Theme::current();
    QPainter p(gutter_);

    QTextBlock block = firstVisibleBlock();
    const QPointF offset = contentOffset();
    while (block.isValid()) {
        const QRectF r = blockBoundingGeometry(block).translated(offset);
        if (r.top() > e->rect().bottom()) break;
        const int row = block.blockNumber();
        const int hunk = hunkAtRow(row);
        if (hunk >= 0 && row == hunkRanges_[hunk].first &&
            hunk < resolved_.size() && !resolved_[hunk]) {
            const QRect ar = arrowRect(static_cast<int>(r.top()), static_cast<int>(r.height()));
            p.setPen(Qt::NoPen);
            p.setBrush(th.currentBlockMarker);
            QPolygon arrow;
            if (isLeftSide_) {
                arrow << QPoint(ar.left(), ar.top())
                       << QPoint(ar.right(), ar.center().y())
                       << QPoint(ar.left(), ar.bottom());
            } else {
                arrow << QPoint(ar.right(), ar.top())
                       << QPoint(ar.left(), ar.center().y())
                       << QPoint(ar.right(), ar.bottom());
            }
            p.drawPolygon(arrow);
        }
        block = block.next();
    }
}

bool MergePane::eventFilter(QObject* obj, QEvent* ev) {
    if (obj == gutter_ && mergeMode_ && ev->type() == QEvent::MouseButtonPress) {
        auto* me = static_cast<QMouseEvent*>(ev);
        if (me->button() == Qt::LeftButton) {
            const QPoint pos = me->pos();
            const QPointF offset = contentOffset();
            QTextBlock block = firstVisibleBlock();
            while (block.isValid()) {
                const QRectF r = blockBoundingGeometry(block).translated(offset);
                if (r.top() > pos.y()) break;
                if (r.bottom() >= pos.y()) {
                    const int row = block.blockNumber();
                    const int hunk = hunkAtRow(row);
                    if (hunk >= 0 && row == hunkRanges_[hunk].first &&
                        hunk < resolved_.size() && !resolved_[hunk]) {
                        const QRect ar = arrowRect(static_cast<int>(r.top()), static_cast<int>(r.height()));
                        if (ar.contains(pos)) {
                            emit hunkAction(hunk, !isLeftSide_);
                            return true;
                        }
                    }
                    break;
                }
                block = block.next();
            }
        }
    }
    return DiffPane::eventFilter(obj, ev);
}
