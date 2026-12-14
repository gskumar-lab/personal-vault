// personal-vault — one window for one encrypted vault.

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <QTimer>
#include <QUrl>

#include <csignal>
#include <fcntl.h>
#include <sys/resource.h>
#include <unistd.h>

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

// A self-pipe keeps the signal handler async-signal-safe: it only writes one
// byte, and Qt handles the real work on the event loop.
int signalPipe[2] = {-1, -1};

void exitSignalHandler(int) {
    const char byte = 1;
    const ssize_t written = ::write(signalPipe[1], &byte, 1);
    Q_UNUSED(written);
}

bool installExitSignalHandlers() {
    if (::pipe(signalPipe) != 0)
        return false;
    // The write end stays open in this process, so a draining read must not
    // block waiting for EOF. Drain the nonblocking read end instead.
    const int flags = ::fcntl(signalPipe[0], F_GETFL, 0);
    if (flags >= 0)
        ::fcntl(signalPipe[0], F_SETFL, flags | O_NONBLOCK);
    struct sigaction action {};
    action.sa_handler = exitSignalHandler;
    sigemptyset(&action.sa_mask);
    sigaction(SIGINT, &action, nullptr);
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGHUP, &action, nullptr);
    return true;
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
        app.setApplicationName(QStringLiteral("personal-vault"));
        app.setApplicationVersion(QStringLiteral("0.1.6"));
        return Cli::run(arguments);
    }

    // Set the Wayland app id before the platform plugin initializes so the
    // desktop portal does not warn about a late/mismatched application id.
    QGuiApplication::setDesktopFileName(QStringLiteral("personal-vault"));
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("personal-vault"));
    app.setApplicationVersion(QStringLiteral("0.1.6"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("personal-vault"),
                                       QIcon(QStringLiteral(":/personal-vault.svg"))));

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

    // SIGINT/SIGTERM/SIGHUP lock the vault before the app exits, matching the
    // legacy trap. PDEATHSIG remains the backstop for SIGKILL.
    QObject::connect(&backend, &Backend::quitRequested, &app, &QGuiApplication::quit);
    if (installExitSignalHandlers()) {
        auto *exitSignals = new QSocketNotifier(signalPipe[0], QSocketNotifier::Read, &app);
        QObject::connect(exitSignals, &QSocketNotifier::activated, &app, [&backend] {
            char buffer[16];
            while (::read(signalPipe[0], buffer, sizeof(buffer)) > 0) {
            }
            backend.exitGracefully();
        });
    }

    config.load();
    config.detectExistingVaultIfNeeded();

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
    auto activateWindow = [&engine] {
        for (auto *object : engine.rootObjects()) {
            if (auto *window = qobject_cast<QQuickWindow *>(object)) {
                window->showNormal();
                window->raise();
                window->requestActivate();
            }
        }
    };
    QObject::connect(&backend, &Backend::activateRequested, engine.rootObjects().first(),
                     activateWindow);
    // On first launch, make the window current instead of leaving it hidden
    // behind a fullscreen window or on another workspace.
    QTimer::singleShot(0, &app, activateWindow);
    QObject::connect(&notifier, &Notifier::action, &backend, [&backend](const QString &key) {
        if (key == QLatin1String("open"))
            backend.openVaultFolder();
    });

    backend.start();
    return app.exec();
}
