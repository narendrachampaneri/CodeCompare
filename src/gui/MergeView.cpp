#include "MergeView.h"

#include "Diff.h"
#include "DiffHighlighter.h"
#include "FindBar.h"
#include "MergePane.h"
#include "OverviewBar.h"
#include "PathUtil.h"
#include "SyntaxRules.h"
#include "Theme.h"

#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextDocumentLayout>
#include <QScrollBar>
#include <QShortcut>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>

namespace {

QString sideInfo(const cc::TextFile& tf, bool present) {
    if (!present) return QObject::tr("(does not exist)");
    if (!tf.ok) return QObject::tr("(cannot read)");
    QStringList parts;
    if (tf.binary) {
        parts << QObject::tr("Binary");
    } else if (tf.tooLarge) {
        parts << QObject::tr("Too large");
    } else {
        if (!tf.encoding.empty()) parts << qUtf8(tf.encoding);
        if (!tf.eolStyle.empty() && tf.eolStyle != "None") parts << qUtf8(tf.eolStyle);
        parts << QObject::tr("%n line(s)", "", static_cast<int>(tf.lines.size()));
    }
    parts << humanSize(tf.size);
    return parts.join(QStringLiteral("  ·  "));
}

QString eolMarker(cc::Eol e) {
    switch (e) {
    case cc::Eol::CRLF: return QStringLiteral("  ↵CRLF");
    case cc::Eol::LF: return QStringLiteral("  ↵LF");
    case cc::Eol::CR: return QStringLiteral("  ↵CR");
    case cc::Eol::None: return QStringLiteral("  (no newline at end)");
    }
    return {};
}

} // namespace

MergeView::MergeView(QWidget* parent) : QWidget(parent) {
    leftHeader_ = new QLabel(this);
    rightHeader_ = new QLabel(this);
    for (QLabel* l : {leftHeader_, rightHeader_}) {
        l->setTextFormat(Qt::RichText);
        l->setTextInteractionFlags(Qt::TextSelectableByMouse);
        l->setContentsMargins(8, 4, 8, 4);
        l->setMinimumWidth(50);
        l->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }
    banner_ = new QLabel(this);
    banner_->setWordWrap(true);
    banner_->setContentsMargins(10, 6, 10, 6);
    banner_->setAutoFillBackground(true);
    banner_->hide();

    left_ = new MergePane(this);
    right_ = new MergePane(this);
    overview_ = new OverviewBar(this);

    left_->setLeftSide(true);
    right_->setLeftSide(false);
    left_->setMergeMode(true);
    right_->setMergeMode(true);

    left_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    left_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    right_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    right_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

    auto* headers = new QGridLayout;
    headers->setContentsMargins(0, 0, 0, 0);
    headers->setSpacing(0);
    headers->addWidget(leftHeader_, 0, 0);
    headers->addItem(new QSpacerItem(overview_->sizeHint().width(), 1, QSizePolicy::Fixed), 0, 1);
    headers->addWidget(rightHeader_, 0, 2);
    headers->setColumnStretch(0, 1);
    headers->setColumnStretch(2, 1);

    auto* panes = new QHBoxLayout;
    panes->setContentsMargins(0, 0, 0, 0);
    panes->setSpacing(0);
    panes->addWidget(left_, 1);
    panes->addWidget(overview_);
    panes->addWidget(right_, 1);

    findBar_ = new FindBar(this);
    connect(findBar_, &FindBar::findRequested, this, &MergeView::performSearch);
    connect(findBar_, &FindBar::closed, this, &MergeView::clearSearchHighlights);

    auto* findShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_F), this);
    connect(findShortcut, &QShortcut::activated, findBar_, &FindBar::activate);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    lay->addWidget(findBar_);
    lay->addLayout(headers);
    lay->addWidget(banner_);
    lay->addLayout(panes, 1);

    // Synchronized scrolling
    connect(left_->verticalScrollBar(), &QScrollBar::valueChanged, right_->verticalScrollBar(), &QScrollBar::setValue);
    connect(right_->verticalScrollBar(), &QScrollBar::valueChanged, left_->verticalScrollBar(), &QScrollBar::setValue);
    connect(left_->horizontalScrollBar(), &QScrollBar::valueChanged, right_->horizontalScrollBar(), &QScrollBar::setValue);
    connect(right_->horizontalScrollBar(), &QScrollBar::valueChanged, left_->horizontalScrollBar(), &QScrollBar::setValue);
    connect(right_->verticalScrollBar(), &QScrollBar::valueChanged, this, &MergeView::updateOverviewViewport);
    connect(right_->verticalScrollBar(), &QScrollBar::rangeChanged, this, &MergeView::updateOverviewViewport);
    connect(overview_, &OverviewBar::rowRequested, this, [this](int row) {
        QScrollBar* sb = right_->verticalScrollBar();
        sb->setValue(qMax(0, row - sb->pageStep() / 2));
    });

    // Merge actions from gutter arrows
    connect(left_, &MergePane::hunkAction, this, &MergeView::onHunkAction);
    connect(right_, &MergePane::hunkAction, this, &MergeView::onHunkAction);

    clear();
}

