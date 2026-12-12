#include "singleinstance.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QLocalSocket>
#include <QStandardPaths>

#include <unistd.h>

SingleInstance::SingleInstance(QObject *parent) : QObject(parent) {}

bool SingleInstance::acquire() {
    QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtime.isEmpty())
        runtime = QDir::tempPath();
    const QString name = QStringLiteral("personal-vault-%1").arg(QCoreApplication::applicationPid());
    // Use a uid-scoped socket so different users do not collide.
    const QString uid = QString::number(::getuid());
    m_socketPath = runtime + QStringLiteral("/personal-vault-%1.sock").arg(uid);
    Q_UNUSED(name)

    QLocalSocket probe;
    probe.connectToServer(m_socketPath);
    if (probe.waitForConnected(200)) {
        probe.write("activate\n");
        probe.flush();
        probe.waitForBytesWritten(200);
        return false;
    }
    QFile::remove(m_socketPath);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(m_socketPath)) {
        m_socketPath.clear();
        return true;
    }
    QFile::setPermissions(m_socketPath, QFile::ReadOwner | QFile::WriteOwner);
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (auto *socket = m_server.nextPendingConnection()) {
            socket->waitForReadyRead(200);
            const QString message = QString::fromUtf8(socket->readAll());
            socket->disconnectFromServer();
            socket->deleteLater();
            if (message.contains(QStringLiteral("activate")))
                emit activateRequested();
        }
    });
    return true;
}
