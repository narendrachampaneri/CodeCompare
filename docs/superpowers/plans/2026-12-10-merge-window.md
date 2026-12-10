# Merge Window Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a merge window to CodeCompare that lets users copy change blocks between sides and save the merged result, as a separate window from the compare view.

**Architecture:** New `MergeWindow` QMainWindow with left (read-only) and right (editable) panes. The right pane starts as a copy of the right file. Merge actions (Use Left, Use Right, copy block) modify the in-memory line list, then re-diff to update highlighting. QUndoStack provides undo/redo. The compare view's MainWindow gets an "Open in Merge View" context menu action.

**Tech Stack:** C++17, Qt6 (Widgets, Concurrent), cc_core static library

**Spec:** `docs/superpowers/specs/2026-12-10-merge-window-design.md`

## Global Constraints

- C++17, no extensions (`CMAKE_CXX_EXTENSIONS OFF`)
- Qt 6.2+ (Widgets, Concurrent only)
- No new third-party dependencies
- Must compile with MinGW (static linking) and MSVC
- All core logic in `cc_core` (no Qt); GUI in `src/gui`
- Tests use the existing `CHECK`/`CHECK_EQ` framework in `tests/test_core.cpp`

## Review Focus

1. **Merge of a hunk at the boundary of the file** (last hunk, first hunk): applying "Use Left" on the last change block must not go out of bounds on the line vector; test added in Task 2.
2. **Empty file on one side** (file only in left or only in right): MergeWindow must handle the case where one path is empty, showing all lines as insertable/deletable; test added in Task 2.
3. **Binary files opened in merge view**: MergeWindow must refuse to merge binary files and show a message; handled in Task 4.
4. **Unsaved changes lost on close**: closing MergeWindow with pending changes must prompt; handled in Task 5.
5. **Re-diff after merge produces empty result**: after merging all changes to match left, the diff should show zero hunks and the status should say "Files are identical"; test added in Task 2.

---

### Task 1: MergeModel — in-memory merge data structure

**Files:**
- Create: `src/core/MergeModel.h`
- Create: `src/core/MergeModel.cpp`
- Modify: `CMakeLists.txt:34-41` (add to cc_core sources)
- Test: `tests/test_core.cpp` (add merge model tests)

**Interfaces:**
- Consumes: `cc::FileDiffResult`, `cc::TextFile`, `cc::TextLine`, `cc::diffTextFiles()`, `cc::CompareOptions`
- Produces:
  - `cc::MergeModel::MergeModel(FileDiffResult result, CompareOptions opts)`
  - `cc::MergeModel::applyLeft(int hunkIndex)` — replace right lines in hunk with left lines
  - `cc::MergeModel::applyRight(int hunkIndex)` — keep right lines (mark resolved)
  - `cc::MergeModel::applyLeftLine(int rowIndex)` — copy single line from left to right
  - `cc::MergeModel::undo()` — revert last apply
  - `cc::MergeModel::redo()` — redo last undone apply
  - `cc::MergeModel::canUndo() -> bool`
  - `cc::MergeModel::canRedo() -> bool`
  - `cc::MergeModel::currentRight() -> const TextFile&` — current merged state of right
  - `cc::MergeModel::currentDiff() -> const FileDiffResult&` — re-diffed result
  - `cc::MergeModel::unresolvedCount() -> int` — number of unresolved hunks
  - `cc::MergeModel::isResolved(int hunkIndex) -> bool`
  - `cc::MergeModel::writeRight(const fs::path& path) -> bool` — save merged file to disk
  - `cc::MergeModel::isDirty() -> bool` — true if any merge actions applied since last save

- [ ] **Step 1: Write failing tests for MergeModel**

Add to `tests/test_core.cpp`:

