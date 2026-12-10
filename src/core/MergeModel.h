#pragma once

#include "Types.h"

#include <filesystem>
#include <string>
#include <vector>

namespace cc {

class MergeModel {
public:
    MergeModel(FileDiffResult result, CompareOptions opts);

    void applyLeft(int hunkIndex);
    void applyRight(int hunkIndex);
    void applyLeftLine(int rowIndex);

    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;

    const TextFile& currentRight() const { return right_; }
    const FileDiffResult& currentDiff() const { return diff_; }
    int unresolvedCount() const;
    bool isResolved(int hunkIndex) const;
    bool isDirty() const { return dirty_; }

    bool writeRight(const fs::path& path) const;

private:
    void rediff();

    TextFile left_;
    TextFile right_;
    CompareOptions opts_;
    FileDiffResult diff_;

    struct Snapshot {
        std::vector<TextLine> lines;
        std::vector<bool> resolved;
    };

    std::vector<Snapshot> undoStack_;
    std::vector<Snapshot> redoStack_;
    std::vector<bool> resolved_;
    bool dirty_ = false;
};

} // namespace cc
