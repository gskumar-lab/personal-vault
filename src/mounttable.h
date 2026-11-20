#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

struct MountEntry {
    int id = 0;
    int parent = 0;
    QString mountPoint;
    QString optional;
    QString fstype;
    QString source;
    QString superOptions;
};

struct StatResult {
    bool exists = false;
    bool notConnected = false;
    bool permissionDenied = false;
};

enum class MountState { Mounted, Stale, Missing, Broken, Unmounted, OtherFilesystem };

// Pure mountinfo parser plus real system checks. Tests can inject mountinfo
// contents and stat results, so probe behavior is deterministic offscreen.
class MountTable : public QObject {
    Q_OBJECT

public:
    explicit MountTable(QObject *parent = nullptr);

    void refresh();
    void setMountInfo(const QByteArray &contents);
    void setStatFunction(std::function<StatResult(const QString &)> function);

    static QList<MountEntry> parseMountInfo(const QByteArray &contents);
    static QString decodeEscapes(const QString &value);
    static bool isSamePath(const QString &a, const QString &b);

    QList<MountEntry> all() const { return m_entries; }
    virtual const MountEntry *entryAt(const QString &path) const;
    virtual bool isMountPoint(const QString &path) const;
    virtual bool isGocryptfsAt(const QString &path) const;
    virtual QString sourceAt(const QString &path) const;
    virtual MountState probe(const QString &path) const;
    virtual QStringList mountedElsewhere(const QString &cipherDir,
                                         const QString &excludeMount = {}) const;

private:
    StatResult statPath(const QString &path) const;

    QList<MountEntry> m_entries;
    std::function<StatResult(const QString &)> m_statFunction;
};