```cpp
static void testMergeModel() {
    // Setup: left has "a\nb\nc\n", right has "a\nB\nc\nd\n"
    // Expect: 2 hunks (b->B changed, d inserted)
    FileDiffResult r;
    r.left = textOf("a\nb\nc\n");
    r.right = textOf("a\nB\nc\nd\n");
    diffTextFiles(r, CompareOptions{});
    CHECK_EQ(r.hunkStarts.size(), std::size_t(2));

    MergeModel m(std::move(r), CompareOptions{});
    CHECK_EQ(m.unresolvedCount(), 2);
    CHECK(!m.isDirty());

    // Apply left on hunk 0: B -> b
    m.applyLeft(0);
    CHECK(m.isDirty());
    CHECK(m.isResolved(0));
    CHECK_EQ(m.unresolvedCount(), 1);
    CHECK_EQ(m.currentRight().lines[1].text, std::string("b"));

    // Undo
    m.undo();
    CHECK_EQ(m.currentRight().lines[1].text, std::string("B"));
    CHECK_EQ(m.unresolvedCount(), 2);

    // Redo
    m.redo();
    CHECK_EQ(m.currentRight().lines[1].text, std::string("b"));

    // Apply left on hunk 1 (delete the inserted "d"): right becomes "a\nb\nc\n"
    m.applyLeft(1);
    CHECK_EQ(m.unresolvedCount(), 0);
    CHECK_EQ(m.currentDiff().hunkStarts.size(), std::size_t(0));

    // Boundary: first/last hunk
    FileDiffResult r2;
    r2.left = textOf("X\nb\nc\n");
    r2.right = textOf("a\nb\nY\n");
    diffTextFiles(r2, CompareOptions{});
    MergeModel m2(std::move(r2), CompareOptions{});
    m2.applyLeft(0); // first hunk
    CHECK_EQ(m2.currentRight().lines[0].text, std::string("X"));
    m2.applyLeft(m2.currentDiff().hunkStarts.size() > 0 ? 1 : 0); // may have shifted

    // Empty right side
    FileDiffResult r3;
    r3.left = textOf("hello\n");
    r3.right = textOf("");
    diffTextFiles(r3, CompareOptions{});
    MergeModel m3(std::move(r3), CompareOptions{});
    CHECK(m3.unresolvedCount() > 0);
    m3.applyLeft(0);
    CHECK_EQ(m3.currentRight().lines.size(), std::size_t(1));
}
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `cd build && cmake .. -DCC_BUILD_GUI=OFF && cmake --build . && ./cc_tests`
Expected: compile error — `MergeModel` not defined

- [ ] **Step 3: Implement `MergeModel` in `src/core/MergeModel.h` and `src/core/MergeModel.cpp`**

The model holds the original `FileDiffResult`, a mutable copy of `right.lines`, and a stack of undo/redo actions. Each `applyLeft(hunkIndex)` replaces the lines in the right that correspond to the hunk with the left lines, then calls `diffTextFiles` to recompute the diff. The undo stack stores snapshots of the right lines before each action. `writeRight` reconstructs the file bytes from lines (preserving original EOL style) and writes to disk.

- [ ] **Step 4: Add MergeModel sources to CMakeLists.txt cc_core library**

Add `src/core/MergeModel.h` and `src/core/MergeModel.cpp` to the `cc_core` STATIC library sources.

- [ ] **Step 5: Register the test function in `main()` of `tests/test_core.cpp`**

Add `testMergeModel();` before the final check.

- [ ] **Step 6: Run tests to verify they pass**

Run: `cd build && cmake --build . && ./cc_tests`
Expected: All checks passed

- [ ] **Step 7: Commit**

```bash
git add src/core/MergeModel.h src/core/MergeModel.cpp CMakeLists.txt tests/test_core.cpp
git commit -m "feat: add MergeModel for in-memory merge with undo/redo"
```

---

### Task 2: MergePane — editable diff pane for the right side

**Files:**
- Create: `src/gui/MergePane.h`
- Create: `src/gui/MergePane.cpp`
- Modify: `CMakeLists.txt:70-80` (add to GUI_SOURCES)

**Interfaces:**
- Consumes: `DiffPane` (extends or reuses pattern), `Theme`, `cc::FileDiffResult`, `cc::MergeModel`
- Produces:
  - `MergePane` — a widget that displays one side of a merge view. Left pane is read-only (identical to DiffPane). Right pane adds per-hunk action buttons in the gutter: arrow buttons for "Use Left" / "Use Right".
  - `MergePane::setMergeMode(bool enabled)` — when true, shows merge action buttons in gutter
  - `MergePane::setHunkRanges(QVector<QPair<int,int>> ranges)` — row ranges of unresolved hunks
  - Signal: `MergePane::hunkAction(int hunkIndex, bool useLeft)` — emitted when a gutter button is clicked

- [ ] **Step 1: Create `MergePane` class that extends `DiffPane`**

`MergePane` inherits `DiffPane` and adds merge-specific gutter painting: for each unresolved hunk's first row, draw a small arrow icon (◄ for "use left" on right pane, ► for "use right" on left pane). Override `paintGutter` to add these markers. The arrow is clickable — detect clicks in `mousePressEvent` on the gutter area.

- [ ] **Step 2: Add MergePane sources to CMakeLists.txt GUI_SOURCES**

- [ ] **Step 3: Build to verify compilation**

Run: `cd build && cmake .. && cmake --build .`
Expected: compiles without error

- [ ] **Step 4: Commit**

```bash
git add src/gui/MergePane.h src/gui/MergePane.cpp CMakeLists.txt
git commit -m "feat: add MergePane with per-hunk action buttons in gutter"
```

---

### Task 3: MergeView — the merge comparison widget

**Files:**
- Create: `src/gui/MergeView.h`
- Create: `src/gui/MergeView.cpp`
- Modify: `CMakeLists.txt:70-80` (add to GUI_SOURCES)

**Interfaces:**
- Consumes: `MergePane`, `OverviewBar`, `cc::MergeModel`, `cc::FileDiffResult`, `Theme`
- Produces:
  - `MergeView` — QWidget containing left MergePane (read-only), right MergePane (merge target), OverviewBar, and header labels. Similar layout to `DiffView` but wired to `MergeModel`.
  - `MergeView::loadFiles(const QString& leftPath, const QString& rightPath, const cc::CompareOptions& opts)`
  - `MergeView::model() -> cc::MergeModel*`
  - `MergeView::save() -> bool` — delegates to MergeModel::writeRight
  - `MergeView::saveAs(const QString& path) -> bool`
  - Signal: `MergeView::dirtyChanged(bool dirty)`
  - Signal: `MergeView::statusChanged(const QString& text)`

- [ ] **Step 1: Create `MergeView` with the same layout pattern as `DiffView`**

Two `MergePane` instances, an `OverviewBar`, and header labels. The left pane is read-only. The right pane has merge mode enabled. Connect `MergePane::hunkAction` signals to `MergeModel::applyLeft` / `applyRight`. After each action, re-render both panes from `MergeModel::currentDiff()`. Connect scroll bars for synchronized scrolling (same pattern as `DiffView`).

- [ ] **Step 2: Add MergeView sources to CMakeLists.txt GUI_SOURCES**

- [ ] **Step 3: Build to verify compilation**

Run: `cd build && cmake .. && cmake --build .`
Expected: compiles without error

- [ ] **Step 4: Commit**

```bash
git add src/gui/MergeView.h src/gui/MergeView.cpp CMakeLists.txt
git commit -m "feat: add MergeView widget with synchronized panes and merge actions"
```

---

### Task 4: MergeWindow — the top-level merge window

**Files:**
- Create: `src/gui/MergeWindow.h`
- Create: `src/gui/MergeWindow.cpp`
- Modify: `CMakeLists.txt:70-80` (add to GUI_SOURCES)

**Interfaces:**
- Consumes: `MergeView`, `cc::MergeModel`, `Theme`
- Produces:
  - `MergeWindow` — QMainWindow with toolbar (Save, Undo, Redo, Prev/Next change, Use Left All, Use Right All), status bar, and central `MergeView`
  - `MergeWindow::MergeWindow(const QString& leftPath, const QString& rightPath, const cc::CompareOptions& opts, QWidget* parent)`
  - Keyboard shortcuts: Ctrl+S (save), Ctrl+Z (undo), Ctrl+Shift+Z (redo), F7/Shift+F7 (next/prev change), Alt+Left (use left for current hunk), Alt+Right (use right for current hunk)

- [ ] **Step 1: Create `MergeWindow` with toolbar and status bar**

Toolbar actions: Save (Ctrl+S), Save As, separator, Undo (Ctrl+Z), Redo (Ctrl+Shift+Z), separator, Prev Change (Shift+F7), Next Change (F7), separator, Use Left (Alt+Left), Use Right (Alt+Right). Status bar shows: unresolved hunk count, "+N -N lines" summary, dirty indicator. Connect actions to MergeView/MergeModel methods.

- [ ] **Step 2: Handle binary files — show a message and disable merge actions**

When `MergeView::loadFiles` detects binary files (from `FileDiffResult`), show a banner "Binary files cannot be merged" and disable all merge actions.

- [ ] **Step 3: Handle close with unsaved changes**

Override `closeEvent`: if `MergeModel::isDirty()`, show QMessageBox::question with Save/Discard/Cancel. Save triggers save, Discard closes, Cancel aborts close.

- [ ] **Step 4: Add MergeWindow sources to CMakeLists.txt GUI_SOURCES**

- [ ] **Step 5: Build and manually verify the window opens (temporarily add a test launch)**

Add a temporary call in `main.cpp` to open `MergeWindow` with two test files. Verify it compiles and the window layout looks correct. Remove the temporary call after verification.

- [ ] **Step 6: Commit**

```bash
git add src/gui/MergeWindow.h src/gui/MergeWindow.cpp CMakeLists.txt
git commit -m "feat: add MergeWindow with toolbar, save, undo/redo, and close guard"
```

---

### Task 5: Wire MergeWindow into MainWindow

**Files:**
- Modify: `src/gui/MainWindow.h` (add method declaration)
- Modify: `src/gui/MainWindow.cpp` (add context menu action and method)

**Interfaces:**
- Consumes: `MergeWindow`, `MainWindow::showContextMenu`, `MainWindow::onCurrentChanged`, `cc::Entry`, `cc::CompareOptions`
- Produces:
  - New context menu action "Open in Merge View" in `showContextMenu()` — enabled for modified non-binary files that exist on both sides
  - `MainWindow::openInMerge(const QString& leftPath, const QString& rightPath)` — creates and shows a new `MergeWindow`

- [ ] **Step 1: Add "Open in Merge View" to the context menu in `showContextMenu()`**

After the existing "Open right" action and before the separator, add "Open in Merge View". Enable it only when: `e.inLeft && e.inRight && !e.isDir && e.status == EntryStatus::Modified`. Connect it to open a `MergeWindow` with the left and right full paths and the current `CompareOptions`.

- [ ] **Step 2: Add `#include "MergeWindow.h"` to MainWindow.cpp**

