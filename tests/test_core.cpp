// Unit tests for the CodeCompare core engine (no external framework needed).
#include "Diff.h"
#include "FolderCompare.h"
#include "IgnoreRules.h"
#include "MergeModel.h"
#include "Report.h"
#include "SyntaxRules.h"
#include "TextDecode.h"
#include "ThreeWayDiff.h"

#include <fstream>
#include <iostream>
#include <random>
#include <sstream>

using namespace cc;

static int g_failed = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                       \
    do {                                                                                  \
        ++g_checks;                                                                       \
        if (!(cond)) {                                                                    \
            ++g_failed;                                                                   \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #cond "\n";    \
        }                                                                                 \
    } while (0)

#define CHECK_EQ(a, b)                                                                    \
    do {                                                                                  \
        ++g_checks;                                                                       \
        auto va_ = (a);                                                                   \
        auto vb_ = (b);                                                                   \
        if (!(va_ == vb_)) {                                                              \
            ++g_failed;                                                                   \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK_EQ failed: " #a " == " #b \
                      << "  (" << va_ << " vs " << vb_ << ")\n";                          \
        }                                                                                 \
    } while (0)

// ---------------------------------------------------------------- helpers

static void writeFile(const fs::path& p, const std::string& content) {
    fs::create_directories(p.parent_path());
    std::ofstream o(p, std::ios::binary);
    o << content;
}

static int lcsLength(const std::vector<int>& a, const std::vector<int>& b) {
    std::vector<std::vector<int>> dp(a.size() + 1, std::vector<int>(b.size() + 1, 0));
    for (std::size_t i = 1; i <= a.size(); ++i)
        for (std::size_t j = 1; j <= b.size(); ++j)
            dp[i][j] = a[i - 1] == b[j - 1] ? dp[i - 1][j - 1] + 1 : std::max(dp[i - 1][j], dp[i][j - 1]);
    return dp[a.size()][b.size()];
}

// Validates that ops transform a into b. Returns number of non-equal ops, or -1.
static int validateOps(const std::vector<EditOp>& ops, const std::vector<int>& a, const std::vector<int>& b) {
    int i = 0, j = 0, edits = 0;
    for (const EditOp& op : ops) {
        switch (op.type) {
        case OpType::Equal:
            if (op.a != i || op.b != j) return -1;
            if (a[static_cast<std::size_t>(i)] != b[static_cast<std::size_t>(j)]) return -1;
            ++i; ++j;
            break;
        case OpType::Delete:
            if (op.a != i) return -1;
            ++i; ++edits;
            break;
        case OpType::Insert:
            if (op.b != j) return -1;
            ++j; ++edits;
            break;
        }
    }
    if (i != static_cast<int>(a.size()) || j != static_cast<int>(b.size())) return -1;
    return edits;
}

static TextFile textOf(const std::string& s) { return decodeText(s); }

// ---------------------------------------------------------------- tests

static void testGlob() {
    IgnoreRules r({"*.o", "build/", "/out", "src/*.tmp", "docs/**/*.pdf", ".git"}, true);
    CHECK(r.isExcluded("a.o", "a.o", false));
    CHECK(r.isExcluded("x/y/a.O", "a.O", false));          // case-insensitive
    CHECK(!r.isExcluded("a.oo", "a.oo", false));
    CHECK(r.isExcluded("x/build", "build", true));
    CHECK(!r.isExcluded("x/build", "build", false));        // dir-only rule
    CHECK(r.isExcluded("out", "out", true));
    CHECK(!r.isExcluded("x/out", "out", true));             // anchored
    CHECK(r.isExcluded("src/a.tmp", "a.tmp", false));
    CHECK(!r.isExcluded("src/sub/a.tmp", "a.tmp", false));  // '*' does not cross '/'
    CHECK(r.isExcluded("docs/a/b/x.pdf", "x.pdf", false));
    CHECK(r.isExcluded("docs/x.pdf", "x.pdf", false));      // '**/' matches zero folders
    CHECK(r.isExcluded(".git", ".git", true));
    CHECK(IgnoreRules::globMatch("[a-c]?.txt", "bx.txt", false, false));
    CHECK(!IgnoreRules::globMatch("[!a-c]?.txt", "bx.txt", false, false));
    auto list = IgnoreRules::parseList(" .git ; build/ ,*.o\n");
    CHECK_EQ(list.size(), std::size_t(3));
}

static void testDecode() {
    TextFile t = textOf("a\r\nb\nc");
    CHECK_EQ(t.lines.size(), std::size_t(3));
    CHECK(t.lines[0].eol == Eol::CRLF);
    CHECK(t.lines[1].eol == Eol::LF);
    CHECK(t.lines[2].eol == Eol::None);
    CHECK_EQ(t.eolStyle, std::string("Mixed"));
    CHECK_EQ(t.encoding, std::string("UTF-8"));

    TextFile e = textOf("");
    CHECK_EQ(e.lines.size(), std::size_t(0));

    TextFile one = textOf("x\n");
    CHECK_EQ(one.lines.size(), std::size_t(1));

    TextFile bom = textOf("\xEF\xBB\xBFhello\n");
    CHECK_EQ(bom.encoding, std::string("UTF-8 BOM"));
    CHECK_EQ(bom.lines[0].text, std::string("hello"));

    TextFile u16 = textOf(std::string("\xFF\xFEh\0i\0\n\0", 8));
    CHECK_EQ(u16.encoding, std::string("UTF-16 LE"));
    CHECK_EQ(u16.lines.size(), std::size_t(1));
    CHECK_EQ(u16.lines[0].text, std::string("hi"));
    CHECK(!u16.binary);

    TextFile ansi = textOf("caf\xE9 \x80\n");  // Windows-1252 é and €
    CHECK_EQ(ansi.encoding, std::string("ANSI (Windows-1252)"));
    CHECK_EQ(ansi.lines[0].text, std::string("caf\xC3\xA9 \xE2\x82\xAC"));

    TextFile bin = textOf(std::string("ab\0cd", 5));
    CHECK(bin.binary);

    TextFile cr = textOf("a\rb\r");
    CHECK_EQ(cr.eolStyle, std::string("CR"));
    CHECK_EQ(cr.lines.size(), std::size_t(2));
}

static void testLineKey() {
    CompareOptions o;
    TextLine a{"  int  x = 1;  ", Eol::LF};
    TextLine b{"int x = 1;", Eol::CRLF};
    CHECK(lineKey(a, o) != lineKey(b, o));
    o.whitespace = WhitespaceMode::IgnoreAll;
    CHECK(lineKey(a, o) != lineKey(b, o));  // EOL still differs
    o.ignoreLineEndings = true;
    CHECK(lineKey(a, o) == lineKey(b, o));
    o.whitespace = WhitespaceMode::IgnoreChanges;
    CHECK(lineKey(TextLine{"a  b ", Eol::LF}, o) == lineKey(TextLine{"a b", Eol::LF}, o));
    CHECK(lineKey(TextLine{"ab", Eol::LF}, o) != lineKey(TextLine{"a b", Eol::LF}, o));
    o.whitespace = WhitespaceMode::IgnoreTrailing;
    CHECK(lineKey(TextLine{"a b\t ", Eol::LF}, o) == lineKey(TextLine{"a b", Eol::LF}, o));
    CHECK(lineKey(TextLine{" a b", Eol::LF}, o) != lineKey(TextLine{"a b", Eol::LF}, o));
    o.ignoreCase = true;
    CHECK(lineKey(TextLine{"ABC", Eol::LF}, o) == lineKey(TextLine{"abc", Eol::LF}, o));
}

static void testMyersFuzz() {
    std::mt19937 rng(12345);
    int cases = 0;
    for (int iter = 0; iter < 4000; ++iter) {
        const int alphabet = 1 + static_cast<int>(rng() % 6);
        const int n = static_cast<int>(rng() % 50);
        std::vector<int> a(static_cast<std::size_t>(n));
        for (int& x : a) x = static_cast<int>(rng() % static_cast<unsigned>(alphabet));
        // b = mutated copy of a (realistic) or fully random
        std::vector<int> b;
        if (rng() % 3 == 0) {
            const int m = static_cast<int>(rng() % 50);
            for (int k = 0; k < m; ++k) b.push_back(static_cast<int>(rng() % static_cast<unsigned>(alphabet)));
        } else {
            for (int x : a) {
                const unsigned r = rng() % 10;
                if (r == 0) continue;                                  // delete
                if (r == 1) b.push_back(static_cast<int>(rng() % 7)); // insert before
                b.push_back(x);
            }
        }
        std::vector<EditOp> ops = diffSequences(a, b);
        const int edits = validateOps(ops, a, b);
        const int minimal = static_cast<int>(a.size() + b.size()) - 2 * lcsLength(a, b);
        CHECK(edits >= 0);
        CHECK_EQ(edits, minimal);

        std::vector<char> blankA(a.size()), blankB(b.size());
        for (std::size_t k = 0; k < a.size(); ++k) blankA[k] = a[k] == 0;
        for (std::size_t k = 0; k < b.size(); ++k) blankB[k] = b[k] == 0;
        slideBlocks(ops, a, b, blankA, blankB);
        CHECK_EQ(validateOps(ops, a, b), minimal);
        ++cases;
    }
    // Large input sanity: 20k lines with scattered edits.
    std::vector<int> a(20000), b;
    for (int i = 0; i < 20000; ++i) a[static_cast<std::size_t>(i)] = i % 997 + (i / 997) * 1000;
    for (int i = 0; i < 20000; ++i) {
        if (i % 500 == 0) continue;
        if (i % 777 == 0) b.push_back(-i);
        b.push_back(a[static_cast<std::size_t>(i)]);
    }
    bool approx = true;
    auto ops = diffSequences(a, b, {}, &approx);
    CHECK(!approx);
    CHECK(validateOps(ops, a, b) >= 0);
    (void)cases;
}

static void testSlideReadable() {
    // Inserting a new function after an existing one: the inserted block should be
    // "void b() {", "}", "" rather than "}", "", "void b() {".
    const std::string left = "void a() {\n}\n\nvoid c() {\n}\n";
    const std::string right = "void a() {\n}\n\nvoid b() {\n}\n\nvoid c() {\n}\n";
    FileDiffResult r;
    r.left = textOf(left);
    r.right = textOf(right);
    CompareOptions o;
    diffTextFiles(r, o);
    CHECK_EQ(r.linesAdded, 3);
    CHECK_EQ(r.linesRemoved, 0);
    CHECK_EQ(r.hunkStarts.size(), std::size_t(1));
    const DiffRow& first = r.rows[static_cast<std::size_t>(r.hunkStarts[0])];
    CHECK(first.kind == RowKind::Inserted);
    CHECK_EQ(r.right.lines[static_cast<std::size_t>(first.right)].text, std::string("void b() {"));
}

static void testBlockAlignment() {
    // Similar lines should land on the same row even when an unrelated line was
    // inserted before them.
    FileDiffResult r;
    r.left = textOf("start\nint x = 1;\nfoo(1);\nend\n");
    r.right = textOf("start\nbar(a, b, c);\nint x = 2;\nfoo(2);\nend\n");
    diffTextFiles(r, CompareOptions{});
    CHECK_EQ(r.rows.size(), std::size_t(5));
    CHECK(r.rows[1].kind == RowKind::Inserted);
    CHECK(r.rows[2].kind == RowKind::Changed);
    CHECK_EQ(r.rows[2].left, 1);
    CHECK_EQ(r.rows[2].right, 2);
    CHECK(r.rows[3].kind == RowKind::Changed);
    CHECK_EQ(r.rows[3].left, 2);
    CHECK_EQ(r.rows[3].right, 3);
    CHECK_EQ(r.linesAdded, 3);
    CHECK_EQ(r.linesRemoved, 2);
}

static void testIntraLine() {
    std::vector<Span> l, r;
    CompareOptions o;
    intraLineDiff("int value = 10;", "int value = 20;", o, l, r);
    CHECK_EQ(l.size(), std::size_t(1));
    CHECK_EQ(r.size(), std::size_t(1));
    CHECK_EQ(l[0].begin, 12);
    CHECK_EQ(l[0].end, 14);
    intraLineDiff("foo(a, b)", "foo(a, b)", o, l, r);
    CHECK(l.empty() && r.empty());
    intraLineDiff("x = a+b", "x = c", o, l, r);
    CHECK_EQ(l.size(), std::size_t(1));
    CHECK_EQ(l[0].begin, 4);
    CHECK_EQ(l[0].end, 7);
}

static void testUnified() {
    FileDiffResult r;
    r.left = textOf("a\nb\nc\n");
    r.right = textOf("a\nB\nc\nd");
    CompareOptions o;
    diffTextFiles(r, o);
    const std::string u = unifiedDiff(r, "a/f", "b/f", 3);
    const std::string expected =
        "--- a/f\n+++ b/f\n@@ -1,3 +1,4 @@\n a\n-b\n+B\n c\n+d\n\\ No newline at end of file\n";
    CHECK_EQ(u, expected);

    FileDiffResult e;
    e.left = textOf("");
    e.right = textOf("x\n");
    diffTextFiles(e, o);
    CHECK_EQ(unifiedDiff(e, "a", "b", 3), std::string("--- a\n+++ b\n@@ -0,0 +1 @@\n+x\n"));
}

static void testFolderCompare() {
    std::mt19937 rng(static_cast<unsigned>(std::random_device{}()));
    const fs::path root = fs::temp_directory_path() / ("cc_test_" + std::to_string(rng()));
    const fs::path L = root / "left", R = root / "right";
    writeFile(L / "same.txt", "hello\n");
    writeFile(R / "same.txt", "hello\n");
    writeFile(L / "mod.c", "int a = 1;\n");
    writeFile(R / "mod.c", "int a = 2;\n");
    writeFile(L / "sub/deep/x.h", "x\n");
    writeFile(R / "sub/deep/x.h", "y\n");
    writeFile(L / "gone.txt", "bye\n");
    writeFile(R / "new.txt", "hi\n");
    writeFile(L / "eol.txt", "a\r\nb\r\n");
    writeFile(R / "eol.txt", "a\nb\n");
    writeFile(L / "bin.dat", std::string("\0\1\2\3", 4));
    writeFile(R / "bin.dat", std::string("\0\1\2\4", 4));
    writeFile(L / "build/out.o", "obj");
    writeFile(R / "build/out.o", "different obj");
    writeFile(L / "onlydir/f.txt", "z\n");
    writeFile(L / "conflict", "file\n");
    fs::create_directories(R / "conflict");
    writeFile(L / "samedir/s.txt", "s\n");
    writeFile(R / "samedir/s.txt", "s\n");

    CompareOptions o;
    o.excludePatterns = {"build/"};
    FolderCompareResult res = compareFolders(L, R, o);
    CHECK(res.fatalError.empty());

    auto find = [&](const std::string& p) -> const Entry* {
        for (const Entry& e : res.entries) if (e.displayPath == p) return &e;
        return nullptr;
    };
    auto statusOf = [&](const std::string& p) {
        const Entry* e = find(p);
        return e ? static_cast<int>(e->status) : -1;
    };
    CHECK_EQ(statusOf("same.txt"), static_cast<int>(EntryStatus::Identical));
    CHECK_EQ(statusOf("mod.c"), static_cast<int>(EntryStatus::Modified));
    CHECK_EQ(statusOf("sub/deep/x.h"), static_cast<int>(EntryStatus::Modified));
    CHECK_EQ(statusOf("sub/deep"), static_cast<int>(EntryStatus::Modified));
    CHECK_EQ(statusOf("sub"), static_cast<int>(EntryStatus::Modified));
    CHECK_EQ(statusOf("samedir"), static_cast<int>(EntryStatus::Identical));
    CHECK_EQ(statusOf("gone.txt"), static_cast<int>(EntryStatus::OnlyInLeft));
    CHECK_EQ(statusOf("new.txt"), static_cast<int>(EntryStatus::OnlyInRight));
    CHECK_EQ(statusOf("eol.txt"), static_cast<int>(EntryStatus::Modified));
    CHECK_EQ(statusOf("bin.dat"), static_cast<int>(EntryStatus::Modified));
    CHECK(find("bin.dat") && find("bin.dat")->binary);
    CHECK_EQ(find("bin.dat")->firstDiffOffset, std::int64_t(3));
    CHECK(find("build") == nullptr);
    CHECK(find("build/out.o") == nullptr);
    CHECK_EQ(statusOf("onlydir"), static_cast<int>(EntryStatus::OnlyInLeft));
    CHECK_EQ(statusOf("onlydir/f.txt"), static_cast<int>(EntryStatus::OnlyInLeft));
    CHECK_EQ(statusOf("conflict"), static_cast<int>(EntryStatus::TypeMismatch));

    // Tree order: folders before files, parents before children.
    CHECK(!res.entries.empty() && res.entries.front().isDir);
    for (std::size_t i = 0; i < res.entries.size(); ++i) {
        const std::string& p = res.entries[i].displayPath;
        const auto slash = p.rfind('/');
        if (slash == std::string::npos) continue;
        const std::string parent = p.substr(0, slash);
        bool parentBefore = false;
        for (std::size_t j = 0; j < i; ++j) if (res.entries[j].displayPath == parent) parentBefore = true;
        CHECK(parentBefore);
    }

    // Ignoring line endings makes eol.txt equivalent.
    o.ignoreLineEndings = true;
    FolderCompareResult res2 = compareFolders(L, R, o);
    for (const Entry& e : res2.entries)
        if (e.displayPath == "eol.txt") CHECK(e.status == EntryStatus::Equivalent);

    // File diff of a one-sided file shows all lines as inserted.
    FileDiffResult added = diffFiles(fs::path(), R / "new.txt", CompareOptions{});
    CHECK_EQ(added.linesAdded, 1);
    CHECK_EQ(added.linesRemoved, 0);

    FileDiffResult binDiff = diffFiles(L / "bin.dat", R / "bin.dat", CompareOptions{});
    CHECK(binDiff.left.binary);
    CHECK(binDiff.rows.empty());

    // Cancellation.
    std::atomic<bool> cancel{true};
    FolderCompareResult res3 = compareFolders(L, R, o, &cancel);
    CHECK(res3.cancelled);

    // Missing root.
    FolderCompareResult res4 = compareFolders(root / "nope", R, o);
    CHECK(!res4.fatalError.empty());

    std::error_code ec;
    fs::remove_all(root, ec);
}

static void testMergeModel() {
    // Basic merge: left "a\nb\nc\n", right "a\nB\nc\nd\n"
    // 2 hunks: b->B changed, d inserted
    FileDiffResult r;
    r.left = textOf("a\nb\nc\n");
    r.right = textOf("a\nB\nc\nd\n");
    diffTextFiles(r, CompareOptions{});
    CHECK_EQ(r.hunkStarts.size(), std::size_t(2));

    MergeModel m(std::move(r), CompareOptions{});
    CHECK_EQ(m.unresolvedCount(), 2);
    CHECK(!m.isDirty());

    // Apply left on hunk 0: B -> b. The hunk vanishes from the diff.
    m.applyLeft(0);
    CHECK(m.isDirty());
    // After applyLeft, the hunk is gone from the diff — only 1 hunk remains (the "d" insertion)
    CHECK_EQ(m.currentDiff().hunkStarts.size(), std::size_t(1));
    CHECK_EQ(m.unresolvedCount(), 1);
    CHECK_EQ(m.currentRight().lines[1].text, std::string("b"));

    // Undo
    m.undo();
    CHECK_EQ(m.currentRight().lines[1].text, std::string("B"));
    CHECK_EQ(m.unresolvedCount(), 2);

    // Redo
    m.redo();
    CHECK_EQ(m.currentRight().lines[1].text, std::string("b"));
    CHECK_EQ(m.currentDiff().hunkStarts.size(), std::size_t(1));

    // Apply left on the remaining hunk 0 (was hunk 1 — delete the inserted "d")
    m.applyLeft(0);
    CHECK_EQ(m.unresolvedCount(), 0);
    CHECK_EQ(m.currentDiff().hunkStarts.size(), std::size_t(0));

    // Boundary: first and last hunk
    FileDiffResult r2;
    r2.left = textOf("X\nb\nc\n");
    r2.right = textOf("a\nb\nY\n");
    diffTextFiles(r2, CompareOptions{});
    MergeModel m2(std::move(r2), CompareOptions{});
    CHECK_EQ(m2.unresolvedCount(), 2);
    m2.applyLeft(0); // a->X
    CHECK_EQ(m2.currentRight().lines[0].text, std::string("X"));
    // After first applyLeft, hunk 1 became hunk 0
    m2.applyLeft(0); // Y->c
    CHECK_EQ(m2.currentRight().lines[2].text, std::string("c"));

    // Empty right side: left has content, right is empty
    FileDiffResult r3;
    r3.left = textOf("hello\n");
    r3.right = textOf("");
    diffTextFiles(r3, CompareOptions{});
    MergeModel m3(std::move(r3), CompareOptions{});
    CHECK(m3.unresolvedCount() > 0);
    m3.applyLeft(0);
    CHECK_EQ(m3.currentRight().lines.size(), std::size_t(1));
    CHECK_EQ(m3.currentRight().lines[0].text, std::string("hello"));

    // Apply right (keep right) test
    FileDiffResult r4;
    r4.left = textOf("a\nb\nc\n");
    r4.right = textOf("a\nB\nc\n");
    diffTextFiles(r4, CompareOptions{});
    MergeModel m4(std::move(r4), CompareOptions{});
    CHECK_EQ(m4.unresolvedCount(), 1);
    m4.applyRight(0);
    CHECK(m4.isResolved(0));
    CHECK_EQ(m4.unresolvedCount(), 0);
    CHECK_EQ(m4.currentRight().lines[1].text, std::string("B"));
}

static void testMergeSave() {
    std::mt19937 rng(static_cast<unsigned>(std::random_device{}()));
    const fs::path root = fs::temp_directory_path() / ("cc_merge_test_" + std::to_string(rng()));
    fs::create_directories(root);
    writeFile(root / "left.txt", "a\nb\nc\n");
    writeFile(root / "right.txt", "a\nB\nc\n");

    FileDiffResult r = diffFiles(root / "left.txt", root / "right.txt", CompareOptions{});
    MergeModel m(std::move(r), CompareOptions{});
    m.applyLeft(0);

    fs::path out = root / "merged.txt";
    CHECK(m.writeRight(out));

    std::string content, err;
    CHECK(readAllBytes(out, content, err));
    CHECK_EQ(content, std::string("a\nb\nc\n"));

    std::error_code ec;
    fs::remove_all(root, ec);
}

static void testMergeSaveClearsDirty() {
    std::mt19937 rng(static_cast<unsigned>(std::random_device{}()));
    const fs::path root = fs::temp_directory_path() / ("cc_dirty_test_" + std::to_string(rng()));
    fs::create_directories(root);
    writeFile(root / "left.txt", "a\nb\nc\n");
    writeFile(root / "right.txt", "a\nB\nc\n");

    FileDiffResult r = diffFiles(root / "left.txt", root / "right.txt", CompareOptions{});
    MergeModel m(std::move(r), CompareOptions{});

    CHECK(!m.isDirty());
    m.applyLeft(0);
    CHECK(m.isDirty());

    fs::path out = root / "merged.txt";
    CHECK(m.writeRight(out));
    CHECK(!m.isDirty());

    std::error_code ec;
    fs::remove_all(root, ec);
}

static void testMergeUndoRestoresResolved() {
    FileDiffResult r;
    r.left.lines = {{"a", Eol::LF}, {"b", Eol::LF}, {"c", Eol::LF}, {"d", Eol::LF}, {"e", Eol::LF}};
    r.left.ok = true;
    r.right.lines = {{"a", Eol::LF}, {"B", Eol::LF}, {"c", Eol::LF}, {"D", Eol::LF}, {"e", Eol::LF}};
    r.right.ok = true;
    diffTextFiles(r, CompareOptions{});
    CHECK_EQ(static_cast<int>(r.hunkStarts.size()), 2);

    MergeModel m(std::move(r), CompareOptions{});
    // Mark hunk 0 as "keep right" (resolved)
    m.applyRight(0);
    CHECK(m.isResolved(0));
    CHECK(!m.isResolved(1));

    // Undo should restore to unresolved state
    m.undo();
    CHECK(!m.isResolved(0));
    CHECK(!m.isResolved(1));

    // Redo should restore resolved state
    m.redo();
    CHECK(m.isResolved(0));
    CHECK(!m.isResolved(1));
}

static void testSyntaxRules() {
    using namespace cc;
    // Known extension returns non-empty rules
    auto cpp = syntaxRulesForExtension(".cpp");
    CHECK(!cpp.rules.empty());
    // Unknown extension returns empty
    auto unk = syntaxRulesForExtension(".xyz123");
    CHECK(unk.rules.empty());
    // Also check .h, .py, .js
    CHECK(!syntaxRulesForExtension(".h").rules.empty());
    CHECK(!syntaxRulesForExtension(".py").rules.empty());
    CHECK(!syntaxRulesForExtension(".js").rules.empty());

    // tokenize: "int x = 42;" should find Number token for "42"
    {
        auto tokens = tokenize(cpp, "int x = 42;");
        CHECK(!tokens.empty());
        bool foundNumber = false;
        for (const auto& t : tokens) {
            if (t.first == TokenType::Number && t.second.first == 8 && t.second.second == 10)
                foundNumber = true;
        }
        CHECK(foundNumber);
        // Keywords inside strings should not match
        auto strTokens = tokenize(cpp, "\"int float void\"");
        bool foundKeywordInString = false;
        for (const auto& t : strTokens) {
            if (t.first == TokenType::Keyword) foundKeywordInString = true;
        }
        CHECK(!foundKeywordInString);
    }

    // Python: "def" keyword
    {
        auto py = syntaxRulesForExtension(".py");
        auto pyTokens = tokenize(py, "def hello():");
        bool foundKw = false;
        for (const auto& t : pyTokens) {
            if (t.first == TokenType::Keyword && t.second.first == 0 && t.second.second == 3)
                foundKw = true;
        }
        CHECK(foundKw);
    }

    // JSON: key (matched as Keyword), value string, and number
    {
        auto json = syntaxRulesForExtension(".json");
        CHECK(!json.rules.empty());
        // Key-value: "key": matches as Keyword, 123 as Number
        auto jTokens = tokenize(json, "\"key\": 123");
        bool foundKey = false, foundNum = false;
        for (const auto& t : jTokens) {
            if (t.first == TokenType::Keyword) foundKey = true;
            if (t.first == TokenType::Number) foundNum = true;
        }
        CHECK(foundKey);
        CHECK(foundNum);
        // Value string: "hello" (not followed by :) matches as String
        auto jTokens2 = tokenize(json, "\"key\": \"hello\"");
        bool foundStr = false;
        for (const auto& t : jTokens2) {
            if (t.first == TokenType::String) foundStr = true;
        }
        CHECK(foundStr);
    }

    // C++ comment
    {
        auto tokens = tokenize(cpp, "x = 1; // comment here");
        bool foundComment = false;
        for (const auto& t : tokens) {
            if (t.first == TokenType::Comment) foundComment = true;
        }
        CHECK(foundComment);
    }
}

void testPatienceHistogram() {
    // Both algorithms should produce a valid edit script (applying to A yields B).
    auto verify = [](const std::vector<int>& a, const std::vector<int>& b,
                     const std::vector<EditOp>& ops) {
        std::vector<int> rebuilt;
        for (auto& op : ops) {
            if (op.type == OpType::Equal) rebuilt.push_back(a[static_cast<std::size_t>(op.a)]);
            else if (op.type == OpType::Insert) rebuilt.push_back(b[static_cast<std::size_t>(op.b)]);
        }
        CHECK_EQ(rebuilt.size(), b.size());
        for (std::size_t i = 0; i < rebuilt.size(); ++i) CHECK_EQ(rebuilt[i], b[i]);
    };

    // Simple case: shared unique anchors.
    {
        std::vector<int> a = {1, 2, 3, 4, 5};
        std::vector<int> b = {1, 2, 6, 4, 5};
        for (auto algo : {DiffAlgorithm::Patience, DiffAlgorithm::Histogram}) {
            auto ops = diffSequences(a, b, algo);
            verify(a, b, ops);
        }
    }
    // Identical sequences.
    {
        std::vector<int> a = {10, 20, 30};
        for (auto algo : {DiffAlgorithm::Patience, DiffAlgorithm::Histogram}) {
            auto ops = diffSequences(a, a, algo);
            verify(a, a, ops);
            int eqs = 0;
            for (auto& op : ops) if (op.type == OpType::Equal) ++eqs;
            CHECK_EQ(eqs, 3);
        }
    }
    // Empty sequences.
    {
        std::vector<int> empty;
        std::vector<int> a = {1, 2};
        for (auto algo : {DiffAlgorithm::Patience, DiffAlgorithm::Histogram}) {
            verify(empty, a, diffSequences(empty, a, algo));
            verify(a, empty, diffSequences(a, empty, algo));
            verify(empty, empty, diffSequences(empty, empty, algo));
        }
    }
    // All duplicates (patience has no unique anchors, falls back to Myers on the whole gap).
    {
        std::vector<int> a = {1, 1, 1, 2, 2};
        std::vector<int> b = {2, 2, 1, 1, 1};
        for (auto algo : {DiffAlgorithm::Patience, DiffAlgorithm::Histogram}) {
            auto ops = diffSequences(a, b, algo);
            verify(a, b, ops);
        }
    }
    // Larger sequence with unique lines interleaved.
    {
        std::vector<int> a = {100, 1, 1, 200, 1, 1, 300};
        std::vector<int> b = {100, 2, 2, 200, 2, 2, 300};
        for (auto algo : {DiffAlgorithm::Patience, DiffAlgorithm::Histogram}) {
            auto ops = diffSequences(a, b, algo);
            verify(a, b, ops);
            // 100, 200, 300 should be anchored as Equal.
            int eqs = 0;
            for (auto& op : ops) if (op.type == OpType::Equal) ++eqs;
            CHECK(eqs >= 3);
        }
    }
    // Full file diff with algorithm option.
    {
        CompareOptions opts;
        opts.algorithm = DiffAlgorithm::Patience;
        FileDiffResult r;
        r.left.ok = true;
        r.left.lines = {{"int main() {", Eol::LF}, {"  return 0;", Eol::LF}, {"}", Eol::LF}};
        r.right.ok = true;
        r.right.lines = {{"int main() {", Eol::LF}, {"  int x = 1;", Eol::LF}, {"  return x;", Eol::LF}, {"}", Eol::LF}};
        diffTextFiles(r, opts);
        CHECK(!r.rows.empty());
        CHECK(r.hunkStarts.size() >= 1);
    }
}

void testThreeWayDiff() {
    namespace fs = std::filesystem;
    auto tmp = fs::temp_directory_path() / "cc_3way_test";
    fs::remove_all(tmp);
    fs::create_directories(tmp);

    auto writeFile = [&](const std::string& name, const std::string& content) {
        std::ofstream(tmp / name) << content;
    };

    // No conflict: left adds a line, right doesn't change.
    writeFile("base.txt", "line1\nline2\nline3\n");
    writeFile("left.txt", "line1\nline2\nnew left\nline3\n");
    writeFile("right.txt", "line1\nline2\nline3\n");
    {
        auto r = threeWayDiff(tmp / "base.txt", tmp / "left.txt", tmp / "right.txt", CompareOptions{});
        CHECK_EQ(r.conflicts, 0);
        CHECK(!r.rows.empty());
    }

    // Conflict: both sides change line2 differently.
    writeFile("left2.txt", "line1\nleft change\nline3\n");
    writeFile("right2.txt", "line1\nright change\nline3\n");
    {
        auto r = threeWayDiff(tmp / "base.txt", tmp / "left2.txt", tmp / "right2.txt", CompareOptions{});
        CHECK(r.conflicts > 0);
    }

    // Both changed identically: auto-merged.
    writeFile("left3.txt", "line1\nsame change\nline3\n");
    writeFile("right3.txt", "line1\nsame change\nline3\n");
    {
        auto r = threeWayDiff(tmp / "base.txt", tmp / "left3.txt", tmp / "right3.txt", CompareOptions{});
        CHECK_EQ(r.conflicts, 0);
        CHECK(r.autoMerged > 0);
    }

    // threeWayMerge produces output.
    {
        auto r = threeWayDiff(tmp / "base.txt", tmp / "left2.txt", tmp / "right2.txt", CompareOptions{});
        std::string merged = threeWayMerge(r);
        CHECK(merged.find("<<<<<<<") != std::string::npos);
        CHECK(merged.find(">>>>>>>") != std::string::npos);
    }

    fs::remove_all(tmp);
}

void testHtmlReport() {
    FileDiffResult r;
    r.left.ok = true;
    r.left.lines = {{"hello", Eol::LF}, {"world", Eol::LF}};
    r.right.ok = true;
    r.right.lines = {{"hello", Eol::LF}, {"WORLD", Eol::LF}};
    CompareOptions opts;
    diffTextFiles(r, opts);
    std::string html = htmlReport(r, "a.txt", "b.txt");
    CHECK(html.find("<!DOCTYPE html>") != std::string::npos);
    CHECK(html.find("a.txt") != std::string::npos);
    CHECK(html.find("b.txt") != std::string::npos);
    CHECK(html.find("hello") != std::string::npos);
    CHECK(html.find("CodeCompare") != std::string::npos);
    // HTML-escape special characters.
    FileDiffResult r2;
    r2.left.ok = true;
    r2.left.lines = {{"<script>alert(1)</script>", Eol::LF}};
    r2.right.ok = true;
    r2.right.lines = {{"<script>alert(1)</script>", Eol::LF}};
    diffTextFiles(r2, opts);
    std::string h2 = htmlReport(r2, "x", "y");
    CHECK(h2.find("<script>") == std::string::npos);
    CHECK(h2.find("&lt;script&gt;") != std::string::npos);
}

void testRenameDetection() {
    namespace fs = std::filesystem;
    auto tmp = fs::temp_directory_path() / "cc_rename_test";
    fs::remove_all(tmp);
    auto left = tmp / "left";
    auto right = tmp / "right";
    fs::create_directories(left);
    fs::create_directories(right);
    { std::ofstream(left / "old.txt") << "identical content here\n"; }
    { std::ofstream(right / "new.txt") << "identical content here\n"; }
    { std::ofstream(left / "unique.txt") << "only left\n"; }

    CompareOptions opts;
    FolderCompareResult res = compareFolders(left, right, opts);
    detectRenames(res);

    int renamedCount = 0;
    for (auto& e : res.entries) {
        if (e.renamedTo >= 0 || e.renamedFrom >= 0) ++renamedCount;
    }
    CHECK_EQ(renamedCount, 2);
    fs::remove_all(tmp);
}

int main() {
    testGlob();
    testDecode();
    testLineKey();
    testMyersFuzz();
    testSlideReadable();
    testBlockAlignment();
    testIntraLine();
    testUnified();
    testFolderCompare();
    testMergeModel();
    testMergeSave();
    testMergeSaveClearsDirty();
    testMergeUndoRestoresResolved();
    testSyntaxRules();
    testPatienceHistogram();
    testHtmlReport();
    testRenameDetection();
    testThreeWayDiff();
    if (g_failed) {
        std::cerr << g_failed << " of " << g_checks << " checks FAILED\n";
        return 1;
    }
    std::cout << "All " << g_checks << " checks passed\n";
    return 0;
}
