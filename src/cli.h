#pragma once

#include <QStringList>

namespace Cli {

// Returns true for invocations that must never create a GUI.
bool isCliRequest(const QStringList &arguments);
int run(const QStringList &arguments);

}  // namespace Cli
