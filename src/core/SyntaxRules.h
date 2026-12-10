#pragma once

#include <string>
#include <utility>
#include <vector>

namespace cc {

enum class TokenType { Plain, Keyword, Type, String, Comment, Number, Preprocessor, Attribute };

struct TokenRule {
    std::string pattern;
    TokenType type;
};

struct SyntaxRules {
    std::vector<TokenRule> rules;
};

SyntaxRules syntaxRulesForExtension(const std::string& ext);

using TokenSpan = std::pair<TokenType, std::pair<int, int>>;
std::vector<TokenSpan> tokenize(const SyntaxRules& rules, const std::string& line);

} // namespace cc
