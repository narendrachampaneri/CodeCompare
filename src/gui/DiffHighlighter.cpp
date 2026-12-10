#include "DiffHighlighter.h"

#include "DiffPane.h"
#include "Theme.h"

DiffHighlighter::DiffHighlighter(const cc::SyntaxRules& rules, QTextDocument* parent)
    : QSyntaxHighlighter(parent), rules_(rules) {}

void DiffHighlighter::highlightBlock(const QString& text) {
    const int state = currentBlock().userState();
    if (state < 0) return;
    const PaneRow kind = DiffPane::kindOf(state);
    if (kind == PaneRow::Filler) return;

    const std::string line = text.toStdString();
    const auto tokens = cc::tokenize(rules_, line);
    if (tokens.empty()) return;

    const Theme& th = Theme::current();
    for (const auto& tok : tokens) {
        QTextCharFormat fmt;
        switch (tok.first) {
        case cc::TokenType::Keyword:      fmt.setForeground(th.tokenKeyword); break;
        case cc::TokenType::Type:         fmt.setForeground(th.tokenType); break;
        case cc::TokenType::String:       fmt.setForeground(th.tokenString); break;
        case cc::TokenType::Comment:      fmt.setForeground(th.tokenComment); fmt.setFontItalic(true); break;
        case cc::TokenType::Number:       fmt.setForeground(th.tokenNumber); break;
        case cc::TokenType::Preprocessor: fmt.setForeground(th.tokenPreprocessor); break;
        case cc::TokenType::Attribute:    fmt.setForeground(th.tokenAttribute); break;
        case cc::TokenType::Plain:        continue;
        }
        setFormat(tok.second.first, tok.second.second - tok.second.first, fmt);
    }
}
