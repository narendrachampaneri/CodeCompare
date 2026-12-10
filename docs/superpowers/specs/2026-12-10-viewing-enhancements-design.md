# Phase 2: Viewing Enhancements — Design

## Intent

Make CodeCompare a better tool for understanding what changed. Phase 1 added merge; Phase 2 makes the viewing experience richer with syntax highlighting, dark mode, search, and single-file compare.

## Goals

- Syntax-highlighted code in diff views so users can read code, not just text
- User-controllable dark/light theme (not just system-detected)
- Find text within diff panes (Ctrl+F)
- Compare two individual files without needing two folders

## Non-goals

- Language-server-level highlighting (we use regex rules, not parsing)
- Find-and-replace (this is a compare tool, not an editor)
- Tabs or multiple comparisons (Phase 3)

## Anti-goals

- External dependencies (no tree-sitter, no Scintilla, no KSyntaxHighlighting)
- Internet access of any kind

## Constraints

- C++17, Qt 6.2+, no new third-party libraries
- Must compile with MinGW (static) and MSVC
- Core logic in `cc_core` (no Qt); GUI in `src/gui`
- Standalone .exe — no runtime dependencies

## Approaches

**Syntax highlighting:** Considered (a) QSyntaxHighlighter with regex rules per language, (b) embedding tree-sitter for real parsing, (c) KSyntaxHighlighting. Only (a) meets the no-dependency constraint. It won't handle every edge case (multi-line strings across diff boundaries) but covers 95% of real code.

**Dark mode:** Considered (a) toggle that forces QPalette + re-renders all views, (b) stylesheet-based theming. (a) is simpler and already half-built — Theme.h has both palettes, just needs a user toggle. Chosen: (a).

**Search:** Considered (a) find bar embedded in DiffView/MergeView, (b) separate find dialog. (a) is standard (VS Code, browsers). Chosen: (a).

**Single-file compare:** Considered (a) File menu action that opens DiffView in a simplified window, (b) reuse MainWindow with hidden tree. (a) is cleaner. Chosen: (a).

## Design

### 1. Dark mode toggle (small)
- Add View menu to MainWindow with Light / Dark / System (default) choices
- Persist in QSettings as `theme` key
- On change: set `QApplication::setPalette()`, call `Theme::refresh()`, update all open views
- MergeWindow gets the same menu

### 2. Syntax highlighting (medium)
- `src/core/SyntaxRules.h/.cpp` — core class, no Qt. Maps file extension to a vector of `TokenRule{regex_pattern, token_type}`. Token types: Keyword, Type, String, Comment, Number, Preprocessor, Attribute. Covers: C/C++, Python, JS/TS, Java, Rust, Go, HTML, CSS, shell, JSON, SQL, YAML, TOML, Markdown.
- `src/gui/DiffHighlighter.h/.cpp` — QSyntaxHighlighter subclass. Takes SyntaxRules + Theme. Applies token colors on top of diff row backgrounds. Works with both DiffPane and MergePane.
- DiffView and MergeView create a DiffHighlighter per pane when loading a file, keyed by extension.
- Theme gets new token color fields for each token type.

### 3. Search in diffs (medium)
- `src/gui/FindBar.h/.cpp` — QWidget with QLineEdit, prev/next buttons, match count label, close button. Case-sensitive toggle.
- Embedded at the top of DiffView and MergeView, hidden by default.
- Ctrl+F shows it, Esc hides it. Enter = next, Shift+Enter = prev.
- Highlights all matches in both panes with a distinct background. Current match gets a brighter highlight.
- Uses QTextDocument::find() on both pane documents.

### 4. Single-file compare (small)
- File > Compare Two Files... (Ctrl+O) in MainWindow
- Opens a dialog with two file path inputs + Browse buttons
- Opens a new window (reuses DiffView in a simple QMainWindow shell) showing the diff
- Also works from CLI: `CodeCompare file1 file2` (detect files vs folders from args)

## What's left to the builder

- Exact regex patterns for each language (standard keyword lists)
- Token colors for light and dark themes (should complement diff row colors)
- Find bar layout details
- Whether the single-file window should also support merge (yes — add "Open in Merge View" button)
