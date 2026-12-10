#include "SyntaxRules.h"

#include <algorithm>
#include <regex>
#include <unordered_map>

namespace cc {

namespace {

SyntaxRules cppRules() {
    SyntaxRules r;
    // Order matters: strings and comments first to prevent keyword matches inside them
    r.rules.push_back({"//.*", TokenType::Comment});
    r.rules.push_back({"/\\*.*?\\*/", TokenType::Comment});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'(?:[^'\\\\]|\\\\.)*'", TokenType::String});
    r.rules.push_back({"#\\s*(?:include|define|undef|ifdef|ifndef|if|elif|else|endif|pragma|error|warning)\\b", TokenType::Preprocessor});
    r.rules.push_back({"\\b(?:auto|break|case|catch|class|const|constexpr|continue|default|delete|do|else|enum|explicit|export|extern|final|for|friend|goto|if|inline|mutable|namespace|new|noexcept|operator|override|private|protected|public|register|return|sizeof|static|static_assert|static_cast|dynamic_cast|const_cast|reinterpret_cast|struct|switch|template|this|throw|try|typedef|typeid|typename|union|using|virtual|volatile|while)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:void|bool|char|char8_t|char16_t|char32_t|wchar_t|short|int|long|float|double|signed|unsigned|size_t|ptrdiff_t|int8_t|int16_t|int32_t|int64_t|uint8_t|uint16_t|uint32_t|uint64_t|string|vector|map|set|pair|tuple|shared_ptr|unique_ptr|optional|variant|nullptr_t)\\b", TokenType::Type});
    r.rules.push_back({"\\b(?:0[xX][0-9a-fA-F]+|0[bB][01]+|0[0-7]*|[0-9]+(?:\\.[0-9]*)?(?:[eE][+-]?[0-9]+)?)[fFlLuU]*\\b", TokenType::Number});
    return r;
}

SyntaxRules pythonRules() {
    SyntaxRules r;
    r.rules.push_back({"#.*", TokenType::Comment});
    r.rules.push_back({"\"\"\"[\\s\\S]*?\"\"\"", TokenType::String});
    r.rules.push_back({"'''[\\s\\S]*?'''", TokenType::String});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'(?:[^'\\\\]|\\\\.)*'", TokenType::String});
    r.rules.push_back({"\\b(?:and|as|assert|async|await|break|class|continue|def|del|elif|else|except|finally|for|from|global|if|import|in|is|lambda|nonlocal|not|or|pass|raise|return|try|while|with|yield)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:True|False|None)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:int|float|str|bool|list|dict|set|tuple|bytes|bytearray|complex|range|type|object)\\b", TokenType::Type});
    r.rules.push_back({"@\\w+", TokenType::Attribute});
    r.rules.push_back({"\\b(?:0[xX][0-9a-fA-F]+|0[oO][0-7]+|0[bB][01]+|[0-9]+(?:\\.[0-9]*)?(?:[eE][+-]?[0-9]+)?)[jJ]?\\b", TokenType::Number});
    return r;
}

SyntaxRules jsRules() {
    SyntaxRules r;
    r.rules.push_back({"//.*", TokenType::Comment});
    r.rules.push_back({"/\\*.*?\\*/", TokenType::Comment});
    r.rules.push_back({"`(?:[^`\\\\]|\\\\.)*`", TokenType::String});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'(?:[^'\\\\]|\\\\.)*'", TokenType::String});
    r.rules.push_back({"\\b(?:async|await|break|case|catch|class|const|continue|debugger|default|delete|do|else|export|extends|finally|for|from|function|if|import|in|instanceof|let|new|of|return|static|super|switch|this|throw|try|typeof|var|void|while|with|yield)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:true|false|null|undefined|NaN|Infinity)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:number|string|boolean|symbol|bigint|object|any|never|unknown|void|Array|Map|Set|Promise|Date|RegExp|Error)\\b", TokenType::Type});
    r.rules.push_back({"\\b(?:0[xX][0-9a-fA-F]+|0[oO][0-7]+|0[bB][01]+|[0-9]+(?:\\.[0-9]*)?(?:[eE][+-]?[0-9]+)?)[n]?\\b", TokenType::Number});
    return r;
}

