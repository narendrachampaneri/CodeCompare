#pragma once

#include "SyntaxRules.h"

#include <QSyntaxHighlighter>

class DiffHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit DiffHighlighter(const cc::SyntaxRules& rules, QTextDocument* parent);

protected:
    void highlightBlock(const QString& text) override;

private:
    cc::SyntaxRules rules_;
};
