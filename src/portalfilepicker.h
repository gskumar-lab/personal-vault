#pragma once

#include <QDBusObjectPath>
#include <QHash>
#include <QObject>
#include <QString>
#include <QTimer>

#include "filepicker.h"

struct PortalRequest {
    QString purpose;
    bool directory = true;
    QTimer *timeout = nullptr;
};

// org.freedesktop.portal.FileChooser.OpenFile.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);

    bool available() const override;
    void pickDirectory(const QString &purpose, const QString &title,
                       const QString &startPath) override;
    void pickFile(const QString &purpose, const QString &title,
                  const QString &startPath) override;

private slots:
    void onResponse(uint code, const QVariantMap &results);

private:
    void startRequest(const QString &purpose, const QString &title, bool directory);
    QHash<QString, PortalRequest> m_requests;
    QString m_currentHandle;
    int m_counter = 0;
};
