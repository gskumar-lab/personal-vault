#pragma once

#include "../../src/notifier.h"

class FakeNotifier : public Notifier {
    Q_OBJECT

public:
    explicit FakeNotifier(QObject *parent = nullptr) : Notifier(parent) {}

    bool available() const override { return availableOverride; }
    uint notify(const QString &summary, const QString &body, int urgency,
                const QStringList &actions) override {
        ++count;
        lastSummary = summary;
        lastBody = body;
        lastUrgency = urgency;
        lastActions = actions;
        return static_cast<uint>(count);
    }

    bool availableOverride = true;
    int count = 0;
    QString lastSummary;
    QString lastBody;
    int lastUrgency = 0;
    QStringList lastActions;
};
