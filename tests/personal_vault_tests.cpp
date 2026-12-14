#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include "askpassserver.h"
#include "backend.h"
#include "cli.h"
#include "configstore.h"
#include "fakes/fakegocryptfsrunner.h"
#include "fakes/fakefilepicker.h"
#include "fakes/fakenotifier.h"
#include "fakes/fakemounttable.h"
#include "gocryptfsrunner.h"
#include "mounttable.h"
#include "theme.h"
#include "translator.h"

namespace {
constexpr QFileDevice::Permissions kAllPermissions =
    QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
    QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup |
    QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
}  // namespace

class PersonalVaultTests : public QObject {
    Q_OBJECT

private slots:
    void configDefaultsAndRoundTrip() {
        QTemporaryDir dir;
        ConfigStore store(dir.path());
        QVERIFY(store.load());
        QVERIFY(!store.hasVault());
        QVERIFY(store.settings().value(QStringLiteral("notifications")).toBool());
        QVERIFY(!store.settings().value(QStringLiteral("keepOpenOnQuit")).toBool());
        QCOMPARE(store.settings().value(QStringLiteral("idleLockMinutes")).toInt(), 0);
        QCOMPARE(store.settings().value(QStringLiteral("textSizePercent")).toInt(), 100);
        store.setSetting(QStringLiteral("keepOpenOnQuit"), true);
        store.setSetting(QStringLiteral("textSizePercent"), 999);
        QCOMPARE(store.settings().value(QStringLiteral("textSizePercent")).toInt(), 160);
        store.setSetting(QStringLiteral("textSizePercent"), 130);

        store.setVault({{QStringLiteral("cipherDir"), QStringLiteral("~/vault-cipher")},
                        {QStringLiteral("mountDir"), QStringLiteral("~/Vault")},
                        {QStringLiteral("name"), QStringLiteral("Personal")}});
        QVERIFY(store.save());
        QVERIFY(store.hasVault());
        QCOMPARE(QFileInfo(store.path()).permissions() & kAllPermissions,
                 QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QCOMPARE(QFileInfo(dir.path()).permissions() & kAllPermissions,
                 QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

        ConfigStore reread(dir.path());
        QVERIFY(reread.load());
        QCOMPARE(reread.vault().value(QStringLiteral("name")).toString(), QStringLiteral("Personal"));
        QCOMPARE(reread.settings().value(QStringLiteral("textSizePercent")).toInt(), 130);
        QVERIFY(reread.settings().value(QStringLiteral("keepOpenOnQuit")).toBool());
        QCOMPARE(reread.status(), ConfigStore::Status::Ok);
    }

    void configCorruptPreservedUntilSave() {
        QTemporaryDir dir;
        QFile file(dir.path() + QStringLiteral("/config.json"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{broken");
        file.close();

        ConfigStore store(dir.path());
        QVERIFY(!store.load());
        QCOMPARE(store.status(), ConfigStore::Status::Corrupt);
        QVERIFY(QFile::exists(store.path()));

        // Importing the legacy config must not archive the corrupt file early.
        const QString legacy = dir.path() + QStringLiteral("/legacy.conf");
        QFile legacyFile(legacy);
        QVERIFY(legacyFile.open(QIODevice::WriteOnly));
        legacyFile.write("CIPHER_DIR=\"/tmp/c\"\nMOUNT_DIR=\"/tmp/m\"\n");
        legacyFile.close();
        store.setLegacyConfigPath(legacy);
        store.importLegacyIfNeeded();
        QVERIFY(QFile::exists(store.path()));
        QCOMPARE(store.status(), ConfigStore::Status::Corrupt);
        QCOMPARE(QDir(dir.path()).entryList({QStringLiteral("config.json.corrupt-*")}).size(), 0);

        QVERIFY(store.save());
        QVERIFY(!QFile::exists(store.path() + QStringLiteral(".corrupt-0")));
        QCOMPARE(store.status(), ConfigStore::Status::Ok);
        const auto archives = QDir(dir.path()).entryList({QStringLiteral("config.json.corrupt-*")});
        QCOMPARE(archives.size(), 1);
    }

    void configUsesXdgConfigHome() {
        const QByteArray original = qgetenv("XDG_CONFIG_HOME");
        qputenv("XDG_CONFIG_HOME", QByteArray("/tmp/personal-vault-xdg"));
        ConfigStore store;
        QCOMPARE(store.configDirectory(), QStringLiteral("/tmp/personal-vault-xdg/personal-vault"));
        QCOMPARE(store.path(), QStringLiteral("/tmp/personal-vault-xdg/personal-vault/config.json"));
        if (original.isEmpty())
            qunsetenv("XDG_CONFIG_HOME");
        else
            qputenv("XDG_CONFIG_HOME", original);
    }

    void configLegacyParsing() {
        const auto paths = ConfigStore::parseLegacyConfig(
            "CIPHER_DIR=\"$HOME/.secret\"\nMOUNT_DIR='~/Vault'\nOTHER=$(rm -rf /)\n");
        QCOMPARE(paths.value(QStringLiteral("cipherDir")).toString(), QStringLiteral("$HOME/.secret"));
        QCOMPARE(paths.value(QStringLiteral("mountDir")).toString(), QStringLiteral("~/Vault"));
        QCOMPARE(ConfigStore::expandPath(QStringLiteral("~/x")), QDir::homePath() + QStringLiteral("/x"));
        QCOMPARE(ConfigStore::expandPath(QStringLiteral("$HOME/x"), true),
                 QDir::homePath() + QStringLiteral("/x"));
        QVERIFY(ConfigStore::expandPath(QStringLiteral("relative/x")).isEmpty());
        QVERIFY(ConfigStore::expandPath(QStringLiteral("/bad\npath")).isEmpty());
    }

    void mountInfoParsing() {
        const QByteArray info =
            "36 25 0:35 / / rw,relatime - ext4 /dev/sda1 rw\n"
            "120 36 0:45 / /home/user/Vault rw,nosuid - fuse.gocryptfs /home/user/.vault\\040cipher rw\n"
            "121 36 0:46 / /mnt/other rw - ext4 /dev/sdb1 rw\n";
        const auto entries = MountTable::parseMountInfo(info);
        QCOMPARE(entries.size(), 3);
        QCOMPARE(entries.at(1).mountPoint, QStringLiteral("/home/user/Vault"));
        QCOMPARE(entries.at(1).source, QStringLiteral("/home/user/.vault cipher"));
        QCOMPARE(entries.at(1).fstype, QStringLiteral("fuse.gocryptfs"));

        MountTable table;
        table.setMountInfo(info);
        QVERIFY(table.isGocryptfsAt(QStringLiteral("/home/user/Vault")));
        QCOMPARE(table.sourceAt(QStringLiteral("/home/user/Vault")),
                 QStringLiteral("/home/user/.vault cipher"));
        QVERIFY(table.mountedElsewhere(QStringLiteral("/home/user/.vault cipher"),
                                       QStringLiteral("/home/user/Vault"))
                    .isEmpty());
        QCOMPARE(table.mountedElsewhere(QStringLiteral("/home/user/.vault cipher"),
                                       QStringLiteral("/mnt/other"))
                     .size(),
                 1);
    }

    void mountProbeStates() {
        MountTable table;
        const QByteArray info =
            "120 36 0:45 / /mounted rw - fuse.gocryptfs /cipher rw\n"
            "121 36 0:46 / /stale rw - fuse.gocryptfs /cipher2 rw\n"
            "122 36 0:47 / /other rw - ext4 /dev/sdb1 rw\n";
        table.setMountInfo(info);
        table.setStatFunction([](const QString &path) {
            if (path == QLatin1String("/mounted"))
                return StatResult{true, false, false};
            if (path == QLatin1String("/stale"))
                return StatResult{false, true, false};
            if (path == QLatin1String("/other"))
                return StatResult{true, false, false};
            return StatResult{false, false, false};
        });
        QCOMPARE(table.probe(QStringLiteral("/mounted")), MountState::Mounted);
        QCOMPARE(table.probe(QStringLiteral("/stale")), MountState::Stale);
        QCOMPARE(table.probe(QStringLiteral("/other")), MountState::OtherFilesystem);
        QCOMPARE(table.probe(QStringLiteral("/absent")), MountState::Missing);
    }

    void askpassServesSecrets() {
        AskpassServer server;
        QVERIFY(server.start());
        QVERIFY(!server.socketPath().isEmpty());
        QCOMPARE(QFileInfo(server.socketPath()).permissions() & kAllPermissions,
                 QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QVERIFY(QFileInfo(QFileInfo(server.socketPath()).absolutePath()).permissions() &
                QFileDevice::ExeOwner);
        QVERIFY(server.enqueue("first"));
        QVERIFY(server.enqueue("second"));
        QVERIFY(!server.enqueue("with\nnewline"));

        auto read = [&](const QString &expected) {
            QLocalSocket socket;
            socket.connectToServer(server.socketPath());
            QVERIFY(socket.waitForConnected(2000));
            QTRY_VERIFY_WITH_TIMEOUT(socket.bytesAvailable() > 0, 2000);
            QCOMPARE(QString::fromUtf8(socket.readAll()), expected + QStringLiteral("\n"));
        };
        read(QStringLiteral("first"));
        read(QStringLiteral("second"));
        QCOMPARE(server.pending(), 0);

        QLocalSocket extra;
        extra.connectToServer(server.socketPath());
        QVERIFY(extra.waitForConnected(2000));
        QTRY_VERIFY_WITH_TIMEOUT(extra.state() == QLocalSocket::UnconnectedState, 2000);
        server.stop();
        QVERIFY(!QFile::exists(server.socketPath().isEmpty() ? QStringLiteral("/nonexistent")
                                                             : server.socketPath()));
    }

    void buildArgsAndExitMapping() {
        const auto mount = GocryptfsRunner::buildMountArgs(
            QStringLiteral("/usr/bin/personal-vault"), QStringLiteral("/run/askpass.sock"),
            QStringLiteral("/cipher"), QStringLiteral("/mount"), 15);
        QVERIFY(mount.contains(QStringLiteral("-fg")));
        const auto daemonMount = GocryptfsRunner::buildMountArgs(
            QStringLiteral("/usr/bin/personal-vault"), QStringLiteral("/run/askpass.sock"),
            QStringLiteral("/cipher"), QStringLiteral("/mount"), 15, false);
        QVERIFY(!daemonMount.contains(QStringLiteral("-fg")));
        QVERIFY(mount.contains(QStringLiteral("-nosyslog")));
        QVERIFY(mount.contains(QStringLiteral("-idle")));
        QVERIFY(mount.contains(QStringLiteral("15m")));
        QCOMPARE(mount.filter(QStringLiteral("-extpass")).size(), 3);
        QCOMPARE(mount.at(mount.size() - 3), QStringLiteral("--"));
        QCOMPARE(mount.at(mount.size() - 2), QStringLiteral("/cipher"));
        QCOMPARE(mount.at(mount.size() - 1), QStringLiteral("/mount"));
        const auto init = GocryptfsRunner::buildInitArgs(QStringLiteral("/bin/app"),
                                                          QStringLiteral("/run/sock"),
                                                          QStringLiteral("/cipher"));
        QVERIFY(init.first() == QStringLiteral("-init"));
        QCOMPARE(init.filter(QStringLiteral("-extpass")).size(), 3);
        QCOMPARE(GocryptfsRunner::mapExitCode(12), QStringLiteral("wrongPassword"));
        QCOMPARE(GocryptfsRunner::mapExitCode(9), QStringLiteral("readPassword"));
        QCOMPARE(GocryptfsRunner::mapExitCode(19), QStringLiteral("fuseFailed"));
        QCOMPARE(GocryptfsRunner::mapExitCode(22), QStringLiteral("passwordEmpty"));
    }

    void cliRequestDetection() {
        QVERIFY(Cli::isCliRequest({QStringLiteral("personal-vault"), QStringLiteral("--version")}));
        QVERIFY(Cli::isCliRequest({QStringLiteral("personal-vault"), QStringLiteral("status")}));
        QVERIFY(Cli::isCliRequest({QStringLiteral("personal-vault"), QStringLiteral("doctor"),
                                   QStringLiteral("--json")}));
        QVERIFY(Cli::isCliRequest({QStringLiteral("personal-vault"), QStringLiteral("askpass"),
                                   QStringLiteral("/tmp/sock")}));
        QVERIFY(!Cli::isCliRequest({QStringLiteral("personal-vault")}));
    }

    void lsofParsing() {
        const QByteArray output = QByteArray("p") + QByteArray::number(QCoreApplication::applicationPid()) +
                                  "\ncsshd\nn/mount/file\n";
        const auto holders = GocryptfsRunner::parseLsof(output);
        QCOMPARE(holders.size(), 1);
        QCOMPARE(holders.first().toMap().value(QStringLiteral("pid")).toInt(),
                 QCoreApplication::applicationPid());
        QVERIFY(!holders.first().toMap().value(QStringLiteral("name")).toString().isEmpty());
    }

    void backendUnlockAndWrongPassword() {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/cipher")));
        QFile confFile(dir.path() + QStringLiteral("/cipher/gocryptfs.conf"));
        QVERIFY(confFile.open(QIODevice::WriteOnly));
        confFile.write("{}");
        confFile.close();
        ConfigStore config(dir.path());
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), dir.path() + QStringLiteral("/cipher")},
                         {QStringLiteral("mountDir"), dir.path() + QStringLiteral("/mount")},
                         {QStringLiteral("name"), QStringLiteral("Test")}});
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        table.state = MountState::Mounted;
        table.source = dir.path() + QStringLiteral("/cipher");
        runner.autoFinish = false;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        QCOMPARE(backend.state(), QStringLiteral("unlocked"));
        QVERIFY(backend.externalMount());

        table.state = MountState::Unmounted;
        backend.refresh();
        QCOMPARE(backend.state(), QStringLiteral("locked"));
        const int notificationsBeforeUnlock = notifier.count;
        runner.autoFinish = false;
        backend.unlock(QStringLiteral("password"));
        QCOMPARE(backend.state(), QStringLiteral("unlocking"));
        QVERIFY(backend.busy());
        QCOMPARE(runner.lastSecrets, 2);
        table.state = MountState::Mounted;
        table.source = dir.path() + QStringLiteral("/cipher");
        QTRY_COMPARE_WITH_TIMEOUT(backend.state(), QStringLiteral("unlocked"), 5000);
        QVERIFY(!backend.busy());
        QVERIFY(!backend.externalMount());
        QCOMPARE(notifier.count, notificationsBeforeUnlock + 1);
        QCOMPARE(notifier.lastActions,
                 (QStringList{QStringLiteral("open"), QStringLiteral("Open"),
                              QStringLiteral("dismiss"), QStringLiteral("Dismiss")}));

        runner.autoFinish = true;
        runner.exitCode = 12;
        table.state = MountState::Unmounted;
        backend.unlock(QStringLiteral("wrong"));
        QTRY_COMPARE(backend.state(), QStringLiteral("locked"));
        QCOMPARE(backend.errorKind(), QStringLiteral("wrongPassword"));
        QVERIFY(!backend.busy());
    }

    void backendLockBusyAndForce() {
        QTemporaryDir dir;
        ConfigStore config(dir.path());
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), dir.path() + QStringLiteral("/cipher")},
                         {QStringLiteral("mountDir"), dir.path() + QStringLiteral("/mount")}});
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        table.state = MountState::Mounted;
        table.source = dir.path() + QStringLiteral("/cipher");
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/cipher")));
        QFile conf(dir.path() + QStringLiteral("/cipher/gocryptfs.conf"));
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("{}");
        conf.close();
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        QCOMPARE(backend.state(), QStringLiteral("unlocked"));

        runner.autoFinish = true;
        runner.exitCode = 1;
        runner.errorOutput = QStringLiteral("device is busy");
        QVariantMap holder;
        holder.insert(QStringLiteral("pid"), 1234);
        holder.insert(QStringLiteral("name"), QStringLiteral("nautilus"));
        holder.insert(QStringLiteral("cmd"), QStringLiteral("nautilus"));
        runner.holdersToReturn = {holder};
        bool blocked = false;
        connect(&backend, &Backend::lockBlocked, this, [&] { blocked = true; });
        backend.lock();
        QTRY_VERIFY(blocked);
        QCOMPARE(backend.state(), QStringLiteral("unlocked"));
        QCOMPARE(backend.errorKind(), QStringLiteral("mountBusy"));
        QCOMPARE(backend.holderCount(), 1);
        QVERIFY(!runner.lastLazy);
        QCOMPARE(notifier.lastUrgency, 2);

        runner.exitCode = 0;
        runner.errorOutput.clear();
        table.state = MountState::Unmounted;
        backend.forceLock();
        QTRY_COMPARE(backend.state(), QStringLiteral("locked"));
        QVERIFY(runner.lastLazy);
        QVERIFY(backend.errorKind().isEmpty());
    }

    void forgetLocksBeforeClearingConfig() {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/cipher")));
        QFile conf(dir.path() + QStringLiteral("/cipher/gocryptfs.conf"));
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("{}");
        conf.close();
        ConfigStore config(dir.path());
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), dir.path() + QStringLiteral("/cipher")},
                         {QStringLiteral("mountDir"), dir.path() + QStringLiteral("/mount")}});
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        table.state = MountState::Mounted;
        table.source = dir.path() + QStringLiteral("/cipher");
        runner.autoFinish = false;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        QCOMPARE(backend.state(), QStringLiteral("unlocked"));

        backend.forgetVault();
        QCOMPARE(runner.lastOp, QStringLiteral("lock"));
        QVERIFY(backend.hasVault());
        QVERIFY(backend.busy());
        table.state = MountState::Unmounted;
        runner.exitCode = 0;
        runner.emitWhenReady();
        QTRY_COMPARE(backend.state(), QStringLiteral("noVault"));
        QVERIFY(!backend.hasVault());
        QVERIFY(!backend.busy());

        ConfigStore reread(dir.path());
        QVERIFY(reread.load());
        QVERIFY(!reread.hasVault());
    }

    void exitGracefullyLocksThenRequestsQuit() {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/cipher")));
        QFile conf(dir.path() + QStringLiteral("/cipher/gocryptfs.conf"));
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("{}");
        conf.close();
        ConfigStore config(dir.path());
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), dir.path() + QStringLiteral("/cipher")},
                         {QStringLiteral("mountDir"), dir.path() + QStringLiteral("/mount")}});
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        table.state = MountState::Mounted;
        table.source = dir.path() + QStringLiteral("/cipher");
        runner.autoFinish = false;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();

        bool quit = false;
        connect(&backend, &Backend::quitRequested, this, [&] { quit = true; });
        backend.exitGracefully();
        QCOMPARE(runner.lastOp, QStringLiteral("lock"));
        QVERIFY(!quit);
        table.state = MountState::Unmounted;
        runner.exitCode = 0;
        runner.emitWhenReady();
        QTRY_VERIFY(quit);
        QCOMPARE(backend.state(), QStringLiteral("locked"));

        // Nothing mounted: the app may exit immediately.
        bool immediate = false;
        connect(&backend, &Backend::quitRequested, this, [&] { immediate = true; });
        backend.exitGracefully();
        QVERIFY(immediate);
    }

    void exitGracefullyRetriesAfterBlockedLock() {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/cipher")));
        QFile conf(dir.path() + QStringLiteral("/cipher/gocryptfs.conf"));
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("{}");
        conf.close();
        ConfigStore config(dir.path());
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), dir.path() + QStringLiteral("/cipher")},
                         {QStringLiteral("mountDir"), dir.path() + QStringLiteral("/mount")}});
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        table.state = MountState::Mounted;
        table.source = dir.path() + QStringLiteral("/cipher");
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        runner.exitCode = 1;

        bool quit = false;
        connect(&backend, &Backend::quitRequested, this, [&] { quit = true; });
        backend.exitGracefully();
        QTRY_COMPARE(backend.errorKind(), QStringLiteral("mountBusy"));
        QVERIFY(!quit);
        QCOMPARE(backend.state(), QStringLiteral("unlocked"));

        runner.exitCode = 0;
        table.state = MountState::Unmounted;
        backend.forceLock();
        QTRY_VERIFY(quit);
    }

    void exitGracefullyWhileBusyLocksAfterOperation() {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/cipher")));
        QFile conf(dir.path() + QStringLiteral("/cipher/gocryptfs.conf"));
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("{}");
        conf.close();
        ConfigStore config(dir.path());
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), dir.path() + QStringLiteral("/cipher")},
                         {QStringLiteral("mountDir"), dir.path() + QStringLiteral("/mount")}});
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        runner.autoFinish = false;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        QCOMPARE(backend.state(), QStringLiteral("locked"));

        bool quit = false;
        connect(&backend, &Backend::quitRequested, this, [&] { quit = true; });
        backend.unlock(QStringLiteral("pw"));
        QCOMPARE(backend.state(), QStringLiteral("unlocking"));
        backend.exitGracefully();
        QVERIFY(!quit);
        QVERIFY(backend.busy());

        table.state = MountState::Mounted;
        table.source = dir.path() + QStringLiteral("/cipher");
        QTRY_COMPARE_WITH_TIMEOUT(runner.lastOp, QStringLiteral("lock"), 5000);
        QCOMPARE(backend.state(), QStringLiteral("locking"));
        QVERIFY(!quit);

        table.state = MountState::Unmounted;
        runner.emitWhenReady();
        QTRY_VERIFY_WITH_TIMEOUT(quit, 5000);
    }

    void cancelledDeferredExitDoesNotQuit() {
        QTemporaryDir dir;
        QVERIFY(QDir().mkpath(dir.path() + QStringLiteral("/cipher")));
        QFile conf(dir.path() + QStringLiteral("/cipher/gocryptfs.conf"));
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("{}");
        conf.close();
        ConfigStore config(dir.path());
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), dir.path() + QStringLiteral("/cipher")},
                         {QStringLiteral("mountDir"), dir.path() + QStringLiteral("/mount")}});
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        table.state = MountState::Mounted;
        table.source = dir.path() + QStringLiteral("/cipher");
        runner.autoFinish = false;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        QCOMPARE(backend.state(), QStringLiteral("unlocked"));

        bool quit = false;
        connect(&backend, &Backend::quitRequested, this, [&] { quit = true; });
        backend.exitGracefully();
        QCOMPARE(runner.lastOp, QStringLiteral("lock"));
        backend.cancelDeferredActions();
        table.state = MountState::Unmounted;
        runner.emitWhenReady();
        QTRY_COMPARE(backend.state(), QStringLiteral("locked"));
        QVERIFY(!quit);
    }

    void backendCreateAndRepair() {
        QTemporaryDir dir;
        ConfigStore config(dir.path());
        config.load();
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        QCOMPARE(backend.state(), QStringLiteral("noVault"));
        runner.autoFinish = true;
        runner.exitCode = 0;
        QSignalSpy created(&backend, &Backend::vaultCreated);
        backend.createVault(dir.path() + QStringLiteral("/new-cipher"),
                            dir.path() + QStringLiteral("/new-mount"),
                            QStringLiteral("New"), QStringLiteral("pw"));
        QCOMPARE(runner.lastOp, QStringLiteral("create"));
        QTRY_COMPARE(backend.state(), QStringLiteral("locked"));
        QCOMPARE(created.count(), 1);
        QVERIFY(backend.hasVault());
        QVERIFY(QFile::exists(backend.cipherDir() + QStringLiteral("/gocryptfs.conf")));

        table.state = MountState::Stale;
        backend.refresh();
        QCOMPARE(backend.state(), QStringLiteral("broken"));
        QCOMPARE(backend.errorKind(), QStringLiteral("brokenMount"));

        // Never lazy-unmount a path that is not a gocryptfs mount.
        table.forceNotGocryptfs = true;
        backend.repairMount();
        QCOMPARE(backend.errorKind(), QStringLiteral("notGocryptfsMount"));
        QVERIFY(!backend.busy());
        QVERIFY(runner.lastOp != QStringLiteral("repair"));

        table.forceNotGocryptfs = false;
        table.state = MountState::Unmounted;
        runner.exitCode = 0;
        backend.repairMount();
        QTRY_COMPARE(backend.state(), QStringLiteral("locked"));
        QVERIFY(runner.lastLazy);
    }

    void backendValidateDraft() {
        QTemporaryDir dir;
        ConfigStore config(dir.path());
        config.load();
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        auto result = backend.validateDraft(QStringLiteral("/etc"), QStringLiteral("/tmp/mnt"), true);
        QVERIFY(!result.value(QStringLiteral("ok")).toBool());
        QCOMPARE(result.value(QStringLiteral("cipherError")).toString(), QStringLiteral("systemPath"));
        result = backend.validateDraft(QStringLiteral("/tmp/child/../same"), QStringLiteral("/tmp/same"), true);
        QCOMPARE(result.value(QStringLiteral("cipherError")).toString(), QStringLiteral("samePath"));

        // Legacy contamination checks: refuse non-empty folders, and warn when
        // the cipher is already mounted elsewhere.
        const QString dirtyCipher = dir.path() + QStringLiteral("/dirty-cipher");
        const QString dirtyMount = dir.path() + QStringLiteral("/dirty-mount");
        QVERIFY(QDir().mkpath(dirtyCipher));
        QVERIFY(QDir().mkpath(dirtyMount));
        QFile a(dirtyCipher + QStringLiteral("/keep"));
        QVERIFY(a.open(QIODevice::WriteOnly));
        a.close();
        QFile b(dirtyMount + QStringLiteral("/keep"));
        QVERIFY(b.open(QIODevice::WriteOnly));
        b.close();
        result = backend.validateDraft(dirtyCipher, dir.path() + QStringLiteral("/fresh-mount"), true);
        QCOMPARE(result.value(QStringLiteral("cipherError")).toString(), QStringLiteral("cipherNotEmpty"));
        result = backend.validateDraft(dir.path() + QStringLiteral("/fresh-cipher"), dirtyMount, true);
        QCOMPARE(result.value(QStringLiteral("mountError")).toString(), QStringLiteral("mountNotEmpty"));

        table.elsewhere = {QStringLiteral("/other/mount")};
        result = backend.validateDraft(dir.path() + QStringLiteral("/clean-cipher"),
                                       dir.path() + QStringLiteral("/clean-mount"), true);
        QCOMPARE(result.value(QStringLiteral("warning")).toString(), QStringLiteral("alreadyMounted"));
        QVERIFY(result.value(QStringLiteral("ok")).toBool());
    }

    void backupCipherArchiveAndValidation() {
        if (QStandardPaths::findExecutable(QStringLiteral("tar")).isEmpty())
            QSKIP("tar is not installed");
        QTemporaryDir dir;
        const QString cipher = dir.path() + QStringLiteral("/cipher");
        const QString mount = dir.path() + QStringLiteral("/mount");
        const QString dest = dir.path() + QStringLiteral("/backups");
        QVERIFY(QDir().mkpath(cipher + QStringLiteral("/sub")));
        QVERIFY(QDir().mkpath(mount));
        QVERIFY(QDir().mkpath(dest));
        QFile conf(cipher + QStringLiteral("/gocryptfs.conf"));
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("{}");
        conf.close();
        QFile enc(cipher + QStringLiteral("/sub/abc123"));
        QVERIFY(enc.open(QIODevice::WriteOnly));
        enc.write("ciphertext");
        enc.close();

        ConfigStore config(dir.path() + QStringLiteral("/cfg"));
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), cipher},
                         {QStringLiteral("mountDir"), mount},
                         {QStringLiteral("name"), QStringLiteral("My Vault")}});
        FakeGocryptfsRunner runner;
        FakeMountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        table.state = MountState::Mounted;
        table.source = cipher;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();
        QCOMPARE(backend.state(), QStringLiteral("unlocked"));

        backend.backupCipher(dest);
        QCOMPARE(backend.errorKind(), QStringLiteral("backupWhileUnlocked"));

        table.state = MountState::Unmounted;
        backend.refresh();
        QCOMPARE(backend.state(), QStringLiteral("locked"));

        backend.backupCipher(cipher + QStringLiteral("/sub"));
        QCOMPARE(backend.errorKind(), QStringLiteral("nestedPaths"));

        QString toastKind;
        QString toastDetail;
        connect(&backend, &Backend::toast, this, [&](const QString &kind, const QString &detail) {
            toastKind = kind;
            toastDetail = detail;
        });
        backend.backupCipher(dest);
        QTRY_VERIFY_WITH_TIMEOUT(!backend.busy() && !toastKind.isEmpty(), 10000);
        QCOMPARE(toastKind, QStringLiteral("backup"));
        QVERIFY(toastDetail.startsWith(QStringLiteral("my-vault-cipher-backup-")));
        QVERIFY(toastDetail.endsWith(QStringLiteral(".tar.gz")));
        const QString archive = dest + QLatin1Char('/') + toastDetail;
        QVERIFY(QFile::exists(archive));
        QCOMPARE(QFileInfo(archive).permissions() & kAllPermissions,
                 QFileDevice::ReadOwner | QFileDevice::WriteOwner);

        // Restore the backup into a fresh destination directory.
        const QString restoreDest = dir.path() + QStringLiteral("/restored");
        QVERIFY(QDir().mkpath(restoreDest));
        QString restoredPath;
        connect(&backend, &Backend::backupRestored, this,
                [&](const QString &path) { restoredPath = path; });
        backend.restoreBackup(archive, restoreDest);
        QTRY_VERIFY_WITH_TIMEOUT(!backend.busy() && !restoredPath.isEmpty(), 10000);
        QCOMPARE(restoredPath, restoreDest + QStringLiteral("/cipher"));
        QVERIFY(QFile::exists(restoredPath + QStringLiteral("/gocryptfs.conf")));
        QVERIFY(QFile::exists(restoredPath + QStringLiteral("/sub/abc123")));
        QCOMPARE(QFileInfo(restoredPath).permissions() & kAllPermissions,
                 QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

        // Refuses to overwrite an existing folder.
        backend.restoreBackup(archive, restoreDest);
        QTRY_VERIFY_WITH_TIMEOUT(!backend.busy() && !backend.errorKind().isEmpty(), 10000);
        QCOMPARE(backend.errorKind(), QStringLiteral("restoreTargetExists"));

        // Rejects an archive without gocryptfs.conf.
        const QString badSrc = dir.path() + QStringLiteral("/bad-src");
        QVERIFY(QDir().mkpath(badSrc));
        QFile dummy(badSrc + QStringLiteral("/hello.txt"));
        QVERIFY(dummy.open(QIODevice::WriteOnly));
        dummy.write("nope");
        dummy.close();
        const QString badArchive = dest + QStringLiteral("/bad.tar.gz");
        QProcess tarProc;
        tarProc.start(QStringLiteral("tar"),
                      {QStringLiteral("-czf"), badArchive, QStringLiteral("-C"),
                       dir.path(), QStringLiteral("bad-src")});
        QVERIFY(tarProc.waitForFinished(5000));
        QCOMPARE(tarProc.exitCode(), 0);
        backend.restoreBackup(badArchive, restoreDest);
        QTRY_VERIFY_WITH_TIMEOUT(!backend.busy() && !backend.errorKind().isEmpty(), 10000);
        QCOMPARE(backend.errorKind(), QStringLiteral("restoreInvalidArchive"));
    }

    void themeFollowsPaletteAndRounding() {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath(QStringLiteral("theme"));
        QFile colors(dir.path() + QStringLiteral("/theme/colors.toml"));
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("accent = \"#112233\"\nbackground = \"#010203\"\nred = \"#ff0000\"\n"
                     "muted = \"#020202\"\nlight_foreground = \"#aabbcc\"\n");
        colors.close();
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QStringLiteral("#112233"));
        QCOMPARE(theme.background(), QStringLiteral("#010203"));
        QCOMPARE(theme.danger(), QStringLiteral("#ff0000"));
        QCOMPARE(theme.muted(), QStringLiteral("#aabbcc"));
        QCOMPARE(theme.accentForeground(), QStringLiteral("white"));

        const QString response = dir.path() + QStringLiteral("/response.json");
        const QString command = dir.path() + QStringLiteral("/hyprctl");
        QFile script(command);
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write("#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        script.close();
        QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QFile reply(response);
        QVERIFY(reply.open(QIODevice::WriteOnly));
        reply.write("{\"int\":12}");
        reply.close();
        Theme rounded(dir.path(), nullptr, command);
        QTRY_COMPARE(rounded.radius(), 12);
    }

    void translatorFallbacksAndPlurals() {
        QTemporaryDir dir;
        QFile language(dir.path() + QStringLiteral("/language"));
        QVERIFY(language.open(QIODevice::WriteOnly));
        language.write("pt-BR\n");
        language.close();
        QFile base(dir.path() + QStringLiteral("/pt.json"));
        QVERIFY(base.open(QIODevice::WriteOnly));
        base.write(R"({"Save":"Guardar","%n minutes":{"one":"%n minuto","other":"%n minutos"}})");
        base.close();
        QFile regional(dir.path() + QStringLiteral("/pt-BR.json"));
        QVERIFY(regional.open(QIODevice::WriteOnly));
        regional.write(R"({"Save":"Salvar"})");
        regional.close();
        Translator translator(dir.path() + QStringLiteral("/language"), dir.path());
        QCOMPARE(translator.language(), QStringLiteral("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QStringLiteral("Salvar"));
        QCOMPARE(translator.translate("Main", "%n minutes", nullptr, 1), QStringLiteral("%n minuto"));
        QCOMPARE(translator.translate("Main", "%n minutes", nullptr, 5), QStringLiteral("%n minutos"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
        QCOMPARE(Translator::pluralCategory("ar", 11), QStringLiteral("many"));
        QCOMPARE(Translator::pluralCategory("ja", 2), QStringLiteral("other"));
    }

    void realGocryptfsLifecycle() {
        if (QStandardPaths::findExecutable(QStringLiteral("gocryptfs")).isEmpty() ||
            !QFileInfo(QStringLiteral("/dev/fuse")).exists())
            QSKIP("gocryptfs or FUSE is not installed");
        QTemporaryDir work;
        const QString cipher = work.path() + QStringLiteral("/cipher");
        const QString mount = work.path() + QStringLiteral("/mount");
        QVERIFY(QDir().mkpath(cipher));
        QVERIFY(QDir().mkpath(mount));
        ConfigStore config(work.path() + QStringLiteral("/config"));
        config.load();
        config.setVault({{QStringLiteral("cipherDir"), cipher},
                         {QStringLiteral("mountDir"), mount},
                         {QStringLiteral("name"), QStringLiteral("Integration")}});
        GocryptfsRunner runner;
        MountTable table;
        FakeNotifier notifier;
        FakeFilePicker picker;
        Backend backend(&config, &runner, &table, &notifier, &picker);
        backend.start();

        backend.createVault(cipher, mount, QStringLiteral("Integration"),
                            QStringLiteral("integration-password"));
        QTRY_VERIFY_WITH_TIMEOUT(backend.state() == QStringLiteral("locked"), 30000);
        QVERIFY(QFile::exists(cipher + QStringLiteral("/gocryptfs.conf")));

        backend.unlock(QStringLiteral("integration-password"));
        QTRY_VERIFY_WITH_TIMEOUT(backend.state() == QStringLiteral("unlocked"), 30000);
        QFile plain(mount + QStringLiteral("/hello.txt"));
        QVERIFY(plain.open(QIODevice::WriteOnly));
        plain.write("secret plaintext");
        plain.close();
        backend.lock();
        QTRY_VERIFY_WITH_TIMEOUT(backend.state() == QStringLiteral("locked"), 15000);
        QVERIFY(!QFile::exists(mount + QStringLiteral("/hello.txt")));
        bool leaked = false;
        QDirIterator iterator(cipher, QDir::Files, QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            const QString path = iterator.next();
            QFile file(path);
            if (file.open(QIODevice::ReadOnly) && file.readAll().contains("secret plaintext"))
                leaked = true;
        }
        QVERIFY(!leaked);
        backend.unlock(QStringLiteral("integration-password"));
        QTRY_VERIFY_WITH_TIMEOUT(backend.state() == QStringLiteral("unlocked"), 30000);
        QFile again(mount + QStringLiteral("/hello.txt"));
        QVERIFY(again.open(QIODevice::ReadOnly));
        QCOMPARE(again.readAll(), QByteArray("secret plaintext"));
        again.close();
        backend.lock();
        QTRY_VERIFY_WITH_TIMEOUT(backend.state() == QStringLiteral("locked"), 15000);
        backend.unlock(QStringLiteral("wrong-password"));
        QTRY_VERIFY_WITH_TIMEOUT(backend.state() == QStringLiteral("locked"), 30000);
        QCOMPARE(backend.errorKind(), QStringLiteral("wrongPassword"));
    }
};

int main(int argc, char **argv) {
    // The real integration test uses this binary as gocryptfs' extpass helper,
    // so the askpass mode must work before Qt Test parses arguments.
    if (argc > 1 && qstrcmp(argv[1], "askpass") == 0) {
        QCoreApplication app(argc, argv);
        QStringList args;
        for (int i = 0; i < argc; ++i)
            args << QString::fromLocal8Bit(argv[i]);
        return Cli::run(args);
    }
    QGuiApplication app(argc, argv);
    PersonalVaultTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "personal_vault_tests.moc"
