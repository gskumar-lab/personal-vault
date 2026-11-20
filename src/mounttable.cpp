#include "mounttable.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <cerrno>
#include <sys/stat.h>

MountTable::MountTable(QObject *parent) : QObject(parent) { refresh(); }

void MountTable::refresh() {
    QFile file(QStringLiteral("/proc/self/mountinfo"));
    if (file.open(QIODevice::ReadOnly))
        m_entries = parseMountInfo(file.readAll());
}

void MountTable::setMountInfo(const QByteArray &contents) { m_entries = parseMountInfo(contents); }

void MountTable::setStatFunction(std::function<StatResult(const QString &)> function) {
    m_statFunction = std::move(function);
}

QString MountTable::decodeEscapes(const QString &value) {
    QString result;
    result.reserve(value.size());
    for (int i = 0; i < value.size(); ++i) {
        if (value[i] == QLatin1Char('\\') && i + 3 < value.size()) {
            bool ok = false;
            const int code = value.mid(i + 1, 3).toInt(&ok, 8);
            if (ok && code > 0 && code <= 0x7f) {
                result.append(QChar(code));
                i += 3;
                continue;
            }
        }
        result.append(value[i]);
    }
    return result;
}

QList<MountEntry> MountTable::parseMountInfo(const QByteArray &contents) {
    QList<MountEntry> entries;
    for (const QByteArray &line : contents.split('\n')) {
        if (line.isEmpty())
            continue;
        const int separator = line.indexOf(" - ");
        if (separator < 0)
            continue;
        const QList<QByteArray> left = line.left(separator).split(' ');
        const QList<QByteArray> right = line.mid(separator + 3).split(' ');
        if (left.size() < 6 || right.size() < 3)
            continue;
        MountEntry entry;
        entry.id = left.at(0).toInt();
        entry.parent = left.at(1).toInt();
        entry.mountPoint = decodeEscapes(QString::fromUtf8(left.at(4)));
        for (int i = 6; i < left.size(); ++i) {
            if (!entry.optional.isEmpty())
                entry.optional += QLatin1Char(' ');
            entry.optional += decodeEscapes(QString::fromUtf8(left.at(i)));
        }
        entry.fstype = QString::fromUtf8(right.at(0));
        entry.source = decodeEscapes(QString::fromUtf8(right.at(1)));
        for (int i = 2; i < right.size(); ++i) {
            if (!entry.superOptions.isEmpty())
                entry.superOptions += QLatin1Char(' ');
            entry.superOptions += QString::fromUtf8(right.at(i));
        }
        entries.append(entry);
    }
    return entries;
}

bool MountTable::isSamePath(const QString &a, const QString &b) {
    if (a.isEmpty() || b.isEmpty())
        return false;
    auto canonical = [](const QString &path) {
        QString cleaned = QDir::cleanPath(path);
        QFileInfo info(cleaned);
        if (info.exists()) {
            const QString result = info.canonicalFilePath();
            if (!result.isEmpty())
                return result;
        }
        return cleaned;
    };
    return canonical(a) == canonical(b);
}

const MountEntry *MountTable::entryAt(const QString &path) const {
    if (path.isEmpty())
        return nullptr;
    const QString cleaned = QDir::cleanPath(path);
    for (const auto &entry : m_entries)
        if (isSamePath(entry.mountPoint, cleaned))
            return &entry;
    return nullptr;
}

bool MountTable::isMountPoint(const QString &path) const { return entryAt(path) != nullptr; }

bool MountTable::isGocryptfsAt(const QString &path) const {
    const MountEntry *entry = entryAt(path);
    return entry && entry->fstype == QLatin1String("fuse.gocryptfs");
}

QString MountTable::sourceAt(const QString &path) const {
    const MountEntry *entry = entryAt(path);
    return entry ? entry->source : QString();
}

StatResult MountTable::statPath(const QString &path) const {
    if (m_statFunction)
        return m_statFunction(path);
    struct stat info {};
    if (::stat(QFile::encodeName(path).constData(), &info) == 0)
        return StatResult{true, false, false};
    if (errno == ENOTCONN)
        return StatResult{false, true, false};
    if (errno == EACCES || errno == EPERM)
        return StatResult{false, false, true};
    return StatResult{false, false, false};
}

MountState MountTable::probe(const QString &path) const {
    const StatResult stat = statPath(path);
    const MountEntry *entry = entryAt(path);
    if (stat.notConnected)
        return MountState::Stale;
    if (stat.exists && entry && entry->fstype == QLatin1String("fuse.gocryptfs"))
        return MountState::Mounted;
    if (entry && !stat.exists)
        return MountState::Broken;
    if (stat.permissionDenied)
        return MountState::Broken;
    if (!stat.exists)
        return MountState::Missing;
    if (entry && entry->fstype != QLatin1String("fuse.gocryptfs"))
        return MountState::OtherFilesystem;
    return MountState::Unmounted;
}

QStringList MountTable::mountedElsewhere(const QString &cipherDir, const QString &excludeMount) const {
    QStringList result;
    for (const auto &entry : m_entries) {
        if (entry.fstype != QLatin1String("fuse.gocryptfs"))
            continue;
        if (isSamePath(entry.source, cipherDir) &&
            (excludeMount.isEmpty() || !isSamePath(entry.mountPoint, excludeMount)))
            result.append(entry.mountPoint);
    }
    return result;
}
