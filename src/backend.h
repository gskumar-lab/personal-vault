#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "configstore.h"
#include "filepicker.h"
#include "gocryptfsrunner.h"
#include "mounttable.h"
#include "notifier.h"

class SessionMonitor;

// The only object QML talks to. Dependencies are injected and not owned.
class Backend : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString busyAction READ busyAction NOTIFY busyChanged)
    Q_PROPERTY(QString vaultName READ vaultName NOTIFY vaultChanged)
    Q_PROPERTY(QString cipherDir READ cipherDir NOTIFY vaultChanged)
    Q_PROPERTY(QString mountDir READ mountDir NOTIFY vaultChanged)
    Q_PROPERTY(bool hasVault READ hasVault NOTIFY vaultChanged)
    Q_PROPERTY(bool vaultMissing READ vaultMissing NOTIFY vaultChanged)
    Q_PROPERTY(bool mounted READ mounted NOTIFY stateChanged)
    Q_PROPERTY(bool externalMount READ externalMount NOTIFY stateChanged)
    Q_PROPERTY(bool gocryptfsAvailable READ gocryptfsAvailable NOTIFY dependenciesChanged)
    Q_PROPERTY(QString gocryptfsVersion READ gocryptfsVersion NOTIFY dependenciesChanged)
    Q_PROPERTY(bool fuseAvailable READ fuseAvailable NOTIFY dependenciesChanged)
    Q_PROPERTY(bool portalAvailable READ portalAvailable NOTIFY dependenciesChanged)
    Q_PROPERTY(bool notificationsAvailable READ notificationsAvailable NOTIFY dependenciesChanged)
    Q_PROPERTY(bool tarAvailable READ tarAvailable NOTIFY dependenciesChanged)
    Q_PROPERTY(QString errorKind READ errorKind NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)
    Q_PROPERTY(bool errorCanCopy READ errorCanCopy NOTIFY errorChanged)
    Q_PROPERTY(QVariantList holders READ holders NOTIFY holdersChanged)
    Q_PROPERTY(int holderCount READ holderCount NOTIFY holdersChanged)
    Q_PROPERTY(int unlockedSeconds READ unlockedSeconds NOTIFY elapsedChanged)
    Q_PROPERTY(bool notificationsEnabled READ notificationsEnabled NOTIFY settingsChanged)
    Q_PROPERTY(int idleLockMinutes READ idleLockMinutes NOTIFY settingsChanged)
    Q_PROPERTY(bool lockOnSessionLock READ lockOnSessionLock NOTIFY settingsChanged)
    Q_PROPERTY(bool keepOpenOnQuit READ keepOpenOnQuit NOTIFY settingsChanged)
    Q_PROPERTY(int textSizePercent READ textSizePercent NOTIFY settingsChanged)
    Q_PROPERTY(bool legacyImported READ legacyImported NOTIFY noticeChanged)
    Q_PROPERTY(bool existingVaultDetected READ existingVaultDetected NOTIFY noticeChanged)
    Q_PROPERTY(QString suggestedCipher READ suggestedCipher NOTIFY noticeChanged)
    Q_PROPERTY(QString suggestedMount READ suggestedMount NOTIFY noticeChanged)
    Q_PROPERTY(int lastExitCode READ lastExitCode NOTIFY errorChanged)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(bool textInputActive READ textInputActive WRITE setTextInputActive
                   NOTIFY textInputActiveChanged)