- [ ] **Step 3: Implement `openInMerge`**

Create a `new MergeWindow(leftPath, rightPath, currentOptions(), this)` and call `show()`. The MergeWindow is parented to MainWindow but is an independent window (QMainWindow behavior).

- [ ] **Step 4: Add double-click on a modified file to also offer merge (optional keyboard shortcut)**

Add an action "Merge" to the toolbar or menu bar (Edit menu or similar) with shortcut Ctrl+M, that opens the currently selected modified file in merge view.

- [ ] **Step 5: Build and test the full flow**

Run: `cd build && cmake .. && cmake --build .`
Launch CodeCompare, compare two folders, right-click a modified file, verify "Open in Merge View" appears and opens the MergeWindow.

- [ ] **Step 6: Commit**

```bash
git add src/gui/MainWindow.h src/gui/MainWindow.cpp
git commit -m "feat: wire MergeWindow into MainWindow via context menu and Ctrl+M"
```

---

### Task 6: End-to-end merge test

**Files:**
- Modify: `tests/test_core.cpp` (add end-to-end merge-and-save test)

**Interfaces:**
- Consumes: `cc::MergeModel`, `cc::diffFiles`, `cc::compareFolders`

- [ ] **Step 1: Write an end-to-end test that merges and saves**

```cpp
static void testMergeSave() {
    // Create two temp files, merge hunk 0 from left, save, verify on-disk result
    fs::path root = fs::temp_directory_path() / ("cc_merge_test_" + std::to_string(std::random_device{}()));
    fs::create_directories(root);
    writeFile(root / "left.txt", "a\nb\nc\n");
    writeFile(root / "right.txt", "a\nB\nc\n");

    FileDiffResult r = diffFiles(root / "left.txt", root / "right.txt", CompareOptions{});
    MergeModel m(std::move(r), CompareOptions{});
    m.applyLeft(0);

    fs::path out = root / "merged.txt";
    CHECK(m.writeRight(out));

    // Read back and verify
    std::string content, err;
    CHECK(readAllBytes(out, content, err));
    CHECK_EQ(content, std::string("a\nb\nc\n"));

    // Clean up
    std::error_code ec;
    fs::remove_all(root, ec);
}
```

