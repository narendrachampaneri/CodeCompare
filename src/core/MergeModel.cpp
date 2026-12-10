#include "MergeModel.h"
#include "Diff.h"
#include "TextDecode.h"

#include <fstream>

namespace cc {

MergeModel::MergeModel(FileDiffResult result, CompareOptions opts)
    : left_(std::move(result.left)), right_(std::move(result.right)), opts_(std::move(opts)) {
    diff_.left = left_;
    diff_.right = right_;
    diffTextFiles(diff_, opts_);
    resolved_.assign(diff_.hunkStarts.size(), false);
}

void MergeModel::rediff() {
    diff_ = FileDiffResult{};
    diff_.left = left_;
    diff_.right = right_;
    diffTextFiles(diff_, opts_);

    // Rebuild resolved_ for the new hunk count — after a merge the hunks may
    // have shifted or disappeared entirely. All new hunks start unresolved.
    resolved_.assign(diff_.hunkStarts.size(), false);
}

void MergeModel::applyLeft(int hunkIndex) {
    if (hunkIndex < 0 || hunkIndex >= static_cast<int>(diff_.hunkStarts.size()))
        return;
    if (isResolved(hunkIndex))
        return;

    // Save snapshot for undo
    undoStack_.push_back({right_.lines, resolved_});
    redoStack_.clear();

    const int start = diff_.hunkStarts[static_cast<std::size_t>(hunkIndex)];
    int end = start;
    const int nRows = static_cast<int>(diff_.rows.size());
    while (end + 1 < nRows && diff_.rows[static_cast<std::size_t>(end + 1)].kind != RowKind::Equal)
        ++end;

    // Collect left lines and right line indices for this hunk
    std::vector<TextLine> leftLines;
    int rightFirst = -1, rightLast = -1;
    for (int r = start; r <= end; ++r) {
        const DiffRow& row = diff_.rows[static_cast<std::size_t>(r)];
        if (row.left >= 0)
            leftLines.push_back(left_.lines[static_cast<std::size_t>(row.left)]);
        if (row.right >= 0) {
            if (rightFirst < 0) rightFirst = row.right;
            rightLast = row.right;
        }
    }

    // Replace right lines
    auto& lines = right_.lines;
    if (rightFirst >= 0) {
        auto it = lines.begin() + rightFirst;
        auto itEnd = lines.begin() + rightLast + 1;
        it = lines.erase(it, itEnd);
        lines.insert(it, leftLines.begin(), leftLines.end());
    } else {
        // All rows are deletions from left (right has gaps). Insert left lines
        // at the position just after the last equal line before the hunk.
        int insertPos = 0;
        for (int r = start - 1; r >= 0; --r) {
            if (diff_.rows[static_cast<std::size_t>(r)].right >= 0) {
                insertPos = diff_.rows[static_cast<std::size_t>(r)].right + 1;
                break;
            }
        }
        lines.insert(lines.begin() + insertPos, leftLines.begin(), leftLines.end());
    }

    dirty_ = true;
    rediff();
}

void MergeModel::applyRight(int hunkIndex) {
    if (hunkIndex < 0 || hunkIndex >= static_cast<int>(diff_.hunkStarts.size()))
        return;
    if (isResolved(hunkIndex))
        return;

    undoStack_.push_back({right_.lines, resolved_});
    redoStack_.clear();

    resolved_[static_cast<std::size_t>(hunkIndex)] = true;
    dirty_ = true;
}

void MergeModel::applyLeftLine(int rowIndex) {
    if (rowIndex < 0 || rowIndex >= static_cast<int>(diff_.rows.size()))
        return;
    const DiffRow& row = diff_.rows[static_cast<std::size_t>(rowIndex)];
    if (row.left < 0 || row.kind == RowKind::Equal)
        return;

    undoStack_.push_back({right_.lines, resolved_});
    redoStack_.clear();

    const TextLine& leftLine = left_.lines[static_cast<std::size_t>(row.left)];
    if (row.right >= 0) {
        right_.lines[static_cast<std::size_t>(row.right)] = leftLine;
    } else {
        int insertPos = 0;
        for (int r = rowIndex - 1; r >= 0; --r) {
            if (diff_.rows[static_cast<std::size_t>(r)].right >= 0) {
                insertPos = diff_.rows[static_cast<std::size_t>(r)].right + 1;
                break;
            }
        }
        right_.lines.insert(right_.lines.begin() + insertPos, leftLine);
    }

    dirty_ = true;
    rediff();
}

void MergeModel::undo() {
    if (undoStack_.empty()) return;
    redoStack_.push_back({right_.lines, resolved_});
    auto savedResolved = std::move(undoStack_.back().resolved);
    right_.lines = std::move(undoStack_.back().lines);
    undoStack_.pop_back();
    dirty_ = !undoStack_.empty();
    rediff();
    resolved_ = std::move(savedResolved);
}

void MergeModel::redo() {
    if (redoStack_.empty()) return;
    undoStack_.push_back({right_.lines, resolved_});
    auto savedResolved = std::move(redoStack_.back().resolved);
    right_.lines = std::move(redoStack_.back().lines);
    redoStack_.pop_back();
    dirty_ = true;
    rediff();
    resolved_ = std::move(savedResolved);
}

bool MergeModel::canUndo() const { return !undoStack_.empty(); }
bool MergeModel::canRedo() const { return !redoStack_.empty(); }

int MergeModel::unresolvedCount() const {
    int count = 0;
    for (std::size_t i = 0; i < resolved_.size(); ++i)
        if (!resolved_[i]) ++count;
    return count;
}

bool MergeModel::isResolved(int hunkIndex) const {
    if (hunkIndex < 0 || hunkIndex >= static_cast<int>(resolved_.size()))
        return false;
    return resolved_[static_cast<std::size_t>(hunkIndex)];
}

bool MergeModel::writeRight(const fs::path& path) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    for (const TextLine& line : right_.lines) {
        out << line.text;
        switch (line.eol) {
        case Eol::LF: out << '\n'; break;
        case Eol::CRLF: out << "\r\n"; break;
        case Eol::CR: out << '\r'; break;
        case Eol::None: break;
        }
    }
    if (out.good()) {
        dirty_ = false;
        return true;
    }
    return false;
}

} // namespace cc