SyntaxRules javaRules() {
    SyntaxRules r;
    r.rules.push_back({"//.*", TokenType::Comment});
    r.rules.push_back({"/\\*.*?\\*/", TokenType::Comment});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'(?:[^'\\\\]|\\\\.)*'", TokenType::String});
    r.rules.push_back({"\\b(?:abstract|assert|break|case|catch|class|continue|default|do|else|enum|extends|final|finally|for|if|implements|import|instanceof|interface|native|new|package|private|protected|public|return|static|strictfp|super|switch|synchronized|this|throw|throws|transient|try|volatile|while)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:boolean|byte|char|double|float|int|long|short|void|String|Object|Integer|Long|Double|Float|Boolean|List|Map|Set)\\b", TokenType::Type});
    r.rules.push_back({"@\\w+", TokenType::Attribute});
    r.rules.push_back({"\\b(?:0[xX][0-9a-fA-F]+|0[bB][01]+|[0-9]+(?:\\.[0-9]*)?(?:[eE][+-]?[0-9]+)?)[fFdDlL]?\\b", TokenType::Number});
    return r;
}

SyntaxRules rustRules() {
    SyntaxRules r;
    r.rules.push_back({"//.*", TokenType::Comment});
    r.rules.push_back({"/\\*.*?\\*/", TokenType::Comment});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"\\b(?:as|async|await|break|const|continue|crate|dyn|else|enum|extern|fn|for|if|impl|in|let|loop|match|mod|move|mut|pub|ref|return|self|Self|static|struct|super|trait|type|union|unsafe|use|where|while)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:true|false)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:bool|char|f32|f64|i8|i16|i32|i64|i128|isize|u8|u16|u32|u64|u128|usize|str|String|Vec|Option|Result|Box|Rc|Arc)\\b", TokenType::Type});
    r.rules.push_back({"#\\[.*?\\]", TokenType::Attribute});
    r.rules.push_back({"\\b(?:0[xX][0-9a-fA-F_]+|0[oO][0-7_]+|0[bB][01_]+|[0-9][0-9_]*(?:\\.[0-9_]*)?(?:[eE][+-]?[0-9_]+)?)(?:_?(?:i8|i16|i32|i64|i128|isize|u8|u16|u32|u64|u128|usize|f32|f64))?\\b", TokenType::Number});
    return r;
}

SyntaxRules goRules() {
    SyntaxRules r;
    r.rules.push_back({"//.*", TokenType::Comment});
    r.rules.push_back({"/\\*.*?\\*/", TokenType::Comment});
    r.rules.push_back({"`[^`]*`", TokenType::String});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"\\b(?:break|case|chan|const|continue|default|defer|else|fallthrough|for|func|go|goto|if|import|interface|map|package|range|return|select|struct|switch|type|var)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:true|false|nil|iota)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:bool|byte|complex64|complex128|error|float32|float64|int|int8|int16|int32|int64|rune|string|uint|uint8|uint16|uint32|uint64|uintptr)\\b", TokenType::Type});
    r.rules.push_back({"\\b(?:0[xX][0-9a-fA-F_]+|0[oO][0-7_]+|0[bB][01_]+|[0-9][0-9_]*(?:\\.[0-9_]*)?(?:[eE][+-]?[0-9_]+)?)\\b", TokenType::Number});
    return r;
}

SyntaxRules htmlRules() {
    SyntaxRules r;
    r.rules.push_back({"<!--.*?-->", TokenType::Comment});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'(?:[^'\\\\]|\\\\.)*'", TokenType::String});
    r.rules.push_back({"</?\\w+", TokenType::Keyword});
    r.rules.push_back({"\\b\\w+(?==)", TokenType::Attribute});
    return r;
}

SyntaxRules cssRules() {
    SyntaxRules r;
    r.rules.push_back({"/\\*.*?\\*/", TokenType::Comment});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'(?:[^'\\\\]|\\\\.)*'", TokenType::String});
    r.rules.push_back({"[.#]\\w[\\w-]*", TokenType::Keyword});
    r.rules.push_back({"\\b(?:0[xX][0-9a-fA-F]+|[0-9]+(?:\\.[0-9]*)?(?:px|em|rem|%|vh|vw|pt|cm|mm|in|ex|ch|vmin|vmax|deg|rad|grad|turn|s|ms|Hz|kHz)?)\\b", TokenType::Number});
    r.rules.push_back({"@\\w+", TokenType::Preprocessor});
    return r;
}

