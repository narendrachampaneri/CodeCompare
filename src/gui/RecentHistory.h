#pragma once

#include <QDateTime>
#include <QSettings>
#include <QString>
#include <QVector>

struct RecentEntry {
    QString leftPath;
    QString rightPath;
    QDateTime timestamp;
    bool isFolder = false;
};

class RecentHistory {
public:
    static constexpr int kMaxEntries = 20;

    static RecentHistory& instance();

    void add(const QString& left, const QString& right, bool isFolder);
    const QVector<RecentEntry>& entries() const { return entries_; }
    void clear();

private:
    RecentHistory();
    void load();
    void save();

    QVector<RecentEntry> entries_;
};
