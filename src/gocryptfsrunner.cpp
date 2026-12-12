#include "gocryptfsrunner.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

#include <memory>

#if defined(Q_OS_LINUX)
#include <signal.h>
#include <sys/prctl.h>
#endif

namespace {
constexpr int kMaxDiagnosticBytes = 64 * 1024;

void setParentDeathSignal() {
#if defined(Q_OS_LINUX)
    // If the GUI dies, gocryptfs is told to stop instead of leaving a
    // decrypting process behind. SIGKILL of the app is covered by the repair
    // flow if FUSE still ends up stale.
    ::prctl(PR_SET_PDEATHSIG, SIGTERM);
#endif
}
}  // namespace

GocryptfsRunner::GocryptfsRunner(QObject *parent) : QObject(parent) {
    detect();
    m_mountTimeout.setSingleShot(true);
    m_mountKillTimer.setSingleShot(true);
    connect(&m_mountTimeout, &QTimer::timeout, this, [this] {
        if (!m_mountProcess)
            return;
        emit operationFinished(m_mountOp, -1, QStringLiteral("gocryptfs did not finish mounting"), false);
        stopMount(true);
    });
    connect(&m_mountKillTimer, &QTimer::timeout, this, [this] {
        if (m_mountProcess && m_mountProcess->state() != QProcess::NotRunning)
            m_mountProcess->kill();
    });
}

GocryptfsRunner::~GocryptfsRunner() {
    stopMount(true);
    for (auto *command : m_commands) {
        if (command->process && command->process->state() != QProcess::NotRunning)
            command->process->kill();
        delete command;
    }
    m_commands.clear();
}

void GocryptfsRunner::detect() {
    const QString gocryptfs = QStandardPaths::findExecutable(QStringLiteral("gocryptfs"));
    const QString fusermount = QStandardPaths::findExecutable(QStringLiteral("fusermount3"));
    const QString lsof = QStandardPaths::findExecutable(QStringLiteral("lsof"));
    QFile fuse(QStringLiteral("/dev/fuse"));
    const bool fuseAvailable = fuse.open(QIODevice::ReadOnly) || QFileInfo(QStringLiteral("/dev/fuse")).isReadable();
    fuse.close();
    const bool changed = gocryptfs != m_gocryptfs || fusermount != m_fusermount ||
                         lsof != m_lsof || fuseAvailable != m_fuse;
    m_gocryptfs = gocryptfs;
    m_fusermount = fusermount;
    m_lsof = lsof;
    m_fuse = fuseAvailable;
    if (changed)
        emit dependenciesChanged();
}

void GocryptfsRunner::checkVersion() {
    if (!available())
        return;
    startCommand(QStringLiteral("version"), m_gocryptfs, {QStringLiteral("-version")}, 10000);
}

QStringList GocryptfsRunner::buildMountArgs(const QString &self, const QString &socket,
                                            const QString &cipherDir, const QString &mountDir,
                                            int idleMinutes, bool foreground) {
    QStringList args;
    if (foreground)
        args << QStringLiteral("-fg");
    args << QStringLiteral("-nosyslog");
    if (idleMinutes > 0)
        args << QStringLiteral("-idle") << QString::number(idleMinutes) + QStringLiteral("m");
    args << QStringLiteral("-extpass") << self
         << QStringLiteral("-extpass") << QStringLiteral("askpass")
         << QStringLiteral("-extpass") << socket;
    args << QStringLiteral("--") << cipherDir << mountDir;
    return args;
}

QStringList GocryptfsRunner::buildInitArgs(const QString &self, const QString &socket,
                                           const QString &cipherDir) {
    QStringList args{QStringLiteral("-init")};
    args << QStringLiteral("-extpass") << self
         << QStringLiteral("-extpass") << QStringLiteral("askpass")
         << QStringLiteral("-extpass") << socket;
    args << QStringLiteral("--") << cipherDir;
    return args;
}