MergeView::~MergeView() = default;

void MergeView::changeEvent(QEvent* e) {
    QWidget::changeEvent(e);
    if (e->type() == QEvent::PaletteChange && model_) {
        Theme::refresh();
        render();
    }
}

void MergeView::clear() {
    model_.reset();
    current_ = -1;
    leftHeader_->clear();
    rightHeader_->clear();
    banner_->hide();
    left_->setDiffDocument(new QTextDocument, 1);
    right_->setDiffDocument(new QTextDocument, 1);
    overview_->setRows({});
    emit navigationChanged();
}

void MergeView::loadFiles(const QString& leftPath, const QString& rightPath,
                          const cc::CompareOptions& opts) {
    leftPath_ = leftPath;
    rightPath_ = rightPath;
    options_ = opts;

    const QString name = QFileInfo(rightPath).fileName();
    displayName_ = name;

    const auto lp = leftPath.isEmpty() ? std::filesystem::path() : toFsPath(leftPath);
    const auto rp = rightPath.isEmpty() ? std::filesystem::path() : toFsPath(rightPath);
    cc::FileDiffResult result = cc::diffFiles(lp, rp, opts);

    if (result.left.binary || result.right.binary) {
        clear();
        banner_->setText(tr("Binary files cannot be merged."));
        QPalette pal = banner_->palette();
        pal.setColor(QPalette::Window, palette().color(QPalette::AlternateBase));
        banner_->setPalette(pal);
        banner_->show();
        setHeaders();
        emit statusChanged(tr("Binary file — merge not available"));
        return;
    }

    model_ = std::make_unique<cc::MergeModel>(std::move(result), opts);
    wasDirty_ = false;
    render();
    if (!model_->currentDiff().hunkStarts.empty())
        goToChange(0, false);
    emitStatus();
    emit navigationChanged();
}

void MergeView::onHunkAction(int hunkIndex, bool useLeft) {
    if (!model_) return;
    if (useLeft)
        model_->applyLeft(hunkIndex);
    else
        model_->applyRight(hunkIndex);
    refresh();
}

void MergeView::refresh() {
    render();
    // Check if dirty state changed
    if (model_ && model_->isDirty() != wasDirty_) {
        wasDirty_ = model_->isDirty();
        emit dirtyChanged(wasDirty_);
    }
    emitStatus();
    emit navigationChanged();
}

void MergeView::setHeaders() {
    auto header = [this](const QString& side, const QString& path, const QString& info) {
        const QString name = path.isEmpty() ? tr("(not present)") : displayName_;
        return QStringLiteral("<span style='color:gray'>%1</span>&nbsp; <b>%2</b><br>"
                              "<span style='color:gray'>%3</span>")
            .arg(side.toHtmlEscaped(), name.toHtmlEscaped(), info.toHtmlEscaped());
    };
    const cc::FileDiffResult* r = model_ ? &model_->currentDiff() : nullptr;
    leftHeader_->setText(header(tr("LEFT (read-only)"), leftPath_,
                                r ? sideInfo(r->left, !leftPath_.isEmpty()) : QString()));
    rightHeader_->setText(header(tr("RIGHT (merge target)"), rightPath_,
                                 r ? sideInfo(model_->currentRight(), !rightPath_.isEmpty()) : QString()));
    leftHeader_->setToolTip(QDir::toNativeSeparators(leftPath_));
    rightHeader_->setToolTip(QDir::toNativeSeparators(rightPath_));
}

