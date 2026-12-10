# Phase 2: Viewing Enhancements Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add dark mode toggle, syntax highlighting, search-in-diffs, and single-file compare to CodeCompare.

**Architecture:** Four independent features layered on the existing DiffView/MergeView architecture. Dark mode extends Theme with a user-controlled setting. Syntax highlighting adds a core SyntaxRules class (no Qt) and a DiffHighlighter (QSyntaxHighlighter) that applies token colours on top of diff row backgrounds. Search adds a FindBar widget embedded in DiffView/MergeView. Single-file compare adds a lightweight CompareFilesDialog and extends the CLI to detect file arguments.

**Tech Stack:** C++17, Qt 6.2+, no external dependencies.

**Spec:** `docs/superpowers/specs/2026-12-10-viewing-enhancements-design.md`

## Global Constraints

- C++17, Qt 6.2+, MinGW and MSVC compatible
- Core logic in `cc_core` static library (no Qt); GUI in `src/gui`
- No third-party libraries; standalone .exe
- No internet access
- Qt6 not available in cloud build env — GUI code compiled only with CC_BUILD_GUI=ON; core tests run with CC_BUILD_GUI=OFF
- Existing test framework: CHECK/CHECK_EQ macros in `tests/test_core.cpp`, run via `./cc_tests`
- Build: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`

## Review Focus

1. SyntaxRules regex patterns that accidentally match inside string literals or comments (e.g. a keyword inside a string) — a user expects stable highlighting that doesn't flicker or miscolour code. Test: patterns should not match keywords inside double-quoted strings in the core test.
2. Dark mode toggle not propagating to already-open MergeWindows — a user toggling dark mode expects every visible window to update. Test: verify Theme::refresh() is called and re-render hooks fire.
3. FindBar search wrapping silently past the last match — a user pressing Enter at the last match expects either wrap-around or a "no more matches" indication. Test: navigating past the last match wraps to the first.
4. Single-file compare CLI misidentifying a directory as a file — the user expects `CodeCompare dir1 dir2` to still do a folder compare. Test: verify isFile() check before entering single-file path.
5. Syntax highlighter interfering with diff row background colours — the user expects diff row colours (inserted/deleted/changed backgrounds) to remain visible under syntax highlighting. Test: DiffHighlighter must only set foreground, not background.

---

### Task 1: SyntaxRules core class

**Files:**
- Create: `src/core/SyntaxRules.h`
- Create: `src/core/SyntaxRules.cpp`
- Modify: `CMakeLists.txt:34-42` (add SyntaxRules to cc_core)
- Test: `tests/test_core.cpp` (add testSyntaxRules)

**Interfaces:**
- Consumes: nothing
- Produces:
  - `enum class TokenType { Plain, Keyword, Type, String, Comment, Number, Preprocessor, Attribute }`
  - `struct TokenRule { std::string pattern; TokenType type; }`
  - `struct SyntaxRules { std::vector<TokenRule> rules; }`
  - `SyntaxRules syntaxRulesForExtension(const std::string& ext)` — returns empty rules for unrecognised extensions
  - `std::vector<std::pair<TokenType, std::pair<int,int>>> tokenize(const SyntaxRules& rules, const std::string& line)` — returns non-overlapping spans in left-to-right order. Each span: (type, (begin, end)). Plain gaps are not included.

- [ ] **Step 1: Write failing test for `syntaxRulesForExtension`**

```cpp
static void testSyntaxRules() {
    using namespace cc;
    // Known extension returns non-empty rules
    auto cpp = syntaxRulesForExtension(".cpp");
    CHECK(!cpp.rules.empty());
    // Unknown extension returns empty
    auto unk = syntaxRulesForExtension(".xyz123");
    CHECK(unk.rules.empty());
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: FAIL — `syntaxRulesForExtension` not defined

- [ ] **Step 3: Implement SyntaxRules.h with enums, structs, and function declarations**

Declare `TokenType` enum, `TokenRule` struct, `SyntaxRules` struct, `syntaxRulesForExtension()`, and `tokenize()`. All in namespace `cc`.

- [ ] **Step 4: Implement SyntaxRules.cpp**

`syntaxRulesForExtension()`: map extensions to language rule sets. Use `std::regex`-compatible patterns. Cover C/C++ (`.c`, `.cpp`, `.h`, `.hpp`, `.cc`, `.cxx`), Python (`.py`), JS/TS (`.js`, `.ts`, `.jsx`, `.tsx`), Java (`.java`), Rust (`.rs`), Go (`.go`), HTML (`.html`, `.htm`), CSS (`.css`), shell (`.sh`, `.bash`), JSON (`.json`), SQL (`.sql`), YAML (`.yml`, `.yaml`), TOML (`.toml`), Markdown (`.md`).

Each language's rules: ordered so comments and strings match first (they take priority), then preprocessor, keywords, types, numbers, attributes.

`tokenize()`: iterate rules in order over the line, collecting all matches. For overlapping matches, the earliest-starting and longest wins. Return sorted, non-overlapping spans.

- [ ] **Step 5: Add SyntaxRules to CMakeLists.txt cc_core sources**

Add `src/core/SyntaxRules.h src/core/SyntaxRules.cpp` to the `cc_core` STATIC library.

- [ ] **Step 6: Run test to verify it passes**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS — all checks pass

- [ ] **Step 7: Write failing test for `tokenize`**

```cpp
{
    auto cpp = syntaxRulesForExtension(".cpp");
    // "int x = 42;" should tokenize "int" as Keyword or Type, "42" as Number
    auto tokens = tokenize(cpp, "int x = 42;");
    CHECK(!tokens.empty());
    // Find a Number token covering "42"
    bool foundNumber = false;
    for (const auto& t : tokens) {
        if (t.first == TokenType::Number && t.second.first == 8 && t.second.second == 10)
            foundNumber = true;
    }
    CHECK(foundNumber);
    // String literal: keywords inside strings should not match
    auto strTokens = tokenize(cpp, "\"int float void\"");
    bool foundKeywordInString = false;
    for (const auto& t : strTokens) {
        if (t.first == TokenType::Keyword) foundKeywordInString = true;
    }
    CHECK(!foundKeywordInString);
}
```

- [ ] **Step 8: Run test to verify tokenize tests pass**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS

- [ ] **Step 9: Write test for Python and JSON extensions**

```cpp
{
    auto py = syntaxRulesForExtension(".py");
    CHECK(!py.rules.empty());
    auto pyTokens = tokenize(py, "def hello():");
    bool foundKw = false;
    for (const auto& t : pyTokens) {
        if (t.first == TokenType::Keyword && t.second.first == 0 && t.second.second == 3)
            foundKw = true;
    }
    CHECK(foundKw);

    auto json = syntaxRulesForExtension(".json");
    CHECK(!json.rules.empty());
    auto jTokens = tokenize(json, "\"key\": 123");
    bool foundStr = false, foundNum = false;
    for (const auto& t : jTokens) {
        if (t.first == TokenType::String) foundStr = true;
        if (t.first == TokenType::Number) foundNum = true;
    }
    CHECK(foundStr);
    CHECK(foundNum);
}
```

- [ ] **Step 10: Run test to verify they pass**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS — all checks pass

- [ ] **Step 11: Commit**

```bash
git add src/core/SyntaxRules.h src/core/SyntaxRules.cpp CMakeLists.txt tests/test_core.cpp
git commit -m "feat: add SyntaxRules core class for syntax tokenization"
```

---

### Task 2: Theme token colours and dark mode setting

**Files:**
- Modify: `src/gui/Theme.h` (add token colour fields, ThemeMode enum, setMode/mode statics)
- Modify: `src/gui/Theme.cpp` (add token colours to both light/dark palettes, persist/restore ThemeMode)

**Interfaces:**
- Consumes: `Theme::current()`, `Theme::refresh()` (existing)
- Produces:
  - `enum class ThemeMode { System, Light, Dark }` in Theme.h
  - Token colour fields: `QColor tokenKeyword, tokenType, tokenString, tokenComment, tokenNumber, tokenPreprocessor, tokenAttribute`
  - `static void setMode(ThemeMode m)` — sets the mode, calls `QApplication::setPalette()` with forced light/dark palette when not System, calls `refresh()`
  - `static ThemeMode mode()` — returns current mode
  - `static void saveSettings()` / `static void loadSettings()` — persist `theme` key in QSettings

- [ ] **Step 1: Add ThemeMode enum and token colour fields to Theme.h**

Add `enum class ThemeMode` before the struct. Add 7 `QColor` token fields. Add `static void setMode(ThemeMode)`, `static ThemeMode mode()`, `static void saveSettings()`, `static void loadSettings()`.

- [ ] **Step 2: Implement in Theme.cpp**

`makeTheme()` gains token colours. Light theme: keyword=blue `#0000FF`, type=teal `#267F99`, string=brown `#A31515`, comment=green `#008000`, number=orange `#098658`, preprocessor=purple `#AF00DB`, attribute=dark-cyan `#795E26`. Dark theme: keyword=cornflower `#569CD6`, type=sea-green `#4EC9B0`, string=salmon `#CE9178`, comment=green `#6A9955`, number=light-green `#B5CEA8`, preprocessor=magenta `#C586C0`, attribute=yellow-green `#DCDCAA`.

`setMode()`: on Light, force a light QPalette; on Dark, force a dark QPalette; on System, reset to default. Then call `refresh()`.

`saveSettings()` / `loadSettings()`: store/read `theme` as int in QSettings.

- [ ] **Step 3: Verify build**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS (Theme.h/cpp only used in GUI target; core tests unaffected)

- [ ] **Step 4: Commit**

```bash
git add src/gui/Theme.h src/gui/Theme.cpp
git commit -m "feat: add token colours and dark mode setting to Theme"
```

---

### Task 3: DiffHighlighter (syntax highlighting in diff panes)

**Files:**
- Create: `src/gui/DiffHighlighter.h`
- Create: `src/gui/DiffHighlighter.cpp`
- Modify: `src/gui/DiffView.h` (add highlighter pointers)
- Modify: `src/gui/DiffView.cpp` (create highlighters in render())
- Modify: `src/gui/MergeView.h` (add highlighter pointers)
- Modify: `src/gui/MergeView.cpp` (create highlighters in render())
- Modify: `CMakeLists.txt` (add DiffHighlighter to GUI_SOURCES)

**Interfaces:**
- Consumes: `SyntaxRules`, `tokenize()` (Task 1), `Theme::current()` token colours (Task 2), `DiffPane::kindOf()`, `DiffPane::encodeState()`
- Produces:
  - `DiffHighlighter(const cc::SyntaxRules& rules, QTextDocument* parent)` — QSyntaxHighlighter subclass
  - Overrides `highlightBlock(const QString& text)`: reads block userState for PaneRow kind; on Filler rows, skips. Uses `cc::tokenize()` to get spans, applies foreground-only QTextCharFormat from `Theme::current()` token colours. Never sets background (preserving diff row colours).

- [ ] **Step 1: Create DiffHighlighter.h**

Declare `DiffHighlighter : public QSyntaxHighlighter`. Constructor takes `const cc::SyntaxRules& rules` and `QTextDocument* parent`. Store a copy of rules. Override `highlightBlock()`.

- [ ] **Step 2: Implement DiffHighlighter.cpp**

`highlightBlock()`: get `currentBlock().userState()`. If negative or Filler kind, return. Convert block text to std::string, call `cc::tokenize()`. For each token span, create a `QTextCharFormat` with foreground only from `Theme::current()` token colour for the token type. Call `setFormat(begin, end-begin, fmt)`.

- [ ] **Step 3: Integrate into DiffView**

In `DiffView::render()`, after creating ldoc/rdoc and before returning: determine file extension from `displayName_`. Call `cc::syntaxRulesForExtension()`. If rules are non-empty, create `new DiffHighlighter(rules, ldoc)` and `new DiffHighlighter(rules, rdoc)`. The highlighter is parented to the document and destroyed with it.

- [ ] **Step 4: Integrate into MergeView**

Same pattern in `MergeView::render()`.

- [ ] **Step 5: Add to CMakeLists.txt**

Add `src/gui/DiffHighlighter.h src/gui/DiffHighlighter.cpp` to GUI_SOURCES.

- [ ] **Step 6: Verify build**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS (GUI files not compiled without Qt)

- [ ] **Step 7: Commit**

```bash
git add src/gui/DiffHighlighter.h src/gui/DiffHighlighter.cpp src/gui/DiffView.h src/gui/DiffView.cpp src/gui/MergeView.h src/gui/MergeView.cpp CMakeLists.txt
git commit -m "feat: add syntax highlighting for diff and merge views"
```

---

### Task 4: Dark mode toggle in View menu

**Files:**
- Modify: `src/gui/MainWindow.h` (add themeGroup_, view menu members)
- Modify: `src/gui/MainWindow.cpp` (add View menu with Light/Dark/System, connect to Theme::setMode)
- Modify: `src/gui/MergeWindow.h` (add view menu)
- Modify: `src/gui/MergeWindow.cpp` (add View menu)
- Modify: `src/gui/main.cpp` (call Theme::loadSettings at startup)

**Interfaces:**
- Consumes: `Theme::setMode()`, `Theme::mode()`, `Theme::saveSettings()`, `Theme::loadSettings()` (Task 2), `DiffView` and `MergeView` re-render on palette change
- Produces: View menu with three radio-button actions (System/Light/Dark). Changing the selection calls `Theme::setMode()` + `Theme::saveSettings()`. Palette change triggers `DiffView` and `MergeView` re-render (via `changeEvent(QEvent::PaletteChange)`).

- [ ] **Step 1: Add menuBar to MainWindow with View menu**

In `MainWindow::buildUi()`, create a menu bar. Add `View` menu with three QActions (System, Light, Dark) in a QActionGroup. Connect triggered signal to a lambda that calls `Theme::setMode()` and `Theme::saveSettings()`.

- [ ] **Step 2: Handle palette change in DiffView**

Override `changeEvent()` in DiffView. On `QEvent::PaletteChange`, call `Theme::refresh()` and re-render the current result if any (call `render(result_)` to rebuild with new colours).

- [ ] **Step 3: Handle palette change in MergeView**

Same pattern: override `changeEvent()` in MergeView to re-render on palette change.

- [ ] **Step 4: Add View menu to MergeWindow**

Same radio group in MergeWindow's menu bar, so toggling from either window works.

- [ ] **Step 5: Call Theme::loadSettings in main.cpp**

After `Theme::refresh()`, call `Theme::loadSettings()` then `Theme::setMode(Theme::mode())` to apply the persisted setting at startup.

- [ ] **Step 6: Verify build**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS

- [ ] **Step 7: Commit**

```bash
git add src/gui/MainWindow.h src/gui/MainWindow.cpp src/gui/MergeWindow.h src/gui/MergeWindow.cpp src/gui/DiffView.h src/gui/DiffView.cpp src/gui/MergeView.h src/gui/MergeView.cpp src/gui/main.cpp
git commit -m "feat: add dark mode toggle with View menu (System/Light/Dark)"
```

---

### Task 5: FindBar widget for search in diffs

**Files:**
- Create: `src/gui/FindBar.h`
- Create: `src/gui/FindBar.cpp`
- Modify: `src/gui/DiffView.h` (add FindBar pointer, Ctrl+F shortcut)
- Modify: `src/gui/DiffView.cpp` (integrate FindBar)
- Modify: `src/gui/MergeView.h` (add FindBar pointer)
- Modify: `src/gui/MergeView.cpp` (integrate FindBar)
- Modify: `CMakeLists.txt` (add FindBar to GUI_SOURCES)

**Interfaces:**
- Consumes: `DiffPane` (access to QTextDocument via `document()`), `DiffView::left_`, `DiffView::right_`
- Produces:
  - `FindBar(QWidget* parent)` — QWidget with QLineEdit (search text), QPushButton (prev/next/close), QCheckBox (case-sensitive), QLabel (match count)
  - Signals: `findRequested(const QString& text, bool forward, bool caseSensitive)`
  - `void setMatchCount(int current, int total)`
  - `void activate()` — show and focus the line edit
  - `void deactivate()` — hide and clear highlights

DiffView/MergeView integration: on Ctrl+F, call `findBar_->activate()`. On findRequested signal, search both pane documents using `QTextDocument::find()`. Highlight all matches with `QTextEdit::ExtraSelection` using a distinct background. Current match gets a brighter highlight. Enter = next, Shift+Enter = prev, Esc = hide.

- [ ] **Step 1: Create FindBar.h**

Declare FindBar with QLineEdit, QPushButtons, QCheckBox, QLabel. Signals: `findRequested(QString, bool forward, bool caseSensitive)`, `closed()`.

- [ ] **Step 2: Implement FindBar.cpp**

Layout: horizontal — close button, line edit, prev button, next button, case-sensitive checkbox, match count label. Close button and Esc key hide the bar. Enter triggers next, Shift+Enter triggers prev. Text changes trigger a new search.

- [ ] **Step 3: Integrate FindBar into DiffView**

Add FindBar as a member, inserted into the layout above the diff panes (hidden by default). Add Ctrl+F shortcut to show it. Connect `findRequested` to a new `performSearch()` method that searches both left_ and right_ documents, highlights matches with ExtraSelections, and scrolls to the current match.

- [ ] **Step 4: Integrate FindBar into MergeView**

Same pattern.

- [ ] **Step 5: Add to CMakeLists.txt**

Add `src/gui/FindBar.h src/gui/FindBar.cpp` to GUI_SOURCES.

- [ ] **Step 6: Verify build**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS

- [ ] **Step 7: Commit**

```bash
git add src/gui/FindBar.h src/gui/FindBar.cpp src/gui/DiffView.h src/gui/DiffView.cpp src/gui/MergeView.h src/gui/MergeView.cpp CMakeLists.txt
git commit -m "feat: add find bar for searching within diff and merge views"
```

---

### Task 6: Single-file compare

**Files:**
- Modify: `src/gui/MainWindow.h` (add compareFilesAct_)
- Modify: `src/gui/MainWindow.cpp` (add File menu with "Compare Two Files..." action, CompareFilesDialog)
- Modify: `src/gui/main.cpp` (detect file args and open single-file compare)
- Modify: `CMakeLists.txt` (no new files needed if dialog is inline in MainWindow.cpp)

**Interfaces:**
- Consumes: `DiffView::showFiles()`, `MergeWindow` constructor
- Produces:
  - File > "Compare Two Files..." (Ctrl+O) menu action in MainWindow
  - Opens a QDialog with two file path inputs + Browse buttons + Compare button
  - On Compare: opens a new QMainWindow containing a DiffView (with toolbar for navigation + "Open in Merge View" button) showing the file diff
  - CLI: `CodeCompare file1 file2` detects both args are files and opens the single-file compare window directly

- [ ] **Step 1: Add File menu to MainWindow**

In `MainWindow::buildUi()`, add a File menu to the menu bar (created in Task 4). Add "Compare Two Files..." action with Ctrl+O shortcut. Connect to a new slot `compareFiles()`.

- [ ] **Step 2: Implement compareFiles() with dialog**

Create a QDialog with two QLineEdit+Browse rows and a Compare button. On accept, validate both paths are files. Create a new QMainWindow (a lightweight shell) containing a DiffView, toolbar with prev/next change and "Open in Merge View" buttons. Call `diffView->showFiles()`. Show the window.

- [ ] **Step 3: Extend main.cpp for file arguments**

After the existing directory check in main.cpp, add: if both args are files (`QFileInfo::isFile()`), create the single-file compare window directly (same window as step 2) and show it. If one is a file and one is a dir, show MainWindow with an error message.

- [ ] **Step 4: Verify build**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS

- [ ] **Step 5: Commit**

```bash
git add src/gui/MainWindow.h src/gui/MainWindow.cpp src/gui/main.cpp
git commit -m "feat: add single-file compare from File menu and CLI"
```

---

### Task 7: Version bump, README, and final integration

**Files:**
- Modify: `CMakeLists.txt` (bump version to 0.3.0)
- Modify: `README.md` (document Phase 2 features)

**Interfaces:**
- Consumes: all previous tasks
- Produces: updated version, documentation

- [ ] **Step 1: Bump version in CMakeLists.txt**

Change `VERSION 0.2.0` to `VERSION 0.3.0`.

- [ ] **Step 2: Update README.md**

Add Phase 2 features to the feature list: syntax highlighting (languages covered), dark mode toggle, search in diffs (Ctrl+F), single-file compare (Ctrl+O, CLI). Add keyboard shortcuts. Update the roadmap to mark Phase 2 as complete and list Phase 3.

- [ ] **Step 3: Run all core tests**

Run: `cmake -B build -DCC_BUILD_GUI=OFF && cmake --build build && ./build/cc_tests`
Expected: PASS — all checks pass

- [ ] **Step 4: Commit**

```bash
git add CMakeLists.txt README.md
git commit -m "chore: bump version to 0.3.0 and document Phase 2 features"
```
