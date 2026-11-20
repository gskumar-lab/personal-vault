#pragma once

#include <QLocalServer>
#include <QObject>
#include <QQueue>
#include <QString>
#include <QTemporaryDir>

// Private one-operation Unix socket used as gocryptfs' -extpass channel.
// The password never touches argv, the environment, or disk.
class AskpassServer : public QObject {
    Q_OBJECT

public:
    explicit AskpassServer(QObject *parent = nullptr);
    ~AskpassServer() override;

    bool start();
    void stop();
    bool enqueue(const QByteArray &secret);
    QString socketPath() const { return m_socketPath; }
    int pending() const { return m_secrets.size(); }

private slots:
    void onNewConnection();

private:
    QLocalServer m_server;
    QQueue<QByteArray> m_secrets;
    QString m_socketPath;
    QTemporaryDir m_fallbackDir;
};
