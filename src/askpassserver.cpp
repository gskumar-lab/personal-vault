#include "askpassserver.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocalSocket>
#include <QRandomGenerator>
#include <QStandardPaths>

#include <sys/stat.h>
#include <sys/un.h>

AskpassServer::AskpassServer(QObject *parent) : QObject(parent) {}

AskpassServer::~AskpassServer() { stop(); }

bool AskpassServer::start() {
    stop();
    QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtime.isEmpty()) {
        m_fallbackDir.setAutoRemove(true);
        runtime = m_fallbackDir.path();
    }
    QDir base(runtime);
    QString directory = base.filePath(QStringLiteral("personal-vault"));
    if (!QDir().mkpath(directory))
        directory = runtime;
    QFile::setPermissions(directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    // A Unix socket path must fit sun_path; fall back to a shorter temp dir.
    auto socketFits = [](const QString &prefix) {
        const int length = QFile::encodeName(prefix + "/askpass-12345678-12345678.sock").size();
        return length < static_cast<int>(sizeof(sockaddr_un::sun_path));
    };
    if (!socketFits(directory)) {
        m_fallbackDir.setAutoRemove(true);
        if (!m_fallbackDir.isValid() || !socketFits(m_fallbackDir.path()))
            return false;
        directory = m_fallbackDir.path();
        QFile::setPermissions(directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }

    const QString name = QStringLiteral("askpass-%1-%2.sock")
                             .arg(QCoreApplication::applicationPid())
                             .arg(QRandomGenerator::global()->generate(), 0, 16);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(directory + QLatin1Char('/') + name))
        return false;
    m_socketPath = m_server.fullServerName();
    QFile::setPermissions(m_socketPath, QFile::ReadOwner | QFile::WriteOwner);
    connect(&m_server, &QLocalServer::newConnection, this, &AskpassServer::onNewConnection);
    return true;
}

void AskpassServer::stop() {
    disconnect(&m_server, &QLocalServer::newConnection, this, &AskpassServer::onNewConnection);
    m_server.close();
    if (!m_socketPath.isEmpty())
        QFile::remove(m_socketPath);
    m_socketPath.clear();
    while (!m_secrets.isEmpty())
        m_secrets.dequeue().fill(char(0));
}

bool AskpassServer::enqueue(const QByteArray &secret) {
    if (secret.isEmpty() || secret.contains('\n') || secret.contains('\r'))
        return false;
    m_secrets.enqueue(secret);
    return true;
}

void AskpassServer::onNewConnection() {
    QLocalSocket *socket = m_server.nextPendingConnection();
    if (!socket)
        return;
    connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
    if (m_secrets.isEmpty()) {
        socket->disconnectFromServer();
        return;
    }
    QByteArray secret = m_secrets.dequeue();
    QByteArray payload = secret + '\n';
    socket->write(payload);
    socket->flush();
    payload.fill(char(0));
    secret.fill(char(0));
    socket->disconnectFromServer();
}
