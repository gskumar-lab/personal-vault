// Portal picker adapted from Omacut (MIT, David Heinemeier Hansson).
#include "portalfilepicker.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QUrl>
#include <QVariantMap>

namespace {
const QString kService = QStringLiteral("org.freedesktop.portal.Desktop");
const QString kPath = QStringLiteral("/org/freedesktop/portal/desktop");
const QString kInterface = QStringLiteral("org.freedesktop.portal.FileChooser");
const QString kRequestInterface = QStringLiteral("org.freedesktop.portal.Request");
}  // namespace

PortalFilePicker::PortalFilePicker(QObject *parent) : FilePicker(parent) {}

bool PortalFilePicker::available() const {
    auto bus = QDBusConnection::sessionBus();
    return bus.isConnected() && bus.interface()->isServiceRegistered(kService).value();
}

void PortalFilePicker::pickDirectory(const QString &purpose, const QString &title,
                                     const QString &startPath) {
    Q_UNUSED(startPath)
    if (!available()) {
        emit pickFailed(purpose, QStringLiteral("File chooser portal is not available."));
        return;
    }
    if (!m_currentHandle.isEmpty()) {
        emit pickFailed(purpose, QStringLiteral("Another folder picker is still open."));
        return;
    }

    const QString token = QStringLiteral("personalvault_%1_%2")
                              .arg(++m_counter)
                              .arg(QRandomGenerator::global()->generate(), 0, 16);
    QVariantMap options;
    options.insert(QStringLiteral("multiple"), false);
    options.insert(QStringLiteral("directory"), true);
    options.insert(QStringLiteral("modal"), true);
    options.insert(QStringLiteral("handle_token"), token);

    QDBusInterface interface(kService, kPath, kInterface, QDBusConnection::sessionBus());
    QDBusReply<QDBusObjectPath> reply =
        interface.call(QStringLiteral("OpenFile"), QString(), title, options);
    if (!reply.isValid()) {
        emit pickFailed(purpose, reply.error().message());
        return;
    }
    const QString handle = reply.value().path();
    if (handle.isEmpty()) {
        emit pickFailed(purpose, QStringLiteral("The file chooser did not return a handle."));
        return;
    }

    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(120000);
    m_requests.insert(handle, PortalRequest{purpose, timer});
    m_currentHandle = handle;
    connect(timer, &QTimer::timeout, this, [this, handle] {
        if (!m_requests.contains(handle))
            return;
        const QString failedPurpose = m_requests.take(handle).purpose;
        if (m_currentHandle == handle)
            m_currentHandle.clear();
        emit pickFailed(failedPurpose, QStringLiteral("The file chooser timed out."));
    });
    timer->start();
    QDBusConnection::sessionBus().connect(QString(), handle, kRequestInterface,
                                          QStringLiteral("Response"), this,
                                          SLOT(onResponse(uint,QVariantMap)));
}

void PortalFilePicker::onResponse(uint code, const QVariantMap &results) {
    const QString handle = m_currentHandle;
    if (handle.isEmpty() || !m_requests.contains(handle))
        return;
    const PortalRequest request = m_requests.take(handle);
    m_currentHandle.clear();
    if (request.timeout) {
        request.timeout->stop();
        request.timeout->deleteLater();
    }
    if (code != 0) {
        emit pickFailed(request.purpose, QStringLiteral("No folder was selected."));
        return;
    }
    const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
    for (const auto &uri : uris) {
        const QUrl url(uri);
        if (!url.isLocalFile())
            continue;
        const QString path = url.toLocalFile();
        if (QFileInfo(path).isDir()) {
            emit directoryPicked(request.purpose, path);
            return;
        }
    }
    emit pickFailed(request.purpose, QStringLiteral("No local folder was selected."));
}
