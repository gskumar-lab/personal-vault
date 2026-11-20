#pragma once

#include <QDir>
#include <QFile>
#include <QObject>
#include <QTimer>

#include "../../src/gocryptfsrunner.h"

// Drives Backend without spawning processes. Tests set the exit code and
// whether the operation finishes immediately.
class FakeGocryptfsRunner : public GocryptfsRunner {
    Q_OBJECT

public:
    explicit FakeGocryptfsRunner(QObject *parent = nullptr) : GocryptfsRunner(parent) {
        m_availableOverride = true;
        m_fuseOverride = true;
    }

    bool available() const override { return m_availableOverride; }
    bool fuseAvailable() const override { return m_fuseOverride; }
    bool lsofAvailable() const override { return true; }
    QString gocryptfsPath() const override { return QStringLiteral("/usr/bin/gocryptfs"); }
    QString version() const override { return QStringLiteral("2.6.1"); }
    bool mountProcessRunning() const override { return m_processRunning; }

    void checkVersion() override { emit versionReady(version()); }

    bool mount(const QString &cipher, const QString &mount, const QList<QByteArray> &secrets,
               int idle) override {
        lastOp = QStringLiteral("unlock");
        lastCipher = cipher;
        lastMount = mount;
        lastSecrets = secrets.size();
        lastIdle = idle;
        if (failToStart) {
            emit processError(lastOp, QStringLiteral("fake start failure"));
            return false;
        }
        m_processRunning = !autoFinish;
        if (autoFinish)
            emitWhenReady();
        return true;
    }

    bool init(const QString &cipher, const QList<QByteArray> &secrets) override {
        lastOp = QStringLiteral("create");
        lastCipher = cipher;
        lastSecrets = secrets.size();
        if (createConfigOnInit) {
            QDir().mkpath(cipher);
            QFile file(cipher + QStringLiteral("/gocryptfs.conf"));
            if (file.open(QIODevice::WriteOnly))
                file.write("{}");
        }
        if (autoFinish)
            emitWhenReady();
        return true;
    }

    bool unmount(const QString &mount, bool lazy, const QString &op) override {
        lastOp = op;
        lastMount = mount;
        lastLazy = lazy;
        if (autoFinish)
            emitWhenReady();
        return true;
    }

    void collectHolders(const QString &) override { emit holdersReady(holdersToReturn, holdersToReturn.size()); }
    void stopMount(bool) override { m_processRunning = false; }

    void emitWhenReady() {
        QTimer::singleShot(0, this, [this] {
            emit operationFinished(lastOp, exitCode, errorOutput, crashed);
        });
    }

    bool m_availableOverride = true;
    bool m_fuseOverride = true;
    bool m_processRunning = false;
    bool autoFinish = true;
    bool createConfigOnInit = true;
    bool failToStart = false;
    bool crashed = false;
    int exitCode = 0;
    int lastSecrets = 0;
    int lastIdle = 0;
    bool lastLazy = false;
    QString lastOp;
    QString lastCipher;
    QString lastMount;
    QString errorOutput;
    QVariantList holdersToReturn;
};
