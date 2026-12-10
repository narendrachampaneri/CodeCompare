#include "ThreeWayDiff.h"
#include "Diff.h"
#include "TextDecode.h"

#include <unordered_map>

namespace cc {

namespace {

struct AlignedPair { int base; int side; }; // -1 = gap

std::vector<AlignedPair> align(const TextFile& base, const TextFile& side, const CompareOptions& opt) {
    std::unordered_map<std::string, int> ids;
    auto intern = [&](const TextFile& tf) {
        std::vector<int> seq;
        seq.reserve(tf.lines.size());
        for (auto& l : tf.lines) {
            auto it = ids.emplace(cc::lineKey(l, opt), static_cast<int>(ids.size())).first;
            seq.push_back(it->second);
        }
        return seq;
    };
    auto a = intern(base);
    auto b = intern(side);
    auto ops = diffSequences(a, b, opt.algorithm);

    std::vector<AlignedPair> out;
    out.reserve(ops.size());
    for (auto& op : ops) {
        AlignedPair p;
        p.base = (op.type == OpType::Insert) ? -1 : op.a;
        p.side = (op.type == OpType::Delete) ? -1 : op.b;
        out.push_back(p);
    }
    return out;
}

} // anonymous namespace

ThreeWayResult threeWayDiff(const fs::path& basePath, const fs::path& leftPath,
                             const fs::path& rightPath, const CompareOptions& opt) {
    ThreeWayResult r;
    r.base = loadTextFile(basePath, opt.maxTextDiffBytes);
    r.left = loadTextFile(leftPath, opt.maxTextDiffBytes);
    r.right = loadTextFile(rightPath, opt.maxTextDiffBytes);

    if (!r.base.ok || !r.left.ok || !r.right.ok) {
        r.message = "Cannot read one or more files for three-way comparison.";
        return r;
    }
    if (r.base.binary || r.left.binary || r.right.binary) {
        r.message = "Three-way comparison is not available for binary files.";
        return r;
    }

    // Diff base↔left and base↔right.
    auto alignL = align(r.base, r.left, opt);
    auto alignR = align(r.base, r.right, opt);

    // Walk both alignments in parallel, keyed on base line.
    std::size_t li = 0, ri = 0;
    int baseNext = 0;
    int bn = static_cast<int>(r.base.lines.size());

    auto advanceToBase = [&](std::vector<AlignedPair>& al, std::size_t& idx, int baseLine,
                              std::vector<int>& insertions) {
        while (idx < al.size()) {
            if (al[idx].base >= 0 && al[idx].base >= baseLine) break;
            if (al[idx].base < 0 && al[idx].side >= 0)
                insertions.push_back(al[idx].side);
            ++idx;
        }
    };

    while (baseNext <= bn || li < alignL.size() || ri < alignR.size()) {
        // Collect insertions before this base line.
        std::vector<int> leftIns, rightIns;
        advanceToBase(alignL, li, baseNext, leftIns);
        advanceToBase(alignR, ri, baseNext, rightIns);

        // Emit insertions.
        if (!leftIns.empty() || !rightIns.empty()) {
            if (leftIns.empty()) {
                for (int j : rightIns) {
                    ThreeWayRow row;
                    row.kind = ThreeWayKind::RightChanged;
                    row.right = j;
                    r.rows.push_back(row);
                }
            } else if (rightIns.empty()) {
                for (int j : leftIns) {
                    ThreeWayRow row;
                    row.kind = ThreeWayKind::LeftChanged;
                    row.left = j;
                    r.rows.push_back(row);
                }
            } else if ([&]() {
                           if (leftIns.size() != rightIns.size()) return false;
                           for (std::size_t k = 0; k < leftIns.size(); ++k) {
                               if (r.left.lines[static_cast<std::size_t>(leftIns[k])].text !=
                                   r.right.lines[static_cast<std::size_t>(rightIns[k])].text)
                                   return false;
                           }
                           return true;
                       }()) {
                for (int j : leftIns) {
                    ThreeWayRow row;
                    row.kind = ThreeWayKind::BothChanged;
                    row.left = j;
                    r.rows.push_back(row);
                    ++r.autoMerged;
                }
            } else {
                for (int j : leftIns) {
                    ThreeWayRow row;
                    row.kind = ThreeWayKind::Conflict;
                    row.left = j;
                    r.rows.push_back(row);
                }
                for (int j : rightIns) {
                    ThreeWayRow row;
                    row.kind = ThreeWayKind::Conflict;
                    row.right = j;
                    r.rows.push_back(row);
                }
                ++r.conflicts;
            }
        }

        if (baseNext >= bn) break;

        // Now handle the base line itself.
        int leftLine = -1, rightLine = -1;
        bool leftDel = true, rightDel = true;
        if (li < alignL.size() && alignL[li].base == baseNext) {
            leftLine = alignL[li].side;
            leftDel = (leftLine < 0);
            ++li;
        }
        if (ri < alignR.size() && alignR[ri].base == baseNext) {
            rightLine = alignR[ri].side;
            rightDel = (rightLine < 0);
            ++ri;
        }

        ThreeWayRow row;
        row.base = baseNext;
        row.left = leftLine;
        row.right = rightLine;

        bool leftSame = !leftDel && leftLine >= 0 &&
            r.left.lines[static_cast<std::size_t>(leftLine)].text == r.base.lines[static_cast<std::size_t>(baseNext)].text;
        bool rightSame = !rightDel && rightLine >= 0 &&
            r.right.lines[static_cast<std::size_t>(rightLine)].text == r.base.lines[static_cast<std::size_t>(baseNext)].text;

        if (leftSame && rightSame) {
            row.kind = ThreeWayKind::Equal;
        } else if (leftDel && rightDel) {
            row.kind = ThreeWayKind::BothChanged;
            ++r.autoMerged;
        } else if (leftDel && rightSame) {
            row.kind = ThreeWayKind::LeftChanged;
        } else if (rightDel && leftSame) {
            row.kind = ThreeWayKind::RightChanged;
        } else if (leftSame && !rightSame) {
            row.kind = ThreeWayKind::RightChanged;
        } else if (rightSame && !leftSame) {
            row.kind = ThreeWayKind::LeftChanged;
        } else {
            // Both changed.
            if (leftLine >= 0 && rightLine >= 0 &&
                r.left.lines[static_cast<std::size_t>(leftLine)].text ==
                r.right.lines[static_cast<std::size_t>(rightLine)].text) {
                row.kind = ThreeWayKind::BothChanged;
                ++r.autoMerged;
            } else {
                row.kind = ThreeWayKind::Conflict;
                ++r.conflicts;
            }
        }
        r.rows.push_back(row);
        ++baseNext;
    }

    return r;
}

std::string threeWayMerge(const ThreeWayResult& r) {
    std::string out;

    auto emitLine = [&](const TextFile& tf, int idx) {
        if (idx < 0) return;
        out += tf.lines[static_cast<std::size_t>(idx)].text;
        out += '\n';
    };

    const std::size_t n = r.rows.size();
    std::size_t i = 0;
    while (i < n) {
        auto& row = r.rows[i];
        if (row.kind != ThreeWayKind::Conflict) {
            switch (row.kind) {
                case ThreeWayKind::Equal:
                    emitLine(r.base, row.base);
                    break;
                case ThreeWayKind::LeftChanged:
                    if (row.left >= 0) emitLine(r.left, row.left);
                    break;
                case ThreeWayKind::RightChanged:
                    if (row.right >= 0) emitLine(r.right, row.right);
                    break;
                case ThreeWayKind::BothChanged:
                    if (row.left >= 0) emitLine(r.left, row.left);
                    else if (row.right >= 0) emitLine(r.right, row.right);
                    break;
                default:
                    break;
            }
            ++i;
        } else {
            // Collect consecutive conflict rows.
            std::size_t start = i;
            while (i < n && r.rows[i].kind == ThreeWayKind::Conflict) ++i;
            out += "<<<<<<< LEFT\n";
            for (std::size_t k = start; k < i; ++k)
                if (r.rows[k].left >= 0) emitLine(r.left, r.rows[k].left);
            out += "=======\n";
            for (std::size_t k = start; k < i; ++k)
                if (r.rows[k].right >= 0) emitLine(r.right, r.rows[k].right);
            out += ">>>>>>> RIGHT\n";
        }
    }
    return out;
}

} // namespace cc