- [ ] **Step 2: Register `testMergeSave()` in main()**

- [ ] **Step 3: Run all tests**

Run: `cd build && cmake --build . && ./cc_tests`
Expected: All checks passed

- [ ] **Step 4: Commit**

```bash
git add tests/test_core.cpp
git commit -m "test: add end-to-end merge save test"
```

---

### Task 7: Update README and version

**Files:**
- Modify: `README.md` (update features, add merge section)
- Modify: `CMakeLists.txt:3` (bump version to 0.2.0)

**Interfaces:**
- Consumes: none
- Produces: Updated documentation

- [ ] **Step 1: Bump version to 0.2.0 in CMakeLists.txt**

Change `VERSION 0.1.1` to `VERSION 0.2.0`.

- [ ] **Step 2: Update README.md**

- Remove "Version 0.1 is view-only" note
- Add a "Merge" section under Features describing: separate merge window, copy block left/right, copy single line, Use Left / Use Right per hunk, undo/redo, save merged file
- Add merge keyboard shortcuts to the shortcuts table: Ctrl+M (open merge), Ctrl+S (save), Ctrl+Z/Ctrl+Shift+Z (undo/redo), Alt+Left/Alt+Right (use left/right)

- [ ] **Step 3: Build to verify version propagates**

Run: `cd build && cmake .. && cmake --build .`

- [ ] **Step 4: Commit**

```bash
git add README.md CMakeLists.txt
git commit -m "docs: update README for merge features, bump to v0.2.0"
```