void MergeView::render() {
    if (!model_) return;
    const cc::FileDiffResult& r = model_->currentDiff();
    const Theme& th = Theme::current();

    setHeaders();
    banner_->hide();

    if (r.hunkStarts.empty()) {
        QPalette pal = banner_->palette();
        pal.setColor(QPalette::Window, palette().color(QPalette::AlternateBase));
        banner_->setPalette(pal);
        if (model_->isDirty())
            banner_->setText(tr("All changes merged. Save to write the result."));
        else
            banner_->setText(tr("Files are identical."));
        banner_->show();
    }

    // Build documents
    auto* ldoc = new QTextDocument;
    auto* rdoc = new QTextDocument;
    ldoc->setUndoRedoEnabled(false);
    rdoc->setUndoRedoEnabled(false);
    ldoc->setDocumentLayout(new QPlainTextDocumentLayout(ldoc));
    rdoc->setDocumentLayout(new QPlainTextDocumentLayout(rdoc));
    QTextCursor lc(ldoc), rc(rdoc);
    lc.beginEditBlock();
    rc.beginEditBlock();

    QTextCharFormat plain;
    QTextCharFormat delInline, insInline, chgInline, eolFmt;
    delInline.setBackground(th.deletedInline);
    insInline.setBackground(th.insertedInline);
    chgInline.setBackground(th.changedInline);
    eolFmt.setForeground(th.gutterText);
    eolFmt.setFontItalic(true);

    QVector<quint8> overviewKinds;
    overviewKinds.reserve(static_cast<int>(r.rows.size()));

    auto emitLine = [&](QTextCursor& c, const cc::TextLine* line, const std::vector<cc::Span>* spans,
                        const QTextCharFormat& inlineFmt, bool showEol) {
        if (!line) return;
        if (!spans || spans->empty()) {
            c.insertText(qUtf8(line->text), plain);
        } else {
            int pos = 0;
            const std::string& s = line->text;
            for (const cc::Span& sp : *spans) {
                if (sp.begin > pos) c.insertText(qUtf8(s.substr(static_cast<std::size_t>(pos), static_cast<std::size_t>(sp.begin - pos))), plain);
                c.insertText(qUtf8(s.substr(static_cast<std::size_t>(sp.begin), static_cast<std::size_t>(sp.end - sp.begin))), inlineFmt);
                pos = sp.end;
            }
            if (pos < static_cast<int>(s.size())) c.insertText(qUtf8(s.substr(static_cast<std::size_t>(pos))), plain);
        }
        if (showEol) c.insertText(eolMarker(line->eol), eolFmt);
    };

    // Use the model's current right for the right side
    const cc::TextFile& rightFile = model_->currentRight();

    bool first = true;
    for (const cc::DiffRow& row : r.rows) {
        if (!first) {
            lc.insertBlock();
            rc.insertBlock();
        }
        first = false;
        const cc::TextLine* ll = row.left >= 0 ? &r.left.lines[static_cast<std::size_t>(row.left)] : nullptr;
        const cc::TextLine* rl = row.right >= 0 ? &rightFile.lines[static_cast<std::size_t>(row.right)] : nullptr;

        PaneRow lk = PaneRow::Equal, rk = PaneRow::Equal;
        bool showEol = false;
        switch (row.kind) {
        case cc::RowKind::Equal: break;
        case cc::RowKind::Changed:
            lk = rk = PaneRow::Changed;
            showEol = row.leftSpans.empty() && row.rightSpans.empty() && ll && rl && ll->text == rl->text;
            break;
        case cc::RowKind::Deleted: lk = PaneRow::Deleted; rk = PaneRow::Filler; break;
        case cc::RowKind::Inserted: lk = PaneRow::Filler; rk = PaneRow::Inserted; break;
        }
        const bool changed = row.kind == cc::RowKind::Changed;
        emitLine(lc, ll, changed ? &row.leftSpans : nullptr, changed ? chgInline : delInline, showEol);
        emitLine(rc, rl, changed ? &row.rightSpans : nullptr, changed ? chgInline : insInline, showEol);
        lc.block().setUserState(DiffPane::encodeState(lk, row.left + 1));
        rc.block().setUserState(DiffPane::encodeState(rk, row.right + 1));
        overviewKinds.push_back(static_cast<quint8>(row.kind == cc::RowKind::Equal    ? PaneRow::Equal
                                                    : row.kind == cc::RowKind::Changed ? PaneRow::Changed
                                                    : row.kind == cc::RowKind::Deleted ? PaneRow::Deleted
                                                                                       : PaneRow::Inserted));
    }
    if (first) {
        lc.block().setUserState(DiffPane::encodeState(PaneRow::Equal, 0));
        rc.block().setUserState(DiffPane::encodeState(PaneRow::Equal, 0));
    }
    lc.endEditBlock();
    rc.endEditBlock();

    // Attach syntax highlighters
    {
        const QString ext = QFileInfo(displayName_).suffix();
        if (!ext.isEmpty()) {
            const cc::SyntaxRules rules = cc::syntaxRulesForExtension(
                QStringLiteral(".%1").arg(ext.toLower()).toStdString());
            if (!rules.rules.empty()) {
                new DiffHighlighter(rules, ldoc);
                new DiffHighlighter(rules, rdoc);
            }
        }
    }

    left_->setDiffDocument(ldoc, static_cast<int>(r.left.lines.size()));
    right_->setDiffDocument(rdoc, static_cast<int>(rightFile.lines.size()));
    overview_->setRows(std::move(overviewKinds));
    updateOverviewViewport();

    // Update hunk ranges for merge arrows
    QVector<QPair<int, int>> ranges;
    QVector<bool> resolved;
    for (int i = 0; i < static_cast<int>(r.hunkStarts.size()); ++i) {
        const int start = r.hunkStarts[static_cast<std::size_t>(i)];
        int end = start;
        const int nRows = static_cast<int>(r.rows.size());
        while (end + 1 < nRows && r.rows[static_cast<std::size_t>(end + 1)].kind != cc::RowKind::Equal)
            ++end;
        ranges.append({start, end});
        resolved.append(model_->isResolved(i));
    }
    left_->setHunkRanges(ranges, resolved);
    right_->setHunkRanges(ranges, resolved);
}

