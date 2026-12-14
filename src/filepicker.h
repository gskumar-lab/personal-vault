#pragma once

#include <QObject>
#include <QString>

// Abstract directory picker. The portal implementation never uses QFileDialog;
// tests inject a fake that emits the same signals.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~FilePicker() = default;

    virtual bool available() const = 0;
    virtual void pickDirectory(const QString &purpose, const QString &title,
                               const QString &startPath) = 0;
    virtual void pickFile(const QString &purpose, const QString &title,
                          const QString &startPath) = 0;

signals:
    void directoryPicked(const QString &purpose, const QString &path);
    void filePicked(const QString &purpose, const QString &path);
    void pickFailed(const QString &purpose, const QString &message);
};
