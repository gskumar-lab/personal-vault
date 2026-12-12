#pragma once

#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

#include "askpassserver.h"

struct RunnerCommand {
    QString op;
    QProcess *process = nullptr;
    QTimer *timeout = nullptr;
    QByteArray errorOutput;
    QByteArray output;
    bool crashed = false;
};

// Owns the foreground gocryptfs process and the short-lived commands. All
// behavior is virtual so tests can inject a fake runner.
class GocryptfsRunner : public QObject {
    Q_OBJECT

public:
    explicit GocryptfsRunner(QObject *parent = nullptr);
    ~GocryptfsRunner() override;

    virtual void detect();
    virtual bool available() const { return !m_gocryptfs.isEmpty(); }
    virtual QString gocryptfsPath() const { return m_gocryptfs; }
    virtual bool fuseAvailable() const { return m_fuse; }
    virtual bool lsofAvailable() const { return !m_lsof.isEmpty(); }
    virtual QString version() const { return m_version; }

    virtual void checkVersion();
    virtual bool mount(const QString &cipherDir, const QString &mountDir,
                       const QList<QByteArray> &secrets, int idleMinutes);
    virtual bool init(const QString &cipherDir, const QList<QByteArray> &secrets);
    virtual bool unmount(const QString &mountDir, bool lazy, const QString &op);
    virtual void collectHolders(const QString &mountDir);
    virtual void stopMount(bool expected);
    virtual bool mountProcessRunning() const;

    static QStringList buildMountArgs(const QString &self, const QString &socket,
                                      const QString &cipherDir, const QString &mountDir,
                                      int idleMinutes, bool foreground = true);
    static QStringList buildInitArgs(const QString &self, const QString &socket,
                                     const QString &cipherDir);
    static QString mapExitCode(int exitCode);
    static QVariantList parseLsof(const QByteArray &output);

signals:
    void operationFinished(const QString &op, int exitCode, const QString &errorOutput, bool crashed);
    void processStarted(const QString &op);
    void processError(const QString &op, const QString &errorString);
    void dependenciesChanged();
    void versionReady(const QString &version);
    void holdersReady(const QVariantList &holders, int total);

private:
    void appendOutput(RunnerCommand *command);
    void finishCommand(RunnerCommand *command, int exitCode, bool crashed, const QString &fallbackError);
    RunnerCommand *startCommand(const QString &op, const QString &program, const QStringList &arguments,
                                int timeoutMs);
    void startMount(const QString &op, const QStringList &arguments);
    void stopMountProcess(bool expected);

    AskpassServer m_askpass;
    QString m_gocryptfs;
    QString m_fusermount;
    QString m_lsof;
    bool m_fuse = false;
    QString m_version;
    QProcess *m_mountProcess = nullptr;
    QTimer m_mountTimeout;
    QTimer m_mountKillTimer;
    QString m_mountOp;
    QList<RunnerCommand *> m_commands;
};
