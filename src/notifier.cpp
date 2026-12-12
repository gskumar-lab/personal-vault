#include "notifier.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>

namespace {
const QString kService = QStringLiteral("org.freedesktop.Notifications");
const QString kPath = QStringLiteral("/org/freedesktop/Notifications");
const QString kInterface = QStringLiteral("org.freedesktop.Notifications");
}  // namespace

Notifier::Notifier(QObject *parent) : QObject(parent) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    m_registered = bus.interface()->isServiceRegistered(kService).value();
    bus.connect(kService, kPath, kInterface, QStringLiteral("ActionInvoked"), this,
                SLOT(actionInvoked(uint,QString)));
}

bool Notifier::available() const { return m_registered && QDBusConnection::sessionBus().isConnected(); }

uint Notifier::notify(const QString &summary, const QString &body, int urgency,
                      const QStringList &actions) {
    if (!available())
        return 0;
    QDBusInterface interface(kService, kPath, kInterface, QDBusConnection::sessionBus());
    QVariantMap hints;
    hints.insert(QStringLiteral("desktop-entry"), QStringLiteral("personal-vault"));
    hints.insert(QStringLiteral("urgency"), urgency);
    QDBusReply<uint> reply = interface.call(QStringLiteral("Notify"), QStringLiteral("Personal Vault"),
                                            0U, QStringLiteral("personal-vault"), summary, body,
                                            actions, hints, -1);
    return reply.isValid() ? reply.value() : 0U;
}

void Notifier::actionInvoked(uint id, const QString &key) {
    if (key == QLatin1String("dismiss")) {
        if (available() && id != 0) {
            QDBusInterface interface(kService, kPath, kInterface, QDBusConnection::sessionBus());
            interface.asyncCall(QStringLiteral("CloseNotification"), id);
        }
        return;
    }
    if (!key.isEmpty())
        emit action(key);
}
