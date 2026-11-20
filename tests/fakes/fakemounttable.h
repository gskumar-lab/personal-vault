#pragma once

#include "../../src/mounttable.h"

class FakeMountTable : public MountTable {
    Q_OBJECT

public:
    explicit FakeMountTable(QObject *parent = nullptr) : MountTable(parent) {}

    MountState probe(const QString &) const override { return state; }
    bool isGocryptfsAt(const QString &) const override { return gocryptfsAt && !forceNotGocryptfs; }
    QString sourceAt(const QString &) const override { return source; }
    QStringList mountedElsewhere(const QString &, const QString &) const override { return elsewhere; }

    MountState state = MountState::Unmounted;
    bool gocryptfsAt = true;
    bool forceNotGocryptfs = false;
    QString source;
    QStringList elsewhere;
};