bool MergeView::save() {
    if (!model_ || rightPath_.isEmpty()) return false;
    if (model_->writeRight(toFsPath(rightPath_))) {
        wasDirty_ = false;
        emit dirtyChanged(false);
        return true;
    }
    return false;
}

bool MergeView::saveAs(const QString& path) {
    if (!model_ || path.isEmpty()) return false;
    if (model_->writeRight(toFsPath(path))) {
        wasDirty_ = false;
        emit dirtyChanged(false);
        return true;
    }
    return false;
}

int MergeView::changeCount() const {
    return model_ ? static_cast<int>(model_->currentDiff().hunkStarts.size()) : 0;
}

bool MergeView::hasNextChange() const { return changeCount() > 0 && current_ < changeCount() - 1; }
bool MergeView::hasPrevChange() const { return changeCount() > 0 && current_ > 0; }

void MergeView::nextChange() {
    if (hasNextChange()) goToChange(current_ + 1, true);
}

void MergeView::prevChange() {
    if (hasPrevChange()) goToChange(current_ - 1, true);
}

void MergeView::applyLeftCurrent() {
    if (!model_ || current_ < 0 || current_ >= changeCount()) return;
    model_->applyLeft(current_);
    refresh();
}

void MergeView::applyRightCurrent() {
    if (!model_ || current_ < 0 || current_ >= changeCount()) return;
    model_->applyRight(current_);
    refresh();
}

void MergeView::undo() {
    if (!model_ || !model_->canUndo()) return;
    model_->undo();
    refresh();
}

void MergeView::redo() {
    if (!model_ || !model_->canRedo()) return;
    model_->redo();
    refresh();
}

