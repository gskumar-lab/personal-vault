#include "cli.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QStandardPaths>

#include <cstdio>

#include "configstore.h"
#include "mounttable.h"

namespace {
constexpr int kAskpassTimeoutMs = 2000;

int askpass(const QString &socketPath) {
    QLocalSocket socket;
    socket.connectToServer(socketPath);
    if (!socket.waitForConnected(kAskpassTimeoutMs)) {
        std::fputs("personal-vault askpass: could not connect to socket\n", stderr);
        return 1;
    }
    if (!socket.waitForReadyRead(kAskpassTimeoutMs)) {
        std::fputs("personal-vault askpass: timed out waiting for password\n", stderr);
        return 1;
    }
    QByteArray secret = socket.readAll();
    socket.disconnectFromServer();
    if (secret.isEmpty()) {
        std::fputs("personal-vault askpass: no password supplied\n", stderr);
        return 1;
    }
    if (secret.endsWith('\n'))
        secret.chop(1);
    if (secret.endsWith('\r'))
        secret.chop(1);
    std::fwrite(secret.constData(), 1, static_cast<size_t>(secret.size()), stdout);
    std::fflush(stdout);
    secret.fill(char(0));
    return 0;
}

QString synchronousVersion() {
    const QString binary = QStandardPaths::findExecutable(QStringLiteral("gocryptfs"));
    if (binary.isEmpty())
        return {};
    QProcess process;
    process.start(binary, {QStringLiteral("-version")});
    if (!process.waitForStarted(3000))
        return {};
    if (!process.waitForFinished(5000)) {
        process.kill();
        return {};
    }
    const QString raw = QString::fromUtf8(process.readAllStandardOutput()).section(QLatin1Char(';'), 0, 0).trimmed();
    QString version = raw.section(QLatin1Char(' '), -1);
    if (version.startsWith(QLatin1Char('v')))
        version.remove(0, 1);
    return version;
}

QString mountStateName(const MountTable &table, const QString &mount) {
    switch (table.probe(mount)) {
        case MountState::Mounted: return QStringLiteral("unlocked");
        case MountState::Stale: return QStringLiteral("broken");
        case MountState::Broken: return QStringLiteral("broken");
        case MountState::Missing: return QStringLiteral("missing");
        case MountState::OtherFilesystem: return QStringLiteral("otherFilesystem");
        case MountState::Unmounted: return QStringLiteral("locked");
    }
    return QStringLiteral("unknown");
}

void printValue(const QString &key, const QString &value, int indent = 0) {
    std::fputs(QByteArray(indent, ' ').constData(), stdout);
    std::fputs(qPrintable(key + QStringLiteral(": ")), stdout);
    std::fputs(qPrintable(value), stdout);
    std::fputc('\n', stdout);
}

int status(const QStringList &args) {
    const bool json = args.contains(QStringLiteral("--json"));
    ConfigStore config;
    config.load();
    MountTable table;
    const QString cipher = config.vault().value(QStringLiteral("cipherDir")).toString();
    const QString mount = config.vault().value(QStringLiteral("mountDir")).toString();
    const QString version = synchronousVersion();
    const QString state = config.hasVault() ? mountStateName(table, mount) : QStringLiteral("noVault");
    const bool gocryptfsAvailable = !QStandardPaths::findExecutable(QStringLiteral("gocryptfs")).isEmpty();
    QFile fuse(QStringLiteral("/dev/fuse"));
    const bool fuseAvailable = fuse.open(QIODevice::ReadOnly);
    fuse.close();

    if (json) {
        QJsonObject root;
        root.insert(QStringLiteral("version"), QStringLiteral("0.1.6"));
        root.insert(QStringLiteral("hasVault"), config.hasVault());
        root.insert(QStringLiteral("vaultName"), config.vault().value(QStringLiteral("name")).toString());
        root.insert(QStringLiteral("cipherDir"), cipher);
        root.insert(QStringLiteral("mountDir"), mount);
        root.insert(QStringLiteral("state"), state);
        root.insert(QStringLiteral("mountSource"), table.sourceAt(mount));
        root.insert(QStringLiteral("gocryptfsAvailable"), gocryptfsAvailable);
        root.insert(QStringLiteral("gocryptfsVersion"), version);
        root.insert(QStringLiteral("fuseAvailable"), fuseAvailable);
        std::fputs(QJsonDocument(root).toJson(QJsonDocument::Indented).constData(), stdout);
    } else {
        printValue(QStringLiteral("personal-vault"), QStringLiteral("status"));
        printValue(QStringLiteral("hasVault"), config.hasVault() ? QStringLiteral("yes") : QStringLiteral("no"));
        printValue(QStringLiteral("vaultName"), config.vault().value(QStringLiteral("name")).toString());
        printValue(QStringLiteral("cipher"), cipher);
        printValue(QStringLiteral("mount"), mount);
        printValue(QStringLiteral("state"), state);
        printValue(QStringLiteral("mountSource"), table.sourceAt(mount));
        printValue(QStringLiteral("gocryptfs"), version.isEmpty() ? QStringLiteral("not installed") : version);
        printValue(QStringLiteral("FUSE"), fuseAvailable ? QStringLiteral("available") : QStringLiteral("not available"));
    }
    return config.status() == ConfigStore::Status::Unreadable ||
                   config.status() == ConfigStore::Status::Corrupt
               ? 1
               : 0;
}

struct Check {
    QString id;
    bool ok = false;
    bool required = false;
    QString detail;
};

int doctor(const QStringList &args) {
    const bool json = args.contains(QStringLiteral("--json"));
    ConfigStore config;
    config.load();
    const bool configReadable = config.status() != ConfigStore::Status::Unreadable &&
                                config.status() != ConfigStore::Status::Corrupt;
    const QString cipher = config.vault().value(QStringLiteral("cipherDir")).toString();
    const QString mount = config.vault().value(QStringLiteral("mountDir")).toString();
    const QString gocryptfs = QStandardPaths::findExecutable(QStringLiteral("gocryptfs"));
    const QString fusermount = QStandardPaths::findExecutable(QStringLiteral("fusermount3"));
    const QString tar = QStandardPaths::findExecutable(QStringLiteral("tar"));
    QFile fuseFile(QStringLiteral("/dev/fuse"));
    const bool fuseAvailable = fuseFile.open(QIODevice::ReadOnly);
    fuseFile.close();
    const bool portal = QDBusConnection::sessionBus().isConnected() &&
                        QDBusConnection::sessionBus().interface()
                            ->isServiceRegistered(QStringLiteral("org.freedesktop.portal.Desktop"))
                            .value();
    const bool notifications = QDBusConnection::sessionBus().isConnected() &&
                               QDBusConnection::sessionBus().interface()
                                   ->isServiceRegistered(QStringLiteral("org.freedesktop.Notifications"))
                                   .value();
    const bool hasConfig = QFileInfo::exists(cipher + QStringLiteral("/gocryptfs.conf"));
    const bool cipherDir = !cipher.isEmpty() && QFileInfo(cipher).isDir();
    const bool mountParent = !mount.isEmpty() && QFileInfo(QFileInfo(mount).absolutePath()).isWritable();
    const bool nested = !cipher.isEmpty() && !mount.isEmpty() && cipher != mount &&
                        !mount.startsWith(cipher + QLatin1Char('/')) &&
                        !cipher.startsWith(mount + QLatin1Char('/'));

    QList<Check> checks{
        {QStringLiteral("gocryptfs"), !gocryptfs.isEmpty(), true,
         gocryptfs.isEmpty() ? QStringLiteral("not installed") : gocryptfs},
        {QStringLiteral("fusermount3"), !fusermount.isEmpty(), true,
         fusermount.isEmpty() ? QStringLiteral("not installed") : fusermount},
        {QStringLiteral("fuse"), fuseAvailable, true,
         fuseAvailable ? QStringLiteral("/dev/fuse is readable") : QStringLiteral("/dev/fuse is not readable")},
        {QStringLiteral("config"), configReadable, true, config.path()},
        {QStringLiteral("cipherConfig"), hasConfig, true,
         hasConfig ? QStringLiteral("found") : QStringLiteral("gocryptfs.conf not found")},
        {QStringLiteral("cipherDir"), cipherDir, true, cipher},
        {QStringLiteral("mountParent"), mountParent, true, mount},
        {QStringLiteral("pathsNotNested"), nested, true, QStringLiteral("cipher and mount must be separate")},
        {QStringLiteral("portal"), portal, false, portal ? QStringLiteral("available") : QStringLiteral("not available")},
        {QStringLiteral("notifications"), notifications, false,
         notifications ? QStringLiteral("available") : QStringLiteral("not available")},
        {QStringLiteral("tar"), !tar.isEmpty(), false,
         tar.isEmpty() ? QStringLiteral("not installed") : tar},
        {QStringLiteral("hyprland"), !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE"), false,
         QStringLiteral("live corner radius")},
    };
    if (!config.hasVault()) {
        for (auto &check : checks)
            if (check.id == QLatin1String("cipherConfig") || check.id == QLatin1String("cipherDir") ||
                check.id == QLatin1String("mountParent") || check.id == QLatin1String("pathsNotNested"))
                check.required = false;
    }
    bool ok = true;
    for (const auto &check : checks)
        if (check.required && !check.ok)
            ok = false;

    if (json) {
        QJsonArray array;
        for (const auto &check : checks) {
            QJsonObject item;
            item.insert(QStringLiteral("id"), check.id);
            item.insert(QStringLiteral("status"), check.ok ? QStringLiteral("ok") : QStringLiteral("fail"));
            item.insert(QStringLiteral("detail"), check.detail);
            array.append(item);
        }
        QJsonObject root;
        root.insert(QStringLiteral("ok"), ok);
        root.insert(QStringLiteral("checks"), array);
        std::fputs(QJsonDocument(root).toJson(QJsonDocument::Indented).constData(), stdout);
    } else {
        for (const auto &check : checks)
            printValue(check.ok ? QStringLiteral("ok") : QStringLiteral("FAIL"),
                       check.id + QStringLiteral(" - ") + check.detail);
        printValue(QStringLiteral("result"), ok ? QStringLiteral("ok") : QStringLiteral("failed"));
    }
    return ok ? 0 : 1;
}
}  // namespace

namespace Cli {

bool isCliRequest(const QStringList &arguments) {
    for (const auto &argument : arguments) {
        if (argument == QLatin1String("askpass") || argument == QLatin1String("status") ||
            argument == QLatin1String("doctor") || argument == QLatin1String("--version") ||
            argument == QLatin1String("-v"))
            return true;
    }
    return false;
}

int run(const QStringList &arguments) {
    const QStringList args = arguments.mid(1);
    if (args.isEmpty())
        return 0;
    const QString command = args.first();
    if (command == QLatin1String("--version") || command == QLatin1String("-v")) {
        std::fputs("personal-vault 0.1.6\n", stdout);
        return 0;
    }
    if (command == QLatin1String("askpass"))
        return args.size() >= 2 ? askpass(args.at(1)) : 1;
    if (command == QLatin1String("status"))
        return status(args);
    if (command == QLatin1String("doctor"))
        return doctor(args);
    return 1;
}

}  // namespace Cli
