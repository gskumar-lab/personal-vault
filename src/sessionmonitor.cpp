#include "sessionmonitor.h"

#include <QDBusConnection>

SessionMonitor::SessionMonitor(QObject *parent) : QObject(parent) {
    auto bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;
    bus.connect(QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
                QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("Lock"), this,
                SLOT(onLock()));
    bus.connect(QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
                QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("PrepareForSleep"),
                this, SLOT(onPrepareForSleep(bool)));
}

bool SessionMonitor::available() const { return QDBusConnection::systemBus().isConnected(); }

void SessionMonitor::onLock() { emit sessionLocked(); }

void SessionMonitor::onPrepareForSleep(bool asleep) { emit sleeping(asleep); }