QString GocryptfsRunner::mapExitCode(int exitCode) {
    switch (exitCode) {
        case 1: return QStringLiteral("processFailed");
        case 6: return QStringLiteral("cipherNotEmpty");
        case 7: return QStringLiteral("processFailed");
        case 8: return QStringLiteral("configUnreadable");
        case 9: return QStringLiteral("readPassword");
        case 10: return QStringLiteral("mountNotEmpty");
        case 11: return QStringLiteral("processFailed");
        case 12: return QStringLiteral("wrongPassword");
        case 13: return QStringLiteral("processFailed");
        case 15: return QStringLiteral("processFailed");
        case 19: return QStringLiteral("fuseFailed");
        case 22: return QStringLiteral("passwordEmpty");
        case 23: return QStringLiteral("missingConfig");
        case 24: return QStringLiteral("permission");
        case 26: return QStringLiteral("processFailed");
        case 27: return QStringLiteral("processFailed");
        case 31: return QStringLiteral("processFailed");
        default: return QStringLiteral("processFailed");
    }
}

QVariantList GocryptfsRunner::parseLsof(const QByteArray &output) {
    QList<int> order;
    QHash<int, QString> names;
    for (const QByteArray &line : output.split('\n')) {
        if (line.isEmpty())
            continue;
        const char kind = line.at(0);
        const QByteArray value = line.mid(1);
        if (kind == 'p') {
            bool ok = false;
            const int pid = value.toInt(&ok);
            if (!ok || pid <= 0)
                continue;
            if (!names.contains(pid)) {
                names.insert(pid, QString());
                order.append(pid);
            }
        } else if (kind == 'c' && !order.isEmpty()) {
            const int pid = order.last();
            if (names.value(pid).isEmpty())
                names.insert(pid, QString::fromUtf8(value));
        }
    }
    QVariantList holders;
    for (int pid : order) {
        QVariantMap holder;
        holder.insert(QStringLiteral("pid"), pid);
        QString name = names.value(pid);
        QString cmd = name;
        QFile cmdline(QStringLiteral("/proc/%1/cmdline").arg(pid));
        if (cmdline.open(QIODevice::ReadOnly)) {
            QString resolved = QString::fromUtf8(cmdline.readAll());
            resolved.replace(QChar('\0'), QStringLiteral(" "));
            resolved = resolved.trimmed();
            if (!resolved.isEmpty()) {
                cmd = resolved;
                name = resolved.section(QLatin1Char(' '), 0, 0).section(QLatin1Char('/'), -1);
            }
        }
        if (name.size() > 120)
            name.truncate(120);
        if (cmd.size() > 120)
            cmd.truncate(120);
        holder.insert(QStringLiteral("name"), name);
        holder.insert(QStringLiteral("cmd"), cmd);
        holders.append(holder);
    }
    return holders;
}

void GocryptfsRunner::appendOutput(RunnerCommand *command) {
    if (!command)
        return;
    command->errorOutput += command->process->readAllStandardError();
    command->output += command->process->readAllStandardOutput();
    if (command->errorOutput.size() > kMaxDiagnosticBytes)
        command->errorOutput.truncate(kMaxDiagnosticBytes);
    if (command->output.size() > kMaxDiagnosticBytes)
        command->output.truncate(kMaxDiagnosticBytes);
}