SyntaxRules shellRules() {
    SyntaxRules r;
    r.rules.push_back({"#.*", TokenType::Comment});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'[^']*'", TokenType::String});
    r.rules.push_back({"\\b(?:if|then|else|elif|fi|for|while|until|do|done|case|esac|in|function|return|local|export|source|alias|unalias|set|unset|shift|break|continue|exit|exec|eval|trap|wait|read|echo|printf|test)\\b", TokenType::Keyword});
    r.rules.push_back({"\\$\\{?\\w+\\}?", TokenType::Attribute});
    r.rules.push_back({"\\b[0-9]+\\b", TokenType::Number});
    return r;
}

SyntaxRules jsonRules() {
    SyntaxRules r;
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"\\s*:", TokenType::Keyword});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"\\b(?:true|false|null)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b-?[0-9]+(?:\\.[0-9]*)?(?:[eE][+-]?[0-9]+)?\\b", TokenType::Number});
    return r;
}

SyntaxRules sqlRules() {
    SyntaxRules r;
    r.rules.push_back({"--.*", TokenType::Comment});
    r.rules.push_back({"/\\*.*?\\*/", TokenType::Comment});
    r.rules.push_back({"'(?:[^'\\\\]|\\\\.)*'", TokenType::String});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"\\b(?:SELECT|FROM|WHERE|INSERT|INTO|UPDATE|SET|DELETE|CREATE|DROP|ALTER|TABLE|INDEX|VIEW|JOIN|INNER|LEFT|RIGHT|OUTER|FULL|CROSS|ON|AND|OR|NOT|IN|IS|NULL|BETWEEN|LIKE|EXISTS|HAVING|GROUP|BY|ORDER|ASC|DESC|LIMIT|OFFSET|UNION|ALL|DISTINCT|AS|CASE|WHEN|THEN|ELSE|END|BEGIN|COMMIT|ROLLBACK|TRANSACTION|GRANT|REVOKE|PRIMARY|KEY|FOREIGN|REFERENCES|CONSTRAINT|DEFAULT|CHECK|UNIQUE|VALUES|INTO|select|from|where|insert|into|update|set|delete|create|drop|alter|table|index|view|join|inner|left|right|outer|full|cross|on|and|or|not|in|is|null|between|like|exists|having|group|by|order|asc|desc|limit|offset|union|all|distinct|as|case|when|then|else|end|begin|commit|rollback|transaction|primary|key|foreign|references|constraint|default|check|unique|values)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b(?:INT|INTEGER|SMALLINT|BIGINT|FLOAT|DOUBLE|DECIMAL|NUMERIC|CHAR|VARCHAR|TEXT|BLOB|DATE|TIME|TIMESTAMP|BOOLEAN|SERIAL)\\b", TokenType::Type});
    r.rules.push_back({"\\b[0-9]+(?:\\.[0-9]*)?\\b", TokenType::Number});
    return r;
}

SyntaxRules yamlRules() {
    SyntaxRules r;
    r.rules.push_back({"#.*", TokenType::Comment});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'[^']*'", TokenType::String});
    r.rules.push_back({"^\\s*[\\w.-]+(?=\\s*:)", TokenType::Keyword});
    r.rules.push_back({"\\b(?:true|false|null|yes|no|on|off)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b-?[0-9]+(?:\\.[0-9]*)?(?:[eE][+-]?[0-9]+)?\\b", TokenType::Number});
    return r;
}

SyntaxRules tomlRules() {
    SyntaxRules r;
    r.rules.push_back({"#.*", TokenType::Comment});
    r.rules.push_back({"\"\"\"[\\s\\S]*?\"\"\"", TokenType::String});
    r.rules.push_back({"'''[\\s\\S]*?'''", TokenType::String});
    r.rules.push_back({"\"(?:[^\"\\\\]|\\\\.)*\"", TokenType::String});
    r.rules.push_back({"'[^']*'", TokenType::String});
    r.rules.push_back({"^\\s*\\[\\[?[\\w.-]+\\]\\]?", TokenType::Keyword});
    r.rules.push_back({"^\\s*[\\w.-]+(?=\\s*=)", TokenType::Attribute});
    r.rules.push_back({"\\b(?:true|false)\\b", TokenType::Keyword});
    r.rules.push_back({"\\b-?[0-9]+(?:\\.[0-9]*)?(?:[eE][+-]?[0-9]+)?\\b", TokenType::Number});
    return r;
}

