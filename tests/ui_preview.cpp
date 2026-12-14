// Offscreen screenshot harness: loads the real QML with fake dependencies and
// grabs every major state. Output is generic fake data, never user paths.
#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariant>

#include <functional>

#include "backend.h"
#include "configstore.h"
#include "fakes/fakegocryptfsrunner.h"
#include "fakes/fakefilepicker.h"
#include "fakes/fakenotifier.h"
#include "fakes/fakemounttable.h"
#include "theme.h"
#include "translator.h"

namespace {
void settle() {
    // Dialogs animate in, and the offscreen render loop advances those
    // animations more slowly than a live compositor.
    for (int i = 0; i < 20; ++i)
        QTest::qWait(50);
}

void grab(QQuickWindow *window, const QString &directory, const QString &name) {
    settle();
    window->grabWindow().save(directory + QLatin1Char('/') + name + QStringLiteral(".png"));
}

void waitFor(const std::function<bool()> &predicate) {
    for (int i = 0; i < 100 && !predicate(); ++i)
        QTest::qWait(50);
}
}  // namespace

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    const QString output = QDir::currentPath() + QStringLiteral("/screenshots");
    QDir().mkpath(output);

    QTemporaryDir configDir;
    // A real cipher folder keeps the preview in the locked state instead of
    // the missing-vault state; only the display name stays generic.
    QTemporaryDir cipherRoot;
    QDir().mkpath(cipherRoot.path() + QStringLiteral("/vault_cipher"));
    QFile conf(cipherRoot.path() + QStringLiteral("/vault_cipher/gocryptfs.conf"));
    if (conf.open(QIODevice::WriteOnly))
        conf.write("{}");
    conf.close();
    const QString cipherPath = cipherRoot.path() + QStringLiteral("/vault_cipher");
    ConfigStore config(configDir.path());
    config.load();
    config.setVault({{QStringLiteral("cipherDir"), cipherPath},
                     {QStringLiteral("mountDir"), QStringLiteral("/home/user/Vault")},
                     {QStringLiteral("name"), QStringLiteral("Personal vault")}});
    FakeGocryptfsRunner runner;
    FakeMountTable table;
    FakeNotifier notifier;
    FakeFilePicker picker;
    runner.autoFinish = false;
    table.state = MountState::Unmounted;
    Backend backend(&config, &runner, &table, &notifier, &picker);

    Theme theme(configDir.path());
    Translator translator(configDir.path() + QStringLiteral("/language"), QStringLiteral(":/i18n"));
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.rootContext()->setContextProperty(QStringLiteral("theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window)
        return 1;
    settle();
    const auto *settingsButton = window->findChild<QObject *>(QStringLiteral("settingsButton"));
    if (!settingsButton || !settingsButton->property("visible").toBool()) {
        qWarning() << "settings button is not visible";
        return 1;
    }
    const int defaultFont = qvariant_cast<QFont>(settingsButton->property("font")).pixelSize();

    // Locked view.
    backend.start();
    grab(window, output, QStringLiteral("locked"));

    // Unlocking (busy overlay).
    backend.unlock(QStringLiteral("preview-password"));
    grab(window, output, QStringLiteral("unlocking"));

    // Unlocked view.
    table.state = MountState::Mounted;
    table.source = cipherPath;
    waitFor([&] { return backend.state() == QStringLiteral("unlocked"); });
    grab(window, output, QStringLiteral("unlocked"));

    // Broken mount.
    runner.stopMount(true);
    table.state = MountState::Stale;
    backend.refresh();
    grab(window, output, QStringLiteral("broken"));

    // Error banner.
    table.state = MountState::Unmounted;
    backend.refresh();
    backend.unlock(QStringLiteral("x"));
    runner.exitCode = 12;
    runner.emitWhenReady();
    waitFor([&] { return backend.errorKind() == QStringLiteral("wrongPassword"); });
    grab(window, output, QStringLiteral("error"));
    const auto *mainBanner = window->findChild<QObject *>(QStringLiteral("mainErrorBanner"));
    if (!mainBanner || !mainBanner->property("visible").toBool()) {
        qWarning() << "main error banner did not become visible";
        return 1;
    }

    // Create form, help, settings.
    backend.clearError();
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showForm",
                              Q_ARG(QVariant, QStringLiteral("create")));
    grab(window, output, QStringLiteral("create-form"));

    // Dedicated change-locations form with aligned field/action buttons.
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showForm",
                              Q_ARG(QVariant, QStringLiteral("locations")));
    grab(window, output, QStringLiteral("locations-form"));
    const auto *formTitle = window->findChild<QObject *>(QStringLiteral("formTitle"));
    const auto *primary = window->findChild<QQuickItem *>(QStringLiteral("formPrimaryButton"));
    const auto *secondary = window->findChild<QQuickItem *>(QStringLiteral("formSecondaryButton"));
    if (!formTitle || !formTitle->property("text").toString().contains(QStringLiteral("Change vault locations")) ||
        !primary || !secondary || qAbs(primary->width() - secondary->width()) > 1 ||
        !qFuzzyCompare(primary->y(), secondary->y())) {
        qWarning() << "change-locations form is missing or its buttons are misaligned";
        return 1;
    }
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showForm",
                              Q_ARG(QVariant, QStringLiteral("")));
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showHelp");
    grab(window, output, QStringLiteral("help"));
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showHelp");
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showMigration");
    grab(window, output, QStringLiteral("migration"));
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showMigration");
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showSettings");
    grab(window, output, QStringLiteral("settings"));
    const auto *diagnostics = window->findChild<QObject *>(QStringLiteral("diagnosticsText"));
    if (!diagnostics || !diagnostics->property("text").toString().contains(QStringLiteral("state: locked"))) {
        qWarning() << "diagnostics did not refresh on open";
        return 1;
    }
    backend.setSetting(QStringLiteral("textSizePercent"), 130);
    for (int i = 0; i < 100 && qvariant_cast<QFont>(settingsButton->property("font")).pixelSize() <= defaultFont; ++i)
        QTest::qWait(50);
    if (qvariant_cast<QFont>(settingsButton->property("font")).pixelSize() <= defaultFont) {
        qWarning() << "text size setting did not resize UI fonts";
        return 1;
    }
    grab(window, output, QStringLiteral("large-text"));
    backend.setSetting(QStringLiteral("textSizePercent"), 100);
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showSettings");

    // Text-size shortcuts.
    QTest::keyClick(window, Qt::Key_Equal, Qt::ControlModifier);
    for (int i = 0; i < 100 && backend.textSizePercent() != 110; ++i)
        QTest::qWait(50);
    if (backend.textSizePercent() != 110) {
        qWarning() << "Ctrl+= did not increase text size";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier);
    for (int i = 0; i < 100 && backend.textSizePercent() != 100; ++i)
        QTest::qWait(50);
    if (backend.textSizePercent() != 100) {
        qWarning() << "Ctrl+- did not decrease text size";
        return 1;
    }

    // Forget confirmation.
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showForget");
    grab(window, output, QStringLiteral("forget-dialog"));
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showForget");

    // Configured vault whose cipher folder is gone.
    config.setVault({{QStringLiteral("cipherDir"), QStringLiteral("/home/user/missing_cipher")},
                     {QStringLiteral("mountDir"), QStringLiteral("/home/user/Vault")},
                     {QStringLiteral("name"), QStringLiteral("Personal vault")}});
    backend.refresh();
    grab(window, output, QStringLiteral("vault-missing"));

    // No vault (through the same backend path the Forget dialog uses).
    backend.forgetVault();
    grab(window, output, QStringLiteral("no-vault"));

    // The create form closes only after the vault is actually created.
    QTemporaryDir createRoot;
    runner.autoFinish = true;
    runner.exitCode = 0;
    QMetaObject::invokeMethod(engine.rootObjects().first(), "showForm",
                              Q_ARG(QVariant, QStringLiteral("create")));
    backend.createVault(createRoot.path() + QStringLiteral("/new-cipher"),
                        createRoot.path() + QStringLiteral("/new-mount"),
                        QStringLiteral("New vault"), QStringLiteral("preview-password"));
    for (int i = 0; i < 100 && !window->property("formMode").toString().isEmpty(); ++i)
        QTest::qWait(50);
    if (!window->property("formMode").toString().isEmpty()) {
        qWarning() << "create form stayed open after successful creation";
        return 1;
    }

    // --- Keybinds and lock/quit, verified against the real QML wiring ---
    runner.autoFinish = true;
    runner.exitCode = 0;
    table.state = MountState::Mounted;
    table.source = backend.cipherDir();
    backend.unlock(QStringLiteral("preview-password"));
    waitFor([&] { return backend.state() == QStringLiteral("unlocked"); });
    if (backend.state() != QStringLiteral("unlocked")) {
        qWarning() << "could not reach unlocked state for keybind checks";
        return 1;
    }
    const auto isVisible = [&](const char *name) { return window->property(name).toBool(); };
    waitFor([&] { return !backend.textInputActive(); });
    if (backend.textInputActive()) {
        qWarning() << "textInputActive stayed true after the form closed";
        return 1;
    }

    // S opens Settings; while a modal is open the other keys must be inert.
    QTest::keyClick(window, Qt::Key_S);
    waitFor([&] { return isVisible("settingsVisible"); });
    if (!isVisible("settingsVisible")) {
        qWarning() << "S did not open Settings";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_L);
    QTest::keyClick(window, Qt::Key_Q);
    if (backend.state() != QStringLiteral("unlocked") || isVisible("quitVisible")) {
        qWarning() << "keybinds fired while Settings was open";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return !isVisible("settingsVisible"); });
    if (isVisible("settingsVisible")) {
        qWarning() << "Esc did not close Settings";
        return 1;
    }

    // ? and F1 open Help.
    QTest::keyClick(window, Qt::Key_Question);
    waitFor([&] { return isVisible("helpVisible"); });
    if (!isVisible("helpVisible")) {
        qWarning() << "? did not open Help";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return !isVisible("helpVisible"); });
    QTest::keyClick(window, Qt::Key_F1);
    waitFor([&] { return isVisible("helpVisible"); });
    if (!isVisible("helpVisible")) {
        qWarning() << "F1 did not open Help";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return !isVisible("helpVisible"); });

    // C and E open the two forms; Esc closes them.
    QTest::keyClick(window, Qt::Key_C);
    waitFor([&] { return window->property("formMode").toString() == QStringLiteral("create"); });
    if (window->property("formMode").toString() != QStringLiteral("create")) {
        qWarning() << "C did not open the create form";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return window->property("formMode").toString().isEmpty(); });
    QTest::keyClick(window, Qt::Key_E);
    waitFor([&] { return window->property("formMode").toString() == QStringLiteral("locations"); });
    if (window->property("formMode").toString() != QStringLiteral("locations")) {
        qWarning() << "E did not open the locations form";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return window->property("formMode").toString().isEmpty(); });

    // A focused text field suppresses the global single-key shortcuts.
    QTest::keyClick(window, Qt::Key_C);
    waitFor([&] { return window->property("formMode").toString() == QStringLiteral("create"); });
    auto *cipherField = window->findChild<QQuickItem *>(QStringLiteral("cipherTextField"));
    if (!cipherField) {
        qWarning() << "could not find the cipher text field";
        return 1;
    }
    cipherField->forceActiveFocus();
    waitFor([&] { return backend.textInputActive(); });
    if (!backend.textInputActive()) {
        qWarning() << "focusing a text field did not set textInputActive";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_S);
    QTest::keyClick(window, Qt::Key_L);
    QTest::keyClick(window, Qt::Key_Q);
    if (isVisible("settingsVisible") || backend.state() != QStringLiteral("unlocked") ||
        isVisible("quitVisible")) {
        qWarning() << "keybinds fired while text input was active";
        return 1;
    }
    // Modifier shortcuts must still work while typing.
    QTest::keyClick(window, Qt::Key_Equal, Qt::ControlModifier);
    for (int i = 0; i < 100 && backend.textSizePercent() != 110; ++i)
        QTest::qWait(50);
    QTest::keyClick(window, Qt::Key_Minus, Qt::ControlModifier);
    for (int i = 0; i < 100 && backend.textSizePercent() != 100; ++i)
        QTest::qWait(50);
    if (backend.textSizePercent() != 100) {
        qWarning() << "text-size shortcuts did not work while text input was active";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return window->property("formMode").toString().isEmpty(); });

    // Space activates a focused control instead of the global primary action.
    auto *headerSettingsButton = window->findChild<QQuickItem *>(QStringLiteral("settingsButton"));
    if (!headerSettingsButton) {
        qWarning() << "could not find the Settings button";
        return 1;
    }
    headerSettingsButton->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    waitFor([&] { return isVisible("settingsVisible"); });
    if (!isVisible("settingsVisible")) {
        qWarning() << "Space did not activate the focused Settings button";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return !isVisible("settingsVisible"); });

    // L locks without quitting, and the window stays open.
    table.state = MountState::Unmounted;
    QTest::keyClick(window, Qt::Key_L);
    waitFor([&] { return backend.state() == QStringLiteral("locked"); });
    if (backend.state() != QStringLiteral("locked") || !window->isVisible() ||
        runner.lastOp != QStringLiteral("lock")) {
        qWarning() << "L did not lock the vault without quitting";
        return 1;
    }

    // Restore the mounted state for the quit confirmation test.
    table.state = MountState::Mounted;
    table.source = backend.cipherDir();
    backend.unlock(QStringLiteral("preview-password"));
    waitFor([&] { return backend.state() == QStringLiteral("unlocked"); });
    if (backend.textInputActive()) {
        qWarning() << "textInputActive stayed true after unlock";
        return 1;
    }

    // Q shows the confirmation; accepting it actually locks and closes.
    QTest::keyClick(window, Qt::Key_Q);
    waitFor([&] { return isVisible("quitVisible"); });
    if (!isVisible("quitVisible")) {
        qWarning() << "Q did not open the quit confirmation";
        return 1;
    }
    // Esc cancels the native dialog and clears the deferred quit.
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return !isVisible("quitVisible"); });
    if (isVisible("quitVisible") || window->property("quitAfterLock").toBool() ||
        backend.state() != QStringLiteral("unlocked")) {
        qWarning() << "Esc did not cancel the quit confirmation cleanly";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Q);
    waitFor([&] { return isVisible("quitVisible"); });
    if (!isVisible("quitVisible")) {
        qWarning() << "Q did not reopen the quit confirmation";
        return 1;
    }
    auto *lockButton = window->findChild<QQuickItem *>(QStringLiteral("quitLockButton"));
    settle();
    if (!lockButton || !lockButton->hasActiveFocus()) {
        qWarning() << "Lock and quit is not focused by default";
        return 1;
    }
    grab(window, output, QStringLiteral("quit-dialog"));
    QTest::keyClick(window, Qt::Key_Return);
    // The fake mount table must report the unmount for the lock to succeed.
    table.state = MountState::Unmounted;
    waitFor([&] { return backend.state() == QStringLiteral("locked") && !window->isVisible(); });
    if (backend.state() != QStringLiteral("locked") || window->isVisible()) {
        qWarning() << "lock and quit did not lock the vault and close the window";
        return 1;
    }
    if (runner.lastOp != QStringLiteral("lock")) {
        qWarning() << "lock and quit did not run the unmount operation";
        return 1;
    }

    // With an already locked vault, Q quits immediately without a dialog.
    window->show();
    window->setProperty("allowClose", false);
    window->setProperty("quitAfterLock", false);
    waitFor([&] { return window->isVisible(); });
    // Simulate the user clicking outside the password field before quitting.
    QMetaObject::invokeMethod(window, "resetTextFocus");
    waitFor([&] { return !backend.textInputActive(); });
    // Return on a focused button activates it instead of submitting the
    // password through the global shortcut.
    headerSettingsButton->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    waitFor([&] { return isVisible("settingsVisible"); });
    if (!isVisible("settingsVisible") || backend.state() != QStringLiteral("locked")) {
        qWarning() << "Return did not activate the focused Settings button";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Escape);
    waitFor([&] { return !isVisible("settingsVisible"); });
    QTest::keyClick(window, Qt::Key_Q);
    waitFor([&] { return !window->isVisible(); });
    if (window->isVisible() || isVisible("quitVisible")) {
        qWarning() << "Q did not quit immediately from the locked state";
        return 1;
    }

    // Keep open and quit leaves the vault unlocked and closes the window.
    table.state = MountState::Mounted;
    table.source = backend.cipherDir();
    backend.refresh();
    waitFor([&] { return backend.state() == QStringLiteral("unlocked"); });
    window->show();
    window->setProperty("allowClose", false);
    window->setProperty("quitAfterLock", false);
    waitFor([&] { return window->isVisible(); });
    QTest::keyClick(window, Qt::Key_Q);
    waitFor([&] { return isVisible("quitVisible"); });
    auto *keepOpenButton = window->findChild<QQuickItem *>(QStringLiteral("quitKeepOpenButton"));
    if (!keepOpenButton) {
        qWarning() << "quitKeepOpenButton missing from QuitDialog";
        return 1;
    }
    QMetaObject::invokeMethod(keepOpenButton, "click");
    waitFor([&] { return !window->isVisible(); });
    if (window->isVisible() || backend.state() != QStringLiteral("unlocked")) {
        qWarning() << "Keep open and quit did not close while leaving vault unlocked";
        return 1;
    }

    // With keepOpenOnQuit enabled, Q quits immediately without showing QuitDialog.
    backend.setSetting(QStringLiteral("keepOpenOnQuit"), true);
    window->show();
    window->setProperty("allowClose", false);
    window->setProperty("quitAfterLock", false);
    waitFor([&] { return window->isVisible(); });
    QTest::keyClick(window, Qt::Key_Q);
    waitFor([&] { return !window->isVisible(); });
    if (window->isVisible() || isVisible("quitVisible") ||
        backend.state() != QStringLiteral("unlocked")) {
        qWarning() << "keepOpenOnQuit did not quit immediately while leaving vault unlocked";
        return 1;
    }

    return 0;
}