RunnerCommand *GocryptfsRunner::startCommand(const QString &op, const QString &program,
                                             const QStringList &arguments, int timeoutMs) {
    auto *command = new RunnerCommand;
    command->op = op;
    command->process = new QProcess(this);
    command->process->setProcessChannelMode(QProcess::SeparateChannels);
    command->process->setWorkingDirectory(QDir::homePath());
    command->process->setChildProcessModifier(setParentDeathSignal);
    command->timeout = new QTimer(this);
    command->timeout->setSingleShot(true);
    m_commands.append(command);

    connect(command->process, &QProcess::readyReadStandardError, this,
            [this, command] { appendOutput(command); });
    connect(command->process, &QProcess::readyReadStandardOutput, this,
            [this, command] { appendOutput(command); });
    connect(command->timeout, &QTimer::timeout, this, [this, command] {
        if (!m_commands.contains(command))
            return;
        m_commands.removeAll(command);
        const QString message = command->op == QStringLiteral("version")
                                    ? QStringLiteral("version check timed out")
                                    : QStringLiteral("lsof timed out");
        emit operationFinished(command->op, -1, message, false);
        if (command->process->state() != QProcess::NotRunning)
            command->process->kill();
        command->timeout->stop();
        disconnect(command->process, nullptr, this, nullptr);
        disconnect(command->timeout, nullptr, this, nullptr);
        command->process->deleteLater();
        command->timeout->deleteLater();
        delete command;
    });
    connect(command->process, &QProcess::errorOccurred, this,
            [this, command](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) {
                    emit processError(command->op, command->process->errorString());
                    emit operationFinished(command->op, -1, command->process->errorString(), false);
                }
            });
    connect(command->process, &QProcess::finished, this,
            [this, command](int code, QProcess::ExitStatus status) {
                if (!m_commands.contains(command))
                    return;
                m_commands.removeAll(command);
                command->timeout->stop();
                appendOutput(command);
                const QString error = QString::fromUtf8(command->errorOutput).trimmed();
                const bool crashed = status != QProcess::NormalExit;
                if (command->op == QStringLiteral("version")) {
                    const QString raw = QString::fromUtf8(command->output).section(QLatin1Char(';'), 0, 0).trimmed();
                    QString parsed = raw.section(QLatin1Char(' '), -1);
                    if (parsed.startsWith(QLatin1Char('v')))
                        parsed.remove(0, 1);
                    if (!parsed.isEmpty()) {
                        m_version = parsed;
                        emit versionReady(parsed);
                    }
                } else if (command->op == QStringLiteral("holders")) {
                    const auto holders = parseLsof(command->output);
                    emit holdersReady(holders, holders.size());
                }
                emit operationFinished(command->op, crashed ? -1 : code, error, crashed);
                disconnect(command->process, nullptr, this, nullptr);
                disconnect(command->timeout, nullptr, this, nullptr);
                command->process->deleteLater();
                command->timeout->deleteLater();
                delete command;
            });
    command->process->start(program, arguments);
    command->timeout->start(timeoutMs);
    return command;
}

bool GocryptfsRunner::mount(const QString &cipherDir, const QString &mountDir,
                            const QList<QByteArray> &secrets, int idleMinutes) {
    if (!available()) {
        emit processError(QStringLiteral("unlock"), QStringLiteral("gocryptfs is not installed"));
        return false;
    }
    if (!m_askpass.start()) {
        emit processError(QStringLiteral("unlock"), QStringLiteral("Could not create askpass socket"));
        return false;
    }
    for (const auto &secret : secrets) {
        if (!m_askpass.enqueue(secret)) {
            m_askpass.stop();
            emit processError(QStringLiteral("unlock"), QStringLiteral("Invalid password"));
            return false;
        }
    }
    // Run gocryptfs in daemon mode (foreground = false) so the vault can stay
    // open if the user quits the app without locking.
    startMount(QStringLiteral("unlock"),
               buildMountArgs(QCoreApplication::applicationFilePath(), m_askpass.socketPath(),
                              cipherDir, mountDir, idleMinutes, false));
    return true;
}

bool GocryptfsRunner::init(const QString &cipherDir, const QList<QByteArray> &secrets) {
    if (!available()) {
        emit processError(QStringLiteral("create"), QStringLiteral("gocryptfs is not installed"));
        return false;
    }
    if (!m_askpass.start()) {
        emit processError(QStringLiteral("create"), QStringLiteral("Could not create askpass socket"));
        return false;
    }
    for (const auto &secret : secrets) {
        if (!m_askpass.enqueue(secret)) {
            m_askpass.stop();
            emit processError(QStringLiteral("create"), QStringLiteral("Invalid password"));
            return false;
        }
    }
    startMount(QStringLiteral("create"),
               buildInitArgs(QCoreApplication::applicationFilePath(), m_askpass.socketPath(), cipherDir));
    return true;
}

