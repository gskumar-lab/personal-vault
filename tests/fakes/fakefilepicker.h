#pragma once

#include "../../src/filepicker.h"

class FakeFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit FakeFilePicker(QObject *parent = nullptr) : FilePicker(parent) {}

    bool available() const override { return true; }
    void pickDirectory(const QString &purpose, const QString &, const QString &) override {
        lastPurpose = purpose;
        if (failNext)
            emit pickFailed(purpose, QStringLiteral("picker failed"));
        else
            emit directoryPicked(purpose, QStringLiteral("/tmp/picked"));
    }
    void pickFile(const QString &purpose, const QString &, const QString &) override {
        lastPurpose = purpose;
        if (failNext)
            emit pickFailed(purpose, QStringLiteral("picker failed"));
        else
            emit filePicked(purpose, QStringLiteral("/tmp/picked.tar.gz"));
    }

    QString lastPurpose;
    bool failNext = false;
};