SyntaxRules markdownRules() {
    SyntaxRules r;
    r.rules.push_back({"`[^`]+`", TokenType::String});
    r.rules.push_back({"```.*?```", TokenType::String});
    r.rules.push_back({"^#{1,6}\\s+.*", TokenType::Keyword});
    r.rules.push_back({"\\*\\*[^*]+\\*\\*", TokenType::Keyword});
    r.rules.push_back({"\\*[^*]+\\*", TokenType::Attribute});
    r.rules.push_back({"\\[([^\\]]+)\\]\\([^)]+\\)", TokenType::String});
    return r;
}

const std::unordered_map<std::string, SyntaxRules(*)()>& extensionMap() {
    static const std::unordered_map<std::string, SyntaxRules(*)()> m = {
        {".c", cppRules}, {".cpp", cppRules}, {".cc", cppRules}, {".cxx", cppRules},
        {".h", cppRules}, {".hpp", cppRules}, {".hxx", cppRules},
        {".py", pythonRules},
        {".js", jsRules}, {".jsx", jsRules}, {".ts", jsRules}, {".tsx", jsRules},
        {".mjs", jsRules}, {".cjs", jsRules},
        {".java", javaRules},
        {".rs", rustRules},
        {".go", goRules},
        {".html", htmlRules}, {".htm", htmlRules},
        {".css", cssRules},
        {".sh", shellRules}, {".bash", shellRules}, {".zsh", shellRules},
        {".json", jsonRules},
        {".sql", sqlRules},
        {".yml", yamlRules}, {".yaml", yamlRules},
        {".toml", tomlRules},
        {".md", markdownRules}, {".markdown", markdownRules},
    };
    return m;
}

} // namespace

void SyntaxRules::compile() {
    auto c = std::make_shared<std::vector<CompiledRule>>();
    c->reserve(rules.size());
    for (const auto& rule : rules) {
        try {
            c->push_back({std::regex(rule.pattern, std::regex::ECMAScript | std::regex::optimize),
                          rule.type});
        } catch (const std::regex_error&) {
            // Skip invalid patterns
        }
    }
    compiled = std::move(c);
}

SyntaxRules syntaxRulesForExtension(const std::string& ext) {
    const auto& m = extensionMap();
    auto it = m.find(ext);
    if (it == m.end()) {
        std::string lower = ext;
        for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        it = m.find(lower);
    }
    if (it != m.end()) {
        SyntaxRules r = it->second();
        r.compile();
        return r;
    }
    return {};
}

std::vector<TokenSpan> tokenize(const SyntaxRules& rules, const std::string& line) {
    if (line.empty() || rules.rules.empty()) return {};

    struct RawMatch {
        int begin;
        int end;
        TokenType type;
    };

    std::vector<RawMatch> allMatches;

    if (rules.compiled && !rules.compiled->empty()) {
        for (const auto& cr : *rules.compiled) {
            auto it = std::sregex_iterator(line.begin(), line.end(), cr.re);
            auto endIt = std::sregex_iterator();
            for (; it != endIt; ++it) {
                const auto& m = *it;
                if (m.length() > 0) {
                    allMatches.push_back({static_cast<int>(m.position()),
                                          static_cast<int>(m.position() + m.length()),
                                          cr.type});
                }
            }
        }
    } else {
        for (const auto& rule : rules.rules) {
            try {
                std::regex re(rule.pattern, std::regex::ECMAScript | std::regex::optimize);
                auto it = std::sregex_iterator(line.begin(), line.end(), re);
                auto endIt = std::sregex_iterator();
                for (; it != endIt; ++it) {
                    const auto& m = *it;
                    if (m.length() > 0) {
                        allMatches.push_back({static_cast<int>(m.position()),
                                              static_cast<int>(m.position() + m.length()),
                                              rule.type});
                    }
                }
            } catch (const std::regex_error&) {}
        }
    }

    if (allMatches.empty()) return {};

    // Sort by start position, then by length (longest first), then by rule order (earlier type wins)
    std::sort(allMatches.begin(), allMatches.end(), [](const RawMatch& a, const RawMatch& b) {
        if (a.begin != b.begin) return a.begin < b.begin;
        return (a.end - a.begin) > (b.end - b.begin);
    });

    // Greedily select non-overlapping spans
    std::vector<TokenSpan> result;
    int lastEnd = 0;
    for (const auto& m : allMatches) {
        if (m.begin >= lastEnd) {
            result.push_back({m.type, {m.begin, m.end}});
            lastEnd = m.end;
        }
    }

    return result;
}

} // namespace cc
