# CodeCompare Enhancement: Merge Window & Copy Actions

**Intent:** Turn CodeCompare from view-only into a compare-and-merge tool. Merge and compare are separate windows.

**Why:** The README promises merge as the next step. Users need to act on differences, not just view them.

**Non-goals:** Git integration, internet features, three-way merge (future phase).

**Constraints:** C++17, Qt6, no new dependencies beyond Qt. Standalone exe via MinGW static linking. Windows-first but portable code.

## Approaches Considered

1. **Merge-first (chosen)** — Build MergeWindow and copy actions first, then viewing polish. Merge is the structural change; viewing enhancements layer on cleanly after.
2. **Viewing-first** — Rejected: merge needs editable panes, which would require reworking read-only view code.
3. **Interleaved** — Rejected: too many things in flight for step-by-step execution.

## What Gets Built

- New `MergeWindow` class (QMainWindow, separate from `MainWindow`)
- "Open in Merge View" action from compare tree context menu
- Copy block: left-to-right, right-to-left per change block
- Copy single line
- Editable right pane (merge target)
- Save merged file (Ctrl+S), Save As
- Undo/redo (QUndoStack)
- "Use Left" / "Use Right" per hunk
- Unsaved-changes guard on close
- Keyboard shortcuts for merge actions

## Architecture

- `MergeWindow` is a new `QMainWindow`, not a mode of `MainWindow`
- Merge operates on an in-memory copy of the right file; originals untouched until Save
- Reuses `cc_core` diff engine for initial diff and re-diff after merges
- New `MergePane` extends the read-only `DiffPane` concept but supports editing on the right side
- Left pane remains read-only (source of truth)
- After each merge action, the diff is recomputed to update highlights