public:
    explicit Backend(ConfigStore *config, GocryptfsRunner *runner, MountTable *mountTable,
                     Notifier *notifier, FilePicker *picker, SessionMonitor *session = nullptr,
                     QObject *parent = nullptr);

    QString state() const { return m_state; }
    bool busy() const { return m_busy; }
    QString busyAction() const { return m_busyAction; }
    QString vaultName() const;
    QString cipherDir() const;
    QString mountDir() const;
    bool hasVault() const;
    bool vaultMissing() const { return m_vaultMissing; }
    bool mounted() const { return m_state == QLatin1String("unlocked"); }
    bool externalMount() const { return m_externalMount; }
    bool gocryptfsAvailable() const;
    QString gocryptfsVersion() const;
    bool fuseAvailable() const;
    bool portalAvailable() const;
    bool notificationsAvailable() const;
    bool tarAvailable() const;
    QString errorKind() const { return m_errorKind; }
    QString errorDetail() const { return m_errorDetail; }
    bool errorCanCopy() const { return !m_errorDetail.isEmpty(); }
    QVariantList holders() const { return m_holders; }
    int holderCount() const { return m_holderCount; }
    int unlockedSeconds() const;
    bool notificationsEnabled() const;
    int idleLockMinutes() const;
    bool lockOnSessionLock() const;
    bool keepOpenOnQuit() const;
    int textSizePercent() const;
    bool legacyImported() const;
    bool existingVaultDetected() const;
    QString suggestedCipher() const;
    QString suggestedMount() const;
    int lastExitCode() const { return m_lastExitCode; }
    QString appVersion() const { return QStringLiteral("0.1.6"); }
    bool textInputActive() const { return m_textInputActive; }
    void setTextInputActive(bool active);

    Q_INVOKABLE void start();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void unlock(const QString &password);
    Q_INVOKABLE void lock();
    Q_INVOKABLE void forceLock();
    Q_INVOKABLE void repairMount();
    Q_INVOKABLE void createVault(const QString &cipherDir, const QString &mountDir,
                                 const QString &name, const QString &password);
    Q_INVOKABLE void openVault(const QString &cipherDir, const QString &mountDir, const QString &name);
    Q_INVOKABLE QVariantMap validateDraft(const QString &cipherDir, const QString &mountDir,
                                           bool create) const;
    Q_INVOKABLE void browseDirectory(const QString &purpose);
    Q_INVOKABLE void browseBackupFile();
    Q_INVOKABLE void backupCipher(const QString &destinationDir);
    Q_INVOKABLE void restoreBackup(const QString &archivePath, const QString &destinationDir);
    Q_INVOKABLE void openVaultFolder();
    Q_INVOKABLE void forgetVault();
    Q_INVOKABLE void setSetting(const QString &key, const QVariant &value);
    Q_INVOKABLE QString copyDiagnostics() const;
    Q_INVOKABLE void launchInstaller();
    Q_INVOKABLE void dismissLegacyNotice();
    Q_INVOKABLE void dismissExistingNotice();
    Q_INVOKABLE void requestActivation();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void copyToClipboard(const QString &text);
    // Graceful exit used by SIGINT/SIGTERM/SIGHUP: lock first, then quit.
    Q_INVOKABLE void exitGracefully();
    // Clears a deferred quit/forget after the user cancels a dialog.
    Q_INVOKABLE void cancelDeferredActions();

signals:
    void quitRequested();
    void stateChanged();
    void busyChanged();
    void vaultChanged();
    void errorChanged();
    void holdersChanged();
    void settingsChanged();
    void dependenciesChanged();
    void elapsedChanged();
    void noticeChanged();
    void directoryPicked(const QString &purpose, const QString &path);
    void filePicked(const QString &purpose, const QString &path);
    void backupRestored(const QString &cipherDir);
    void pickFailed(const QString &purpose, const QString &message);
    void lockBlocked();
    void toast(const QString &kind, const QString &detail);
    void vaultCreated();
    void activateRequested();
    void textInputActiveChanged();

private slots:
    void onOperationFinished(const QString &op, int exitCode, const QString &errorOutput, bool crashed);
    void onProcessStarted(const QString &op);
    void onProcessError(const QString &op, const QString &errorString);
    void onHoldersReady(const QVariantList &holders, int total);
    void poll();
    void tick();
    void verifyLock();
    void installerPoll();
    void onSessionLock();
    void onSleeping(bool sleeping);

private:
    void setState(const QString &state);
    void setBusy(bool busy, const QString &action);
    void setError(const QString &kind, const QString &detail = {});
    void reconcile();
    bool preflight(bool forUnlock, QString &errorKind, QString &errorDetail) const;
    bool validPassword(const QString &password, QString &code) const;
    void finishSuccess(const QString &op);
    void finishFailure(const QString &op, int exitCode, const QString &errorOutput, bool crashed);
    void collectHolders();
    void maybeRemoveCreatedMountDir();
    void finishForget();
    void maybeFinishDeferredExit(bool succeeded);
    QString normalize(const QString &path) const;

    ConfigStore *m_config;
    GocryptfsRunner *m_runner;
    MountTable *m_mountTable;
    Notifier *m_notifier;
    FilePicker *m_picker;
    SessionMonitor *m_session;

    QString m_state = QStringLiteral("noVault");
    bool m_busy = false;
    QString m_busyAction;
    bool m_vaultMissing = false;
    bool m_externalMount = false;
    QString m_errorKind;
    QString m_errorDetail;
    QVariantList m_holders;
    int m_holderCount = 0;
    int m_lastExitCode = 0;
    QTimer m_pollTimer;
    QTimer m_elapsedTimer;
    QTimer m_lockVerifyTimer;
    QTimer m_installerTimer;
    QElapsedTimer m_elapsed;
    int m_unlockedSeconds = 0;
    int m_installerTicks = 0;
    int m_verifyTicks = 0;
    bool m_createdMountDir = false;
    bool m_createdCipherDir = false;
    QString m_pendingOp;
    bool m_textInputActive = false;
    bool m_sessionLockWhileBusy = false;
    bool m_quitAfterLock = false;
    bool m_exitLockInProgress = false;
    bool m_pendingForget = false;
};
