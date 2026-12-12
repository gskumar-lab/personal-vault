#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantMap>

// D-Bus desktop notifications. Missing service is a silent no-op.
class Notifier : public QObject {
    Q_OBJECT

public:
    explicit Notifier(QObject *parent = nullptr);

    virtual bool available() const;
    // actions is an alternating list of (key, localized label) pairs per
    // org.freedesktop.Notifications.Notify.
    virtual uint notify(const QString &summary, const QString &body, int urgency,
                        const QStringList &actions = {});

public slots:
    void actionInvoked(uint id, const QString &key);

signals:
    void action(const QString &key);
    void availabilityChanged();

private:
    bool m_registered = false;
};
