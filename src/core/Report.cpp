#include "Report.h"

#include <algorithm>
#include <cstdio>

namespace cc {

namespace {

std::string range(int start, int count) {
    if (count == 1) return std::to_string(start);
    return std::to_string(start) + "," + std::to_string(count);
}

void emitLine(std::string& out, char prefix, const TextLine& l) {
    out += prefix;
    out += l.text;
    out += '\n';
    if (l.eol == Eol::None) out += "\\ No newline at end of file\n";
}

} // namespace

std::string unifiedDiff(const FileDiffResult& r, const std::string& leftLabel,
                        const std::string& rightLabel, int context) {
    std::string out;
    if (r.hunkStarts.empty()) return out;
    out += "--- " + leftLabel + "\n";
    out += "+++ " + rightLabel + "\n";

    const int nRows = static_cast<int>(r.rows.size());
    // Number of left/right lines before each row.
    std::vector<int> lb(static_cast<std::size_t>(nRows) + 1, 0), rb(static_cast<std::size_t>(nRows) + 1, 0);
    for (int i = 0; i < nRows; ++i) {
        lb[i + 1] = lb[i] + (r.rows[i].left >= 0 ? 1 : 0);
        rb[i + 1] = rb[i] + (r.rows[i].right >= 0 ? 1 : 0);
    }

    // Change blocks: [start, end) row ranges.
    std::vector<std::pair<int, int>> blocks;
    for (int s : r.hunkStarts) {
        int e = s;
        while (e < nRows && r.rows[e].kind != RowKind::Equal) ++e;
        blocks.emplace_back(s, e);
    }

    std::size_t bi = 0;
    while (bi < blocks.size()) {
        std::size_t bj = bi;
        while (bj + 1 < blocks.size() && blocks[bj + 1].first - blocks[bj].second <= 2 * context) ++bj;
        const int gs = std::max(0, blocks[bi].first - context);
        const int ge = std::min(nRows, blocks[bj].second + context);

        const int lc = lb[ge] - lb[gs];
        const int rc = rb[ge] - rb[gs];
        const int ls = lc > 0 ? lb[gs] + 1 : lb[gs];
        const int rs = rc > 0 ? rb[gs] + 1 : rb[gs];
        out += "@@ -" + range(ls, lc) + " +" + range(rs, rc) + " @@\n";

        int i = gs;
        while (i < ge) {
            if (r.rows[i].kind == RowKind::Equal) {
                emitLine(out, ' ', r.left.lines[static_cast<std::size_t>(r.rows[i].left)]);
                ++i;
                continue;
            }
            int e = i;
            while (e < ge && r.rows[e].kind != RowKind::Equal) ++e;
            for (int k = i; k < e; ++k)
                if (r.rows[k].left >= 0) emitLine(out, '-', r.left.lines[static_cast<std::size_t>(r.rows[k].left)]);
            for (int k = i; k < e; ++k)
                if (r.rows[k].right >= 0) emitLine(out, '+', r.right.lines[static_cast<std::size_t>(r.rows[k].right)]);
            i = e;
        }
        bi = bj + 1;
    }
    return out;
}

std::string summaryLine(const CompareSummary& s) {
    std::string out = std::to_string(s.files) + " files, " + std::to_string(s.folders) + " folders: ";
    out += std::to_string(s.modified) + " modified, ";
    out += std::to_string(s.onlyRight) + " added (only right), ";
    out += std::to_string(s.onlyLeft) + " deleted (only left), ";
    out += std::to_string(s.identical) + " identical";
    if (s.equivalent) out += ", " + std::to_string(s.equivalent) + " same after ignore rules";
    if (s.typeMismatch) out += ", " + std::to_string(s.typeMismatch) + " file/folder conflicts";
    if (s.errors) out += ", " + std::to_string(s.errors) + " errors";
    char buf[64];
    std::snprintf(buf, sizeof(buf), " (%.2f s)", s.seconds);
    out += buf;
    return out;
}

namespace {

std::string htmlEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c; break;
        }
    }
    return out;
}

