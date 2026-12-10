#pragma once

#include "Types.h"

#include <string>
#include <vector>

namespace cc {

enum class ThreeWayKind {
    Equal,          // all three agree
    LeftChanged,    // only left differs from base
    RightChanged,   // only right differs from base
    BothChanged,    // both sides changed identically (auto-merged)
    Conflict        // both sides changed differently
};

struct ThreeWayRow {
    ThreeWayKind kind = ThreeWayKind::Equal;
    int base = -1;    // 0-based line in base file, -1 = gap
    int left = -1;    // 0-based line in left file, -1 = gap
    int right = -1;   // 0-based line in right file, -1 = gap
};

struct ThreeWayResult {
    TextFile base;
    TextFile left;
    TextFile right;
    std::vector<ThreeWayRow> rows;
    int conflicts = 0;
    int autoMerged = 0;
    std::string message;
};

ThreeWayResult threeWayDiff(const fs::path& basePath, const fs::path& leftPath,
                             const fs::path& rightPath, const CompareOptions& opt);

// Produce a merged text from a three-way result.
// Conflict markers are inserted for Conflict regions.
std::string threeWayMerge(const ThreeWayResult& r);

} // namespace cc
