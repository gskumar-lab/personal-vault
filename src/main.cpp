// gocryptfs-ui — one window for one encrypted vault.

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QUrl>

#include <sys/resource.h>

#include "backend.h"
#include "cli.h"
#include "configstore.h"
#include "gocryptfsrunner.h"
#include "mounttable.h"
#include "notifier.h"
#include "portalfilepicker.h"
#include "sessionmonitor.h"
#include "singleinstance.h"
#include "theme.h"
#include "translator.h"

namespace {
void disableCoreDumps() {
    struct rlimit limit {};
    limit.rlim_cur = 0;
    limit.rlim_max = 0;
    setrlimit(RLIMIT_CORE, &limit);
}
}  // namespace

int main(int argc, char *argv[]) {
    disableCoreDumps();

    // QCoreApplication::arguments() is not available until an application
    // object exists; build the CLI view of argv before choosing GUI vs CLI.
    QStringList arguments;
    arguments.reserve(argc);
    for (int i = 0; i < argc; ++i)
        arguments.append(QString::fromLocal8Bit(argv[i]));
    if (Cli::isCliRequest(arguments)) {
        QCoreApplication app(argc, argv);
        app.setApplicationName(QStringLiteral("gocryptfs-ui"));
        app.setApplicationVersion(QStringLiteral("0.1.0"));
        return Cli::run(arguments);
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("gocryptfs-ui"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setDesktopFileName(QStringLiteral("gocryptfs-ui"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("gocryptfs-ui"),
                                       QIcon(QStringLiteral(":/gocryptfs-ui.svg"))));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    Translator translator;
    app.installTranslator(&translator);
    Theme theme;

    SingleInstance singleInstance;
    if (!singleInstance.acquire())
        return 0;

    ConfigStore config;
    GocryptfsRunner runner;
    MountTable mountTable;
    Notifier notifier;
    PortalFilePicker picker;
    SessionMonitor session;
    Backend backend(&config, &runner, &mountTable, &notifier, &picker, &session);

    config.load();
    config.importLegacyIfNeeded();

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    QObject::connect(&singleInstance, &SingleInstance::activateRequested, &backend,
                     &Backend::requestActivation);
    QObject::connect(&backend, &Backend::activateRequested, engine.rootObjects().first(),
                     [&engine] {
                         for (auto *object : engine.rootObjects()) {
                             if (auto *window = qobject_cast<QQuickWindow *>(object)) {
                                 window->showNormal();
                                 window->raise();
                                 window->requestActivate();
                             }
                         }
                     });
    QObject::connect(&notifier, &Notifier::action, &backend, [&backend](const QString &key) {
        if (key == QLatin1String("open"))
            backend.openVaultFolder();
    });

    backend.start();
    return app.exec();
}