void GocryptfsRunner::startMount(const QString &op, const QStringList &arguments) {
    // Stop any previous decryptor, but keep the askpass server that mount()
    // and init() prepared for this operation.
    stopMountProcess(true);
    m_mountOp = op;
    auto handled = std::make_shared<bool>(false);
    m_mountProcess = new QProcess(this);
    m_mountProcess->setProcessChannelMode(QProcess::SeparateChannels);
    m_mountProcess->setWorkingDirectory(QDir::homePath());
    m_mountProcess->setChildProcessModifier(setParentDeathSignal);
    auto errors = std::make_shared<QByteArray>();

    connect(m_mountProcess, &QProcess::readyReadStandardError, this,
            [this, errors] {
        *errors += m_mountProcess->readAllStandardError();
        if (errors->size() > kMaxDiagnosticBytes)
            errors->truncate(kMaxDiagnosticBytes);
    });
    connect(m_mountProcess, &QProcess::started, this, [this] { emit processStarted(m_mountOp); });
    connect(m_mountProcess, &QProcess::errorOccurred, this,
            [this, handled](QProcess::ProcessError error) {
                if (error != QProcess::FailedToStart || *handled)
                    return;
                *handled = true;
                m_mountTimeout.stop();
                emit processError(m_mountOp, m_mountProcess->errorString());
                emit operationFinished(m_mountOp, -1, m_mountProcess->errorString(), false);
                m_askpass.stop();
            });
    connect(m_mountProcess, &QProcess::finished, this,
            [this, handled, errors](int code, QProcess::ExitStatus status) {
                if (*handled)
                    return;
                *handled = true;
                m_mountTimeout.stop();
                m_mountKillTimer.stop();
                emit operationFinished(m_mountOp, status == QProcess::NormalExit ? code : -1,
                                       QString::fromUtf8(*errors).trimmed(),
                                       status != QProcess::NormalExit);
                m_askpass.stop();
            });
    m_mountProcess->start(m_gocryptfs, arguments);
    m_mountTimeout.start(120000);
}

bool GocryptfsRunner::unmount(const QString &mountDir, bool lazy, const QString &op) {
    if (m_fusermount.isEmpty()) {
        emit processError(op, QStringLiteral("fusermount3 is not installed"));
        return false;
    }
    startCommand(op, m_fusermount, {QString(lazy ? "-uz" : "-u"), mountDir}, 15000);
    return true;
}

void GocryptfsRunner::collectHolders(const QString &mountDir) {
    if (m_lsof.isEmpty()) {
        emit holdersReady(QVariantList(), 0);
        return;
    }
    startCommand(QStringLiteral("holders"), m_lsof,
                 {QStringLiteral("-w"), QStringLiteral("-Fpcn"), QStringLiteral("+f"),
                  QStringLiteral("--"), mountDir},
                 10000);
}

bool GocryptfsRunner::mountProcessRunning() const {
    return m_mountProcess && m_mountProcess->state() != QProcess::NotRunning;
}

void GocryptfsRunner::stopMount(bool expected) {
    stopMountProcess(expected);
    m_askpass.stop();
}

void GocryptfsRunner::stopMountProcess(bool expected) {
    m_mountTimeout.stop();
    m_mountKillTimer.stop();
    if (!m_mountProcess)
        return;
    QProcess *process = m_mountProcess;
    m_mountProcess = nullptr;
    disconnect(process, nullptr, this, nullptr);
    if (process->state() != QProcess::NotRunning) {
        if (expected)
            process->kill();
        else
            process->terminate();
    }
    process->deleteLater();
}
