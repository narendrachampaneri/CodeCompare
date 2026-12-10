#include "RecentHistory.h"

RecentHistory& RecentHistory::instance() {
    static RecentHistory inst;
    return inst;
}

RecentHistory::RecentHistory() { load(); }

void RecentHistory::add(const QString& left, const QString& right, bool isFolder) {
    // Remove duplicate if present.
    for (int i = 0; i < entries_.size(); ++i) {
        if (entries_[i].leftPath == left && entries_[i].rightPath == right) {
            entries_.removeAt(i);
            break;
        }
    }
    RecentEntry e;
    e.leftPath = left;
    e.rightPath = right;
    e.timestamp = QDateTime::currentDateTime();
    e.isFolder = isFolder;
    entries_.prepend(e);
    while (entries_.size() > kMaxEntries) entries_.removeLast();
    save();
}

void RecentHistory::clear() {
    entries_.clear();
    save();
}

void RecentHistory::load() {
    QSettings s(QStringLiteral("CodeCompare"), QStringLiteral("CodeCompare"));
    int n = s.beginReadArray(QStringLiteral("RecentComparisons"));
    for (int i = 0; i < n && i < kMaxEntries; ++i) {
        s.setArrayIndex(i);
        RecentEntry e;
        e.leftPath = s.value(QStringLiteral("left")).toString();
        e.rightPath = s.value(QStringLiteral("right")).toString();
        e.timestamp = s.value(QStringLiteral("time")).toDateTime();
        e.isFolder = s.value(QStringLiteral("folder")).toBool();
        if (!e.leftPath.isEmpty())
            entries_.append(e);
    }
    s.endArray();
}

void RecentHistory::save() {
    QSettings s(QStringLiteral("CodeCompare"), QStringLiteral("CodeCompare"));
    s.beginWriteArray(QStringLiteral("RecentComparisons"), entries_.size());
    for (int i = 0; i < entries_.size(); ++i) {
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("left"), entries_[i].leftPath);
        s.setValue(QStringLiteral("right"), entries_[i].rightPath);
        s.setValue(QStringLiteral("time"), entries_[i].timestamp);
        s.setValue(QStringLiteral("folder"), entries_[i].isFolder);
    }
    s.endArray();
}