std::string spanLine(const std::string& text, const std::vector<Span>& spans, const char* hlClass) {
    if (spans.empty()) return htmlEscape(text);
    std::string out;
    int prev = 0;
    for (auto& sp : spans) {
        if (sp.begin > prev) out += htmlEscape(text.substr(static_cast<std::size_t>(prev),
                                                            static_cast<std::size_t>(sp.begin - prev)));
        out += "<span class=\"";
        out += hlClass;
        out += "\">";
        out += htmlEscape(text.substr(static_cast<std::size_t>(sp.begin),
                                       static_cast<std::size_t>(sp.end - sp.begin)));
        out += "</span>";
        prev = sp.end;
    }
    if (prev < static_cast<int>(text.size()))
        out += htmlEscape(text.substr(static_cast<std::size_t>(prev)));
    return out;
}

} // anonymous namespace

std::string htmlReport(const FileDiffResult& r, const std::string& leftLabel,
                       const std::string& rightLabel) {
    std::string h;
    h += "<!DOCTYPE html>\n<html><head><meta charset=\"UTF-8\">\n";
    h += "<title>CodeCompare: " + htmlEscape(leftLabel) + " vs " + htmlEscape(rightLabel) + "</title>\n";
    h += "<style>\n";
    h += "body{font-family:monospace;font-size:13px;margin:0;background:#fff;color:#222}\n";
    h += "table{border-collapse:collapse;width:100%}\n";
    h += "td{padding:1px 6px;vertical-align:top;white-space:pre-wrap;word-break:break-all}\n";
    h += ".ln{color:#888;text-align:right;width:1%;user-select:none;border-right:1px solid #ddd}\n";
    h += ".eq{background:#fff}\n";
    h += ".del{background:#fdd}\n";
    h += ".ins{background:#dfd}\n";
    h += ".chg-l{background:#fdd}\n";
    h += ".chg-r{background:#dfd}\n";
    h += ".hl-del{background:#f99}\n";
    h += ".hl-ins{background:#6d6}\n";
    h += ".gap{background:#f5f5f5}\n";
    h += "h2{padding:8px;margin:0;background:#eee;font-size:14px}\n";
    h += ".sep{border-right:2px solid #ccc}\n";
    h += "</style>\n</head><body>\n";
    h += "<h2>" + htmlEscape(leftLabel) + " &harr; " + htmlEscape(rightLabel) + "</h2>\n";
    h += "<table>\n";

    for (auto& row : r.rows) {
        h += "<tr>";
        auto leftLine = row.left >= 0 ? std::to_string(row.left + 1) : "";
        auto rightLine = row.right >= 0 ? std::to_string(row.right + 1) : "";

        const char* cls = "eq";
        if (row.kind == RowKind::Deleted) cls = "del";
        else if (row.kind == RowKind::Inserted) cls = "ins";
        else if (row.kind == RowKind::Changed) cls = "chg";

        std::string leftText, rightText;
        if (row.left >= 0) {
            auto& line = r.left.lines[static_cast<std::size_t>(row.left)].text;
            leftText = (row.kind == RowKind::Changed)
                ? spanLine(line, row.leftSpans, "hl-del") : htmlEscape(line);
        }
        if (row.right >= 0) {
            auto& line = r.right.lines[static_cast<std::size_t>(row.right)].text;
            rightText = (row.kind == RowKind::Changed)
                ? spanLine(line, row.rightSpans, "hl-ins") : htmlEscape(line);
        }

        const char* lcls = (row.kind == RowKind::Changed) ? "chg-l" : cls;
        const char* rcls = (row.kind == RowKind::Changed) ? "chg-r" : cls;
        const char* gapcls = "gap";

        h += "<td class=\"ln\">" + leftLine + "</td>";
        h += "<td class=\"" + std::string(row.left >= 0 ? lcls : gapcls) + " sep\">" + leftText + "</td>";
        h += "<td class=\"ln\">" + rightLine + "</td>";
        h += "<td class=\"" + std::string(row.right >= 0 ? rcls : gapcls) + "\">" + rightText + "</td>";
        h += "</tr>\n";
    }

    h += "</table>\n";
    h += "<p style=\"padding:8px;color:#888\">Generated by CodeCompare &mdash; ";
    h += std::to_string(r.linesRemoved) + " removed, " + std::to_string(r.linesAdded) + " added</p>\n";
    h += "</body></html>\n";
    return h;
}

} // namespace cc
