#pragma once

#include <QLocalServer>
#include <QObject>
#include <QString>

// Second launches send "activate" to the primary instance and exit.
class SingleInstance : public QObject {
    Q_OBJECT

public:
    explicit SingleInstance(QObject *parent = nullptr);
    bool acquire();

signals:
    void activateRequested();

private:
    QLocalServer m_server;
    QString m_socketPath;
};
