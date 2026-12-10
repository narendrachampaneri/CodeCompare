// CodeCompare - shared search logic for diff and merge views.
#pragma once

#include "FindBar.h"

#include <QColor>
#include <QList>
#include <QString>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>

struct SearchState {
    QList<QTextEdit::ExtraSelection> leftSelections;
    QList<QTextEdit::ExtraSelection> rightSelections;
    QString lastText;
    int currentMatch = -1;
    int totalMatches = 0;
};

inline void clearSearchHighlights(QTextEdit* left, QTextEdit* right,
                                   SearchState& state, FindBar* bar) {
    left->setExtraSelections({});
    right->setExtraSelections({});
    state = {};
    bar->setMatchCount(0, 0);
}

inline void performSearch(const QString& text, bool forward, bool caseSensitive,
                           QTextEdit* left, QTextEdit* right,
                           SearchState& state, FindBar* bar) {
    if (text.isEmpty()) {
        clearSearchHighlights(left, right, state, bar);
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

    auto collectMatches = [&](QTextEdit* pane, bool isRight, QList<QTextEdit::ExtraSelection>& sels) {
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

    collectMatches(left, false, leftSels);
    collectMatches(right, true, rightSels);

    const int total = allMatches.size();
    if (total == 0) {
        clearSearchHighlights(left, right, state, bar);
        bar->setMatchCount(0, 0);
        return;
    }

    int idx = state.currentMatch;
    if (text != state.lastText) {
        idx = 0;
        state.lastText = text;
    } else if (forward) {
        idx = (idx + 1) % total;
    } else {
        idx = (idx - 1 + total) % total;
    }

    state.currentMatch = idx;
    state.totalMatches = total;

    const Match& cur = allMatches[idx];
    if (cur.isRight)
        rightSels[cur.position].format.setBackground(currentBg);
    else
        leftSels[cur.position].format.setBackground(currentBg);

    state.leftSelections = leftSels;
    state.rightSelections = rightSels;
    left->setExtraSelections(leftSels);
    right->setExtraSelections(rightSels);

    QTextEdit* targetPane = cur.isRight ? right : left;
    const QTextEdit::ExtraSelection& curSel = cur.isRight ? rightSels[cur.position] : leftSels[cur.position];
    targetPane->setTextCursor(curSel.cursor);
    targetPane->ensureCursorVisible();

    bar->setMatchCount(idx + 1, total);
}