void MergeView::goToChange(int index, bool center) {
    if (!model_ || index < 0 || index >= changeCount()) return;
    current_ = index;
    const cc::FileDiffResult& r = model_->currentDiff();
    const int start = r.hunkStarts[static_cast<std::size_t>(index)];
    int end = start;
    const int nRows = static_cast<int>(r.rows.size());
    while (end + 1 < nRows && r.rows[static_cast<std::size_t>(end + 1)].kind != cc::RowKind::Equal)
        ++end;
    left_->setCurrentBlock(start, end);
    right_->setCurrentBlock(start, end);
    QScrollBar* sb = right_->verticalScrollBar();
    const int page = sb->pageStep();
    if (center || start < sb->value() || end >= sb->value() + page) {
        sb->setValue(qMax(0, start - page / 3));
    }
    emitStatus();
    emit navigationChanged();
}

void MergeView::updateOverviewViewport() {
    QScrollBar* sb = right_->verticalScrollBar();
    overview_->setViewport(sb->value(), sb->pageStep());
}

void MergeView::emitStatus() {
    if (!model_) {
        emit statusChanged(QString());
        return;
    }
    const cc::FileDiffResult& r = model_->currentDiff();
    QString s;
    if (r.hunkStarts.empty()) {
        s = model_->isDirty() ? tr("All changes merged") : tr("Files are identical");
    } else {
        s = tr("%1 change(s) remaining  ·  %2 resolved")
                .arg(model_->unresolvedCount())
                .arg(static_cast<int>(r.hunkStarts.size()) - model_->unresolvedCount());
        if (current_ >= 0)
            s += tr("  ·  block %1 of %2").arg(current_ + 1).arg(r.hunkStarts.size());
    }
    if (model_->isDirty()) s += tr("  ·  modified");
    emit statusChanged(s);
}

void MergeView::clearSearchHighlights() {
    left_->setExtraSelections({});
    right_->setExtraSelections({});
    search_ = {};
    findBar_->setMatchCount(0, 0);
}

void MergeView::performSearch(const QString& text, bool forward, bool caseSensitive) {
    if (text.isEmpty()) {
        clearSearchHighlights();
        return;
    }

    const QTextDocument::FindFlags flags = caseSensitive ? QTextDocument::FindCaseSensitively
                                                        : QTextDocument::FindFlags();
    const QColor highlightBg(0xFF, 0xE0, 0x82);
    const QColor currentBg(0xFF, 0xA5, 0x00);

    struct Match {
        bool isRight;
        int position;
    };
    QList<Match> allMatches;
    QList<QTextEdit::ExtraSelection> leftSels, rightSels;

    auto collectMatches = [&](MergePane* pane, bool isRight, QList<QTextEdit::ExtraSelection>& sels) {
        QTextDocument* doc = pane->document();
        QTextCursor cursor(doc);
        while (true) {
            cursor = doc->find(text, cursor, flags);
            if (cursor.isNull()) break;
            QTextEdit::ExtraSelection sel;
            sel.cursor = cursor;
            sel.format.setBackground(highlightBg);
            sels.append(sel);
            allMatches.append({isRight, static_cast<int>(sels.size() - 1)});
        }
    };

    collectMatches(left_, false, leftSels);
    collectMatches(right_, true, rightSels);

    const int total = allMatches.size();
    if (total == 0) {
        clearSearchHighlights();
        findBar_->setMatchCount(0, 0);
        return;
    }

    int idx = search_.currentMatch;
    if (forward)
        idx = (idx + 1) % total;
    else
        idx = (idx - 1 + total) % total;

    if (leftSels.size() + rightSels.size() != search_.leftSelections.size() + search_.rightSelections.size())
        idx = 0;

    search_.currentMatch = idx;
    search_.totalMatches = total;

    const Match& cur = allMatches[idx];
    if (cur.isRight)
        rightSels[cur.position].format.setBackground(currentBg);
    else
        leftSels[cur.position].format.setBackground(currentBg);

    search_.leftSelections = leftSels;
    search_.rightSelections = rightSels;
    left_->setExtraSelections(leftSels);
    right_->setExtraSelections(rightSels);

    MergePane* targetPane = cur.isRight ? right_ : left_;
    const QTextEdit::ExtraSelection& curSel = cur.isRight ? rightSels[cur.position] : leftSels[cur.position];
    targetPane->setTextCursor(curSel.cursor);
    targetPane->ensureCursorVisible();

    findBar_->setMatchCount(idx + 1, total);
}
