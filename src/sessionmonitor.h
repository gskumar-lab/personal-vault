#pragma once

#include <QDBusConnection>
#include <QObject>

// Watches logind's Lock and PrepareForSleep signals on the system bus.
class SessionMonitor : public QObject {
    Q_OBJECT

public:
    explicit SessionMonitor(QObject *parent = nullptr);
    bool available() const;

public slots:
    void onLock();
    void onPrepareForSleep(bool sleeping);

signals:
    void sessionLocked();
    void sleeping(bool sleeping);
};
