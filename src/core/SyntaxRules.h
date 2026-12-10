#pragma once

#include <memory>
#include <regex>
#include <string>
#include <utility>
#include <vector>

namespace cc {

enum class TokenType { Plain, Keyword, Type, String, Comment, Number, Preprocessor, Attribute };

struct TokenRule {
    std::string pattern;
    TokenType type;
    bool caseInsensitive = false;
};

struct CompiledRule {
    std::regex re;
    TokenType type;
};

struct SyntaxRules {
    std::vector<TokenRule> rules;
    std::shared_ptr<std::vector<CompiledRule>> compiled;
    void compile();
};

SyntaxRules syntaxRulesForExtension(const std::string& ext);

using TokenSpan = std::pair<TokenType, std::pair<int, int>>;
std::vector<TokenSpan> tokenize(const SyntaxRules& rules, const std::string& line);

} // namespace cc
