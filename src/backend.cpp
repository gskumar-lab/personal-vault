#include "backend.h"

#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QGuiApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>

#include <memory>

#include "sessionmonitor.h"

namespace {
const QStringList kSystemPaths{QStringLiteral("/"),       QStringLiteral("/home"),
                               QStringLiteral("/boot"),   QStringLiteral("/etc"),
                               QStringLiteral("/usr"),    QStringLiteral("/proc"),
                               QStringLiteral("/sys"),    QStringLiteral("/dev")};

bool isAncestor(const QString &parent, const QString &child) {
    if (parent == child)
        return false;
    return child.startsWith(parent.endsWith(QLatin1Char('/')) ? parent : parent + QLatin1Char('/'));
}

bool isEmptyDirectory(const QString &path) {
    QDir dir(path);
    return !dir.exists() || dir.entryList(QDir::NoDotAndDotDot | QDir::AllEntries | QDir::System).isEmpty();
}

QString detailOf(const QString &errorOutput, int exitCode) {
    if (!errorOutput.isEmpty())
        return errorOutput;
    return exitCode < 0 ? QString() : QStringLiteral("gocryptfs exit code %1").arg(exitCode);
}
}  // namespace

Backend::Backend(ConfigStore *config, GocryptfsRunner *runner, MountTable *mountTable,
                 Notifier *notifier, FilePicker *picker, SessionMonitor *session, QObject *parent)
    : QObject(parent),
      m_config(config),
      m_runner(runner),
      m_mountTable(mountTable),
      m_notifier(notifier),
      m_picker(picker),
      m_session(session) {
    connect(m_runner, &GocryptfsRunner::operationFinished, this, &Backend::onOperationFinished);
    connect(m_runner, &GocryptfsRunner::processError, this, &Backend::onProcessError);
    connect(m_runner, &GocryptfsRunner::holdersReady, this, &Backend::onHoldersReady);
    connect(m_runner, &GocryptfsRunner::dependenciesChanged, this, &Backend::dependenciesChanged);
    connect(m_runner, &GocryptfsRunner::versionReady, this, &Backend::dependenciesChanged);
    connect(m_picker, &FilePicker::directoryPicked, this, &Backend::directoryPicked);
    connect(m_picker, &FilePicker::filePicked, this, &Backend::filePicked);
    connect(m_picker, &FilePicker::pickFailed, this, &Backend::pickFailed);
    connect(&m_pollTimer, &QTimer::timeout, this, &Backend::poll);
    connect(&m_elapsedTimer, &QTimer::timeout, this, &Backend::tick);
    m_elapsedTimer.setInterval(1000);
    m_lockVerifyTimer.setInterval(250);
    connect(&m_lockVerifyTimer, &QTimer::timeout, this, &Backend::verifyLock);
    connect(&m_installerTimer, &QTimer::timeout, this, &Backend::installerPoll);
    if (m_session) {
        connect(m_session, &SessionMonitor::sessionLocked, this, &Backend::onSessionLock);
        connect(m_session, &SessionMonitor::sleeping, this, &Backend::onSleeping);
    }
}

QString Backend::normalize(const QString &path) const {
    return ConfigStore::canonicalize(ConfigStore::expandPath(path));
}

QString Backend::vaultName() const {
    const QString name = m_config->vault().value(QStringLiteral("name")).toString();
    return name.isEmpty() ? QStringLiteral("Vault") : name;
}

QString Backend::cipherDir() const {
    return m_config->vault().value(QStringLiteral("cipherDir")).toString();
}

QString Backend::mountDir() const {
    return m_config->vault().value(QStringLiteral("mountDir")).toString();
}

bool Backend::hasVault() const { return m_config->hasVault(); }

bool Backend::gocryptfsAvailable() const { return m_runner->available(); }
QString Backend::gocryptfsVersion() const { return m_runner->version(); }
bool Backend::fuseAvailable() const { return m_runner->fuseAvailable(); }
bool Backend::portalAvailable() const { return m_picker->available(); }
bool Backend::notificationsAvailable() const { return m_notifier->available(); }
bool Backend::tarAvailable() const {
    return !QStandardPaths::findExecutable(QStringLiteral("tar")).isEmpty();
}

int Backend::unlockedSeconds() const { return m_unlockedSeconds; }
bool Backend::notificationsEnabled() const {
    return m_config->settings().value(QStringLiteral("notifications")).toBool();
}
int Backend::idleLockMinutes() const {
    return m_config->settings().value(QStringLiteral("idleLockMinutes")).toInt();
}
bool Backend::lockOnSessionLock() const {
    return m_config->settings().value(QStringLiteral("lockOnSessionLock")).toBool();
}
bool Backend::keepOpenOnQuit() const {
    return m_config->settings().value(QStringLiteral("keepOpenOnQuit")).toBool();
}
int Backend::textSizePercent() const {
    return m_config->settings().value(QStringLiteral("textSizePercent"), 100).toInt();
}
bool Backend::legacyImported() const {
    return m_config->legacyImported() &&
           !m_config->settings().value(QStringLiteral("legacyNoticeDismissed")).toBool();
}
bool Backend::existingVaultDetected() const {
    return m_config->existingVaultDetected() &&
           !m_config->settings().value(QStringLiteral("existingNoticeDismissed")).toBool();
}
QString Backend::suggestedCipher() const { return m_config->suggestedCipher(); }
QString Backend::suggestedMount() const { return m_config->suggestedMount(); }

void Backend::setState(const QString &state) {
    if (m_state == state)
        return;
    const bool wasUnlocked = m_state == QLatin1String("unlocked");
    m_state = state;
    if (state == QLatin1String("unlocked")) {
        m_elapsed.restart();
        m_unlockedSeconds = 0;
        m_elapsedTimer.start();
    } else if (wasUnlocked) {
        m_elapsedTimer.stop();
        m_unlockedSeconds = 0;
        emit elapsedChanged();
    }
    emit stateChanged();
}

void Backend::setBusy(bool busy, const QString &action) {
    if (m_busy == busy && m_busyAction == action)
        return;
    m_busy = busy;
    m_busyAction = busy ? action : QString();
    emit busyChanged();
    if (!busy && m_sessionLockWhileBusy) {
        m_sessionLockWhileBusy = false;
        // The screen locked during an operation. Lock on the next event-loop
        // turn so we never re-enter the state machine from inside a signal.
        QTimer::singleShot(0, this, [this] {
            if (m_busy || m_state != QLatin1String("unlocked") || !lockOnSessionLock())
                return;
            lock();
            if (m_busy) {
                setError(QStringLiteral("sessionLockDeferred"), QString());
                m_notifier->notify(tr("Vault not locked yet"),
                                   tr("The screen locked during an operation. Locking now."), 2);
            }
        });
    }
}

void Backend::setError(const QString &kind, const QString &detail) {
    if (m_errorKind == kind && m_errorDetail == detail)
        return;
    m_errorKind = kind;
    m_errorDetail = detail;
    emit errorChanged();
}

void Backend::clearError() { setError(QString(), QString()); }

void Backend::setTextInputActive(bool active) {
    if (m_textInputActive == active)
        return;
    m_textInputActive = active;
    emit textInputActiveChanged();
}

void Backend::copyToClipboard(const QString &text) {
    if (auto *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
}

void Backend::start() {
    if (!m_config->isLoaded()) {
        m_config->load();
        m_config->importLegacyIfNeeded();
    }
    m_runner->detect();
    m_runner->checkVersion();
    if (m_config->status() == ConfigStore::Status::Corrupt)
        setError(QStringLiteral("configCorrupt"), m_config->errorDetail());
    else if (m_config->status() == ConfigStore::Status::Unreadable)
        setError(QStringLiteral("configUnreadable"), m_config->errorDetail());
    reconcile();
    m_pollTimer.start(1500);
    emit vaultChanged();
    emit settingsChanged();
    emit noticeChanged();
    emit dependenciesChanged();
}

void Backend::refresh() {
    m_mountTable->refresh();
    m_runner->detect();
    m_runner->checkVersion();
    reconcile();
    emit dependenciesChanged();
}

void Backend::reconcile() {
    if (m_busy)
        return;
    if (!m_config->hasVault()) {
        m_vaultMissing = false;
        setState(QStringLiteral("noVault"));
        return;
    }
    const QString cipher = cipherDir(), mount = mountDir();
    const bool missing = !QFileInfo::exists(cipher + QStringLiteral("/gocryptfs.conf"));
    if (missing != m_vaultMissing) {
        m_vaultMissing = missing;
        emit vaultChanged();
    }
    if (missing) {
        m_externalMount = false;
        setState(QStringLiteral("noVault"));
        return;
    }
    const MountState state = m_mountTable->probe(mount);
    if (m_state == QLatin1String("broken")) {
        if (state != MountState::Stale && state != MountState::Broken) {
            setState(QStringLiteral("locked"));
            clearError();
        }
        return;
    }
    if (m_state == QLatin1String("unlocked")) {
        if (state == MountState::Mounted &&
            MountTable::isSamePath(m_mountTable->sourceAt(mount), cipher))
            return;
        m_runner->stopMount(false);
        m_externalMount = false;
        setState(QStringLiteral("locked"));
        clearError();
        if (notificationsEnabled())
            m_notifier->notify(tr("Vault locked"), tr("Your files are encrypted again."), 1);
        return;
    }
    if (state == MountState::Stale || state == MountState::Broken) {
        setState(QStringLiteral("broken"));
        setError(QStringLiteral("brokenMount"), mount);
        return;
    }
    if (state == MountState::Mounted) {
        if (MountTable::isSamePath(m_mountTable->sourceAt(mount), cipher)) {
            m_externalMount = !m_runner->mountProcessRunning();
            setState(QStringLiteral("unlocked"));
            clearError();
        } else {
            setError(QStringLiteral("differentVaultMounted"), mount);
        }
        return;
    }
    if (state == MountState::Unmounted) {
        // A configured, present vault starts in "locked"; leaving the initial
        // "noVault" state here makes status/reporting and state checks wrong.
        if (m_state == QLatin1String("noVault") || m_state.isEmpty())
            setState(QStringLiteral("locked"));
        return;
    }
    if (state == MountState::OtherFilesystem) {
        setError(QStringLiteral("mountNotEmpty"), mount);
        return;
    }
    if (m_state == QLatin1String("locked") && !m_errorKind.isEmpty() &&
        (m_errorKind == QLatin1String("differentVaultMounted") ||
         m_errorKind == QLatin1String("mountNotEmpty")) &&
        state != MountState::Mounted && state != MountState::OtherFilesystem)
        clearError();
}

void Backend::poll() {
    m_mountTable->refresh();
    if (m_busy) {
        if (m_pendingOp == QLatin1String("unlock") && m_state == QLatin1String("unlocking")) {
            const MountState state = m_mountTable->probe(mountDir());
            if (state == MountState::Mounted &&
                MountTable::isSamePath(m_mountTable->sourceAt(mountDir()), cipherDir()))
                finishSuccess(QStringLiteral("unlock"));
        }
        return;
    }
    reconcile();
}

void Backend::tick() {
    ++m_unlockedSeconds;
    emit elapsedChanged();
}

bool Backend::validPassword(const QString &password, QString &code) const {
    if (password.isEmpty()) {
        code = QStringLiteral("passwordEmpty");
        return false;
    }
    if (password.contains(QLatin1Char('\n')) || password.contains(QLatin1Char('\r'))) {
        code = QStringLiteral("passwordNewline");
        return false;
    }
    if (password.toUtf8().size() > 4096) {
        code = QStringLiteral("passwordTooLong");
        return false;
    }
    return true;
}

bool Backend::preflight(bool forUnlock, QString &errorKind, QString &errorDetail) const {
    if (!m_runner->available()) {
        errorKind = QStringLiteral("missingGocryptfs");
        return false;
    }
    if (forUnlock && !m_runner->fuseAvailable()) {
        errorKind = QStringLiteral("missingFuse");
        return false;
    }
    if (!m_config->hasVault()) {
        errorKind = QStringLiteral("missingConfig");
        return false;
    }
    const QString cipher = cipherDir(), mount = mountDir();
    if (kSystemPaths.contains(cipher, Qt::CaseInsensitive) ||
        kSystemPaths.contains(mount, Qt::CaseInsensitive) ||
        cipher == QDir::homePath() || mount == QDir::homePath()) {
        errorKind = QStringLiteral("systemPath");
        errorDetail = cipher;
        return false;
    }
    if (cipher == mount) {
        errorKind = QStringLiteral("samePath");
        return false;
    }
    if (isAncestor(cipher, mount) || isAncestor(mount, cipher)) {
        errorKind = QStringLiteral("nestedPaths");
        return false;
    }
    if (!QFileInfo::exists(cipher + QStringLiteral("/gocryptfs.conf"))) {
        errorKind = QStringLiteral("missingConfig");
        errorDetail = cipher;
        return false;
    }
    if (!m_mountTable->mountedElsewhere(cipher, mount).isEmpty()) {
        errorKind = QStringLiteral("alreadyMountedElsewhere");
        errorDetail = m_mountTable->mountedElsewhere(cipher, mount).join(QLatin1String(", "));
        return false;
    }
    const MountState state = m_mountTable->probe(mount);
    if (state == MountState::Stale || state == MountState::Broken) {
        errorKind = QStringLiteral("brokenMount");
        errorDetail = mount;
        return false;
    }
    if (state == MountState::OtherFilesystem) {
        errorKind = QStringLiteral("mountNotEmpty");
        errorDetail = mount;
        return false;
    }
    if (QFileInfo::exists(mount)) {
        if (!QFileInfo(mount).isDir() || !isEmptyDirectory(mount)) {
            errorKind = QStringLiteral("mountNotEmpty");
            errorDetail = mount;
            return false;
        }
    } else if (!QFileInfo(QFileInfo(mount).absolutePath()).isWritable()) {
        errorKind = QStringLiteral("permission");
        errorDetail = mount;
        return false;
    }
    return true;
}

void Backend::unlock(const QString &password) {
    if (m_busy)
        return;
    m_mountTable->refresh();
    clearError();
    QString code;
    if (!validPassword(password, code)) {
        setError(code);
        return;
    }
    if (!m_config->hasVault()) {
        setError(QStringLiteral("missingConfig"));
        return;
    }
    if (m_state == QLatin1String("broken")) {
        setError(QStringLiteral("brokenMount"), mountDir());
        return;
    }
    const MountState state = m_mountTable->probe(mountDir());
    if (state == MountState::Mounted) {
        if (MountTable::isSamePath(m_mountTable->sourceAt(mountDir()), cipherDir())) {
            m_externalMount = !m_runner->mountProcessRunning();
            setState(QStringLiteral("unlocked"));
            return;
        }
        setError(QStringLiteral("differentVaultMounted"), mountDir());
        return;
    }
    QString errorKind, errorDetail;
    if (!preflight(true, errorKind, errorDetail)) {
        setError(errorKind, errorDetail);
        return;
    }
    if (!QFileInfo::exists(mountDir())) {
        QDir().mkpath(mountDir());
        QFile::setPermissions(mountDir(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        m_createdMountDir = true;
    }
    QByteArray secret = password.toUtf8();
    setBusy(true, QStringLiteral("unlock"));
    setState(QStringLiteral("unlocking"));
    m_pendingOp = QStringLiteral("unlock");
    m_pollTimer.start(250);
    m_runner->mount(cipherDir(), mountDir(), {secret, secret}, idleLockMinutes());
    secret.fill(char(0));
}

void Backend::lock() { 
    if (m_busy || m_state != QLatin1String("unlocked"))
        return;
    clearError();
    if (!m_mountTable->isGocryptfsAt(mountDir())) {
        setError(QStringLiteral("mountNotEmpty"), mountDir());
        return;
    }
    setBusy(true, QStringLiteral("lock"));
    setState(QStringLiteral("locking"));
    m_pendingOp = QStringLiteral("lock");
    m_runner->unmount(mountDir(), false, QStringLiteral("lock"));
}

void Backend::forceLock() {
    if (m_busy || m_state != QLatin1String("unlocked"))
        return;
    clearError();
    setBusy(true, QStringLiteral("lock"));
    setState(QStringLiteral("locking"));
    m_pendingOp = QStringLiteral("forceLock");
    m_runner->unmount(mountDir(), true, QStringLiteral("forceLock"));
}

void Backend::repairMount() {
    if (m_busy || m_state != QLatin1String("broken"))
        return;
    clearError();
    // Repair uses a lazy fusermount3 unmount. Never run it against a path that
    // is not a gocryptfs mount, even if stat reports it as broken.
    if (!m_mountTable->isGocryptfsAt(mountDir())) {
        setError(QStringLiteral("notGocryptfsMount"), mountDir());
        return;
    }
    setBusy(true, QStringLiteral("repair"));
    m_pendingOp = QStringLiteral("repair");
    m_runner->unmount(mountDir(), true, QStringLiteral("repair"));
}

void Backend::createVault(const QString &cipher, const QString &mount, const QString &name,
                          const QString &password) {
    if (m_busy)
        return;
    clearError();
    const auto validation = validateDraft(cipher, mount, true);
    if (!validation.value(QStringLiteral("ok")).toBool()) {
        const QString code = validation.value(QStringLiteral("cipherError")).toString().isEmpty()
                                 ? validation.value(QStringLiteral("mountError")).toString()
                                 : validation.value(QStringLiteral("cipherError")).toString();
        setError(code);
        return;
    }
    QString code;
    if (!validPassword(password, code)) {
        setError(code);
        return;
    }
    QString errorKind, errorDetail;
    if (!preflight(false, errorKind, errorDetail)) {
        // A new vault has no gocryptfs.conf yet; missingConfig is expected.
        if (errorKind != QLatin1String("missingConfig") || !m_runner->available()) {
            setError(errorKind, errorDetail);
            return;
        }
    }
    const QString normalizedCipher = normalize(cipher), normalizedMount = normalize(mount);
    m_createdCipherDir = !QFileInfo::exists(normalizedCipher);
    m_createdMountDir = !QFileInfo::exists(normalizedMount);
    QDir().mkpath(normalizedCipher);
    QDir().mkpath(normalizedMount);
    QFile::setPermissions(normalizedCipher, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QFile::setPermissions(normalizedMount, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    if (!isEmptyDirectory(normalizedCipher)) {
        setError(QStringLiteral("cipherNotEmpty"), normalizedCipher);
        return;
    }
    if (!isEmptyDirectory(normalizedMount)) {
        setError(QStringLiteral("mountNotEmpty"), normalizedMount);
        return;
    }
    QByteArray secret = password.toUtf8();
    setBusy(true, QStringLiteral("create"));
    m_pendingOp = QStringLiteral("create");
    m_runner->init(normalizedCipher, {secret, secret});
    secret.fill(char(0));
    QVariantMap draft;
    draft.insert(QStringLiteral("cipherDir"), normalizedCipher);
    draft.insert(QStringLiteral("mountDir"), normalizedMount);
    draft.insert(QStringLiteral("name"), name);
    m_config->setVault(draft);
}

void Backend::openVault(const QString &cipher, const QString &mount, const QString &name) {
    if (m_busy)
        return;
    clearError();
    const auto validation = validateDraft(cipher, mount, false);
    if (!validation.value(QStringLiteral("ok")).toBool()) {
        const QString code = validation.value(QStringLiteral("cipherError")).toString().isEmpty()
                                 ? validation.value(QStringLiteral("mountError")).toString()
                                 : validation.value(QStringLiteral("cipherError")).toString();
        setError(code);
        return;
    }
    QVariantMap draft;
    draft.insert(QStringLiteral("cipherDir"), normalize(cipher));
    draft.insert(QStringLiteral("mountDir"), normalize(mount));
    draft.insert(QStringLiteral("name"), name);
    m_config->setVault(draft);
    m_config->save();
    m_vaultMissing = false;
    emit vaultChanged();
    setState(QStringLiteral("locked"));
    if (m_mountTable->probe(mountDir()) == MountState::Mounted &&
        MountTable::isSamePath(m_mountTable->sourceAt(mountDir()), cipherDir())) {
        m_externalMount = true;
        setState(QStringLiteral("unlocked"));
    }
}

QVariantMap Backend::validateDraft(const QString &cipher, const QString &mount, bool create) const {
    QVariantMap result;
    result.insert(QStringLiteral("ok"), false);
    result.insert(QStringLiteral("cipherError"), QString());
    result.insert(QStringLiteral("mountError"), QString());
    result.insert(QStringLiteral("warning"), QString());
    const QString cipherPath = normalize(cipher), mountPath = normalize(mount);
    QString cipherError, mountError, warning;

    if (cipherPath.isEmpty())
        cipherError = QStringLiteral("cipherMissing");
    else if (kSystemPaths.contains(cipherPath, Qt::CaseInsensitive) || cipherPath == QDir::homePath())
        cipherError = QStringLiteral("systemPath");
    else if (QFileInfo::exists(cipherPath) && !QFileInfo(cipherPath).isDir())
        cipherError = QStringLiteral("cipherNotEmpty");
    else if (!create) {
        if (!QFileInfo::exists(cipherPath))
            cipherError = QStringLiteral("cipherMissing");
        else if (!QFileInfo::exists(cipherPath + QStringLiteral("/gocryptfs.conf")))
            cipherError = QStringLiteral("missingConfig");
    } else if (QFileInfo::exists(cipherPath) && !isEmptyDirectory(cipherPath)) {
        cipherError = QStringLiteral("cipherNotEmpty");
    }

    if (mountPath.isEmpty())
        mountError = QStringLiteral("mountMissing");
    else if (kSystemPaths.contains(mountPath, Qt::CaseInsensitive) || mountPath == QDir::homePath())
        mountError = QStringLiteral("systemPath");
    else if (QFileInfo::exists(mountPath) && !QFileInfo(mountPath).isDir())
        mountError = QStringLiteral("mountNotEmpty");
    else if (m_mountTable->probe(mountPath) == MountState::OtherFilesystem)
        mountError = QStringLiteral("mountNotEmpty");
    else if (QFileInfo::exists(mountPath) && !isEmptyDirectory(mountPath) &&
             m_mountTable->probe(mountPath) != MountState::Mounted)
        mountError = QStringLiteral("mountNotEmpty");
    else if (!QFileInfo::exists(mountPath) &&
             !QFileInfo(QFileInfo(mountPath).absolutePath()).isWritable())
        mountError = QStringLiteral("permission");

    if (cipherError.isEmpty() && mountError.isEmpty()) {
        if (cipherPath == mountPath)
            cipherError = QStringLiteral("samePath");
        else if (isAncestor(cipherPath, mountPath) || isAncestor(mountPath, cipherPath))
            mountError = QStringLiteral("nestedPaths");
    }
    if (QFileInfo::exists(cipherPath)) {
        const QFile::Permissions perms = QFileInfo(cipherPath).permissions();
        if (perms & (QFileDevice::ReadGroup | QFileDevice::WriteGroup |
                     QFileDevice::ReadOther | QFileDevice::WriteOther))
            warning = QStringLiteral("permissionsLoose");
    }
    if (warning.isEmpty() && !cipherPath.isEmpty() &&
        !m_mountTable->mountedElsewhere(cipherPath, mountPath).isEmpty())
        warning = QStringLiteral("alreadyMounted");

    result.insert(QStringLiteral("cipherError"), cipherError);
    result.insert(QStringLiteral("mountError"), mountError);
    result.insert(QStringLiteral("warning"), warning);
    result.insert(QStringLiteral("ok"), cipherError.isEmpty() && mountError.isEmpty());
    return result;
}

void Backend::browseDirectory(const QString &purpose) {
    QString startPath = mountDir();
    QString title = tr("Mount folder");
    if (purpose == QLatin1String("cipher")) {
        startPath = cipherDir();
        title = tr("Cipher folder");
    } else if (purpose == QLatin1String("backup")) {
        startPath = QDir::homePath();
        title = tr("Backup destination folder");
    } else if (purpose == QLatin1String("restoreDest")) {
        startPath = QDir::homePath();
        title = tr("Restore destination folder");
    }
    m_picker->pickDirectory(purpose, title, startPath);
}

void Backend::browseBackupFile() {
    m_picker->pickFile(QStringLiteral("restoreArchive"), tr("Select backup archive"), QDir::homePath());
}

void Backend::backupCipher(const QString &destinationDir) {
    if (m_busy)
        return;
    clearError();
    const QString cipher = cipherDir();
    if (!m_config->hasVault() || m_vaultMissing ||
        !QFileInfo::exists(cipher + QStringLiteral("/gocryptfs.conf"))) {
        setError(QStringLiteral("missingConfig"), cipher);
        return;
    }
    if (m_state != QLatin1String("locked")) {
        setError(QStringLiteral("backupWhileUnlocked"));
        return;
    }
    const QString expandedDest = ConfigStore::expandPath(destinationDir);
    const QString dest = expandedDest.isEmpty() ? QString() : ConfigStore::canonicalize(expandedDest);
    const QFileInfo destInfo(dest);
    if (dest.isEmpty() || !destInfo.exists() || !destInfo.isDir()) {
        setError(QStringLiteral("invalidPath"), destinationDir);
        return;
    }
    if (!destInfo.isWritable()) {
        setError(QStringLiteral("permission"), dest);
        return;
    }
    const QString mount = mountDir();
    if (MountTable::isSamePath(dest, cipher) || MountTable::isSamePath(dest, mount) ||
        isAncestor(cipher, dest) || isAncestor(mount, dest)) {
        setError(QStringLiteral("nestedPaths"), dest);
        return;
    }
    const QString tar = QStandardPaths::findExecutable(QStringLiteral("tar"));
    if (tar.isEmpty()) {
        setError(QStringLiteral("backupFailed"), QStringLiteral("tar is not installed."));
        return;
    }

    QString slug = vaultName().toLower();
    slug.replace(QRegularExpression(QStringLiteral("[^a-z0-9_-]+")), QStringLiteral("-"));
    slug.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (slug.isEmpty())
        slug = QStringLiteral("vault");
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QString archivePath = dest + QLatin1Char('/') + slug + QStringLiteral("-cipher-backup-") +
                          stamp + QStringLiteral(".tar.gz");
    for (int suffix = 1; QFileInfo::exists(archivePath); ++suffix) {
        archivePath = dest + QLatin1Char('/') + slug + QStringLiteral("-cipher-backup-") +
                      stamp + QStringLiteral("-%1.tar.gz").arg(suffix);
    }

    const QFileInfo cipherInfo(cipher);
    auto *proc = new QProcess(this);
    proc->setProcessChannelMode(QProcess::SeparateChannels);
    auto errors = std::make_shared<QByteArray>();
    connect(proc, &QProcess::readyReadStandardError, this, [proc, errors] {
        *errors += proc->readAllStandardError();
        if (errors->size() > 64 * 1024)
            errors->truncate(64 * 1024);
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc, archivePath](QProcess::ProcessError) {
        if (m_busyAction == QLatin1String("backup"))
            setBusy(false, QString());
        QFile::remove(archivePath);
        setError(QStringLiteral("backupFailed"), proc->errorString());
        proc->deleteLater();
    });
    connect(proc, &QProcess::finished, this,
            [this, proc, errors, archivePath](int exitCode, QProcess::ExitStatus status) {
                setBusy(false, QString());
                const QString err = QString::fromUtf8(*errors).trimmed();
                if (status == QProcess::NormalExit && exitCode == 0 && QFileInfo::exists(archivePath)) {
                    QFile::setPermissions(archivePath, QFile::ReadOwner | QFile::WriteOwner);
                    emit toast(QStringLiteral("backup"), QFileInfo(archivePath).fileName());
                } else {
                    QFile::remove(archivePath);
                    setError(QStringLiteral("backupFailed"), detailOf(err, exitCode));
                }
                proc->deleteLater();
            });
    setBusy(true, QStringLiteral("backup"));
    proc->start(tar, {QStringLiteral("-czf"), archivePath, QStringLiteral("-C"),
                      cipherInfo.absolutePath(), cipherInfo.fileName()});
}

void Backend::restoreBackup(const QString &archivePath, const QString &destinationDir) {
    if (m_busy)
        return;
    clearError();
    const QString expandedArchive = ConfigStore::expandPath(archivePath);
    const QString archive = expandedArchive.isEmpty() ? QString() : ConfigStore::canonicalize(expandedArchive);
    const QFileInfo archiveInfo(archive);
    if (archive.isEmpty() || !archiveInfo.exists() || !archiveInfo.isFile() || !archiveInfo.isReadable()) {
        setError(QStringLiteral("restoreFailed"), archivePath);
        return;
    }
    const QString expandedDest = ConfigStore::expandPath(destinationDir);
    const QString dest = expandedDest.isEmpty() ? QString() : ConfigStore::canonicalize(expandedDest);
    const QFileInfo destInfo(dest);
    if (dest.isEmpty() || !destInfo.exists() || !destInfo.isDir()) {
        setError(QStringLiteral("invalidPath"), destinationDir);
        return;
    }
    if (!destInfo.isWritable()) {
        setError(QStringLiteral("permission"), dest);
        return;
    }
    const QString tar = QStandardPaths::findExecutable(QStringLiteral("tar"));
    if (tar.isEmpty()) {
        setError(QStringLiteral("restoreFailed"), QStringLiteral("tar is not installed."));
        return;
    }

    auto staging = std::make_shared<QTemporaryDir>(dest + QStringLiteral("/.personal-vault-restore-XXXXXX"));
    if (!staging->isValid()) {
        setError(QStringLiteral("permission"), dest);
        return;
    }

    auto *proc = new QProcess(this);
    proc->setProcessChannelMode(QProcess::SeparateChannels);
    auto errors = std::make_shared<QByteArray>();
    connect(proc, &QProcess::readyReadStandardError, this, [proc, errors] {
        *errors += proc->readAllStandardError();
        if (errors->size() > 64 * 1024)
            errors->truncate(64 * 1024);
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc, staging](QProcess::ProcessError) {
        if (m_busyAction == QLatin1String("restore"))
            setBusy(false, QString());
        setError(QStringLiteral("restoreFailed"), proc->errorString());
        proc->deleteLater();
    });
    connect(proc, &QProcess::finished, this,
            [this, proc, errors, staging, dest, archiveInfo](int exitCode, QProcess::ExitStatus status) {
                setBusy(false, QString());
                const QString err = QString::fromUtf8(*errors).trimmed();
                if (status != QProcess::NormalExit || exitCode != 0) {
                    setError(QStringLiteral("restoreFailed"), detailOf(err, exitCode));
                    proc->deleteLater();
                    return;
                }
                const QString stagePath = staging->path();
                QString sourceCipher;
                QString targetName;
                if (QFileInfo::exists(stagePath + QStringLiteral("/gocryptfs.conf"))) {
                    sourceCipher = stagePath;
                    targetName = archiveInfo.completeBaseName();
                    if (targetName.endsWith(QLatin1String(".tar")))
                        targetName.chop(4);
                    if (targetName.isEmpty())
                        targetName = QStringLiteral("vault-cipher");
                } else {
                    const QStringList entries =
                        QDir(stagePath).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
                    if (entries.size() == 1 &&
                        QFileInfo::exists(stagePath + QLatin1Char('/') + entries.first() +
                                          QStringLiteral("/gocryptfs.conf"))) {
                        targetName = entries.first();
                        sourceCipher = stagePath + QLatin1Char('/') + targetName;
                    }
                }
                if (sourceCipher.isEmpty()) {
                    setError(QStringLiteral("restoreInvalidArchive"));
                    proc->deleteLater();
                    return;
                }
                const QString targetPath = dest + QLatin1Char('/') + targetName;
                if (QFileInfo::exists(targetPath)) {
                    setError(QStringLiteral("restoreTargetExists"), targetPath);
                    proc->deleteLater();
                    return;
                }
                bool moved = false;
                if (sourceCipher == stagePath) {
                    moved = QDir().rename(stagePath, targetPath);
                    if (moved)
                        staging->setAutoRemove(false);
                } else {
                    moved = QDir().rename(sourceCipher, targetPath);
                }
                if (!moved) {
                    setError(QStringLiteral("restoreFailed"), targetPath);
                    proc->deleteLater();
                    return;
                }
                QFile::setPermissions(targetPath,
                                      QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
                emit toast(QStringLiteral("restored"), targetPath);
                emit backupRestored(targetPath);
                proc->deleteLater();
            });
    setBusy(true, QStringLiteral("restore"));
    proc->start(tar, {QStringLiteral("-xzf"), archive, QStringLiteral("-C"), staging->path(),
                      QStringLiteral("--no-same-owner"), QStringLiteral("--no-same-permissions")});
}

void Backend::openVaultFolder() {
    if (m_state != QLatin1String("unlocked"))
        return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(mountDir()));
}

void Backend::forgetVault() {
    if (m_busy)
        return;
    // A forgotten vault must never stay mounted: once the config is gone the
    // app can no longer find its mount point to lock it. Clear it only after a
    // successful lock (or repair of a stale mount).
    if (m_state == QLatin1String("unlocked")) {
        m_pendingForget = true;
        clearError();
        lock();
        return;
    }
    if (m_state == QLatin1String("broken")) {
        m_pendingForget = true;
        clearError();
        repairMount();
        return;
    }
    finishForget();
}

void Backend::finishForget() {
    m_pendingForget = false;
    const QString name = vaultName();
    m_config->clearVault();
    m_config->save();
    m_vaultMissing = false;
    m_externalMount = false;
    setState(QStringLiteral("noVault"));
    clearError();
    emit vaultChanged();
    emit toast(QStringLiteral("forgotten"), name);
}

void Backend::cancelDeferredActions() {
    m_quitAfterLock = false;
    m_exitLockInProgress = false;
    m_pendingForget = false;
}

void Backend::exitGracefully() {
    if (m_busy) {
        m_quitAfterLock = true;
        return;
    }
    if (m_state == QLatin1String("unlocked")) {
        m_quitAfterLock = true;
        m_exitLockInProgress = true;
        clearError();
        lock();
        return;
    }
    m_quitAfterLock = false;
    m_exitLockInProgress = false;
    emit quitRequested();
}

void Backend::maybeFinishDeferredExit(bool succeeded) {
    if (!m_quitAfterLock || m_busy)
        return;
    if (m_exitLockInProgress) {
        m_exitLockInProgress = false;
        if (succeeded) {
            m_quitAfterLock = false;
            emit quitRequested();
        }
        // On failure keep m_quitAfterLock so a retry from the dialog still
        // quits after the vault is locked.
        return;
    }
    if (succeeded && m_state == QLatin1String("unlocked")) {
        // Another operation finished while the vault is still mounted.
        m_exitLockInProgress = true;
        clearError();
        lock();
        return;
    }
    if (m_state != QLatin1String("unlocked") && m_state != QLatin1String("broken")) {
        m_quitAfterLock = false;
        emit quitRequested();
    }
}

void Backend::setSetting(const QString &key, const QVariant &value) {
    m_config->setSetting(key, value);
    m_config->save();
    emit settingsChanged();
}

QString Backend::copyDiagnostics() const {
    QStringList lines;
    lines << QStringLiteral("personal-vault %1").arg(appVersion());
    lines << QStringLiteral("gocryptfs: %1 %2")
                 .arg(m_runner->available() ? QStringLiteral("yes") : QStringLiteral("no"),
                      m_runner->version());
    lines << QStringLiteral("FUSE: %1").arg(m_runner->fuseAvailable() ? QStringLiteral("yes") : QStringLiteral("no"));
    lines << QStringLiteral("portal: %1").arg(m_picker->available() ? QStringLiteral("yes") : QStringLiteral("no"));
    lines << QStringLiteral("notifications: %1")
                 .arg(m_notifier->available() ? QStringLiteral("yes") : QStringLiteral("no"));
    lines << QStringLiteral("tar: %1").arg(tarAvailable() ? QStringLiteral("yes") : QStringLiteral("no"));
    lines << QStringLiteral("state: %1").arg(m_state);
    lines << QStringLiteral("cipher: %1").arg(cipherDir());
    lines << QStringLiteral("mount: %1").arg(mountDir());
    lines << QStringLiteral("mount probe: %1").arg(static_cast<int>(m_mountTable->probe(mountDir())));
    lines << QStringLiteral("last exit code: %1").arg(m_lastExitCode);
    if (!m_errorKind.isEmpty())
        lines << QStringLiteral("error: %1").arg(m_errorKind);
    if (!m_errorDetail.isEmpty())
        lines << QStringLiteral("detail: %1").arg(m_errorDetail);
    return lines.join(QLatin1Char('\n'));
}

void Backend::launchInstaller() {
    QProcess::startDetached(QStringLiteral("xdg-terminal-exec"),
                            {QStringLiteral("--app-id=personal-vault-install"), QStringLiteral("-e"),
                             QStringLiteral("omarchy"), QStringLiteral("pkg"),
                             QStringLiteral("add"), QStringLiteral("gocryptfs")});
    m_installerTicks = 0;
    m_installerTimer.start(2000);
}

void Backend::installerPoll() {
    m_runner->detect();
    if (m_runner->available()) {
        m_installerTimer.stop();
        refresh();
        emit toast(QStringLiteral("installed"), QString());
        return;
    }
    if (++m_installerTicks >= 30)
        m_installerTimer.stop();
}

void Backend::dismissLegacyNotice() {
    m_config->setSetting(QStringLiteral("legacyNoticeDismissed"), true);
    m_config->save();
    emit noticeChanged();
}

void Backend::dismissExistingNotice() {
    m_config->setSetting(QStringLiteral("existingNoticeDismissed"), true);
    m_config->save();
    emit noticeChanged();
}

void Backend::requestActivation() { emit activateRequested(); }

void Backend::onProcessStarted(const QString &) {}

void Backend::onProcessError(const QString &op, const QString &errorString) {
    if (op == QLatin1String("unlock") || op == QLatin1String("create"))
        finishFailure(op, -1, errorString, false);
    else if (op == QLatin1String("lock") || op == QLatin1String("forceLock") ||
             op == QLatin1String("repair"))
        finishFailure(op, -1, errorString, false);
}

void Backend::onOperationFinished(const QString &op, int exitCode, const QString &errorOutput,
                                  bool crashed) {
    if (op == QLatin1String("version") || op == QLatin1String("holders"))
        return;
    if (op == QLatin1String("create")) {
        if (exitCode == 0 && QFileInfo::exists(cipherDir() + QStringLiteral("/gocryptfs.conf"))) {
            m_config->save();
            emit vaultChanged();
            finishSuccess(op);
        } else {
            finishFailure(op, exitCode, errorOutput, crashed);
            m_config->clearVault();
            emit vaultChanged();
        }
        return;
    }
    if (op == QLatin1String("lock") || op == QLatin1String("forceLock")) {
        if (exitCode != 0) {
            finishFailure(op, exitCode, errorOutput, crashed);
            return;
        }
        m_verifyTicks = 0;
        m_lockVerifyTimer.start();
        return;
    }
    if (op == QLatin1String("repair")) {
        // mountinfo is cached; refresh before verifying the lazy unmount so a
        // successful repair is not reported as a failure.
        m_mountTable->refresh();
        const MountState state = m_mountTable->probe(mountDir());
        if (exitCode == 0 && state != MountState::Stale && state != MountState::Broken &&
            state != MountState::Mounted)
            finishSuccess(op);
        else
            finishFailure(op, exitCode, errorOutput, crashed);
        return;
    }
    if (op == QLatin1String("unlock")) {
        // When mounted in the foreground, the decryptor exits on unmount;
        // when mounted as a daemon, it exits 0 once the mount is ready.
        if (m_state == QLatin1String("locking"))
            return;
        if (m_state == QLatin1String("unlocked"))
            reconcile();
        else if (exitCode == 0 && !crashed) {
            m_mountTable->refresh();
            const MountState state = m_mountTable->probe(mountDir());
            if (state == MountState::Mounted &&
                MountTable::isSamePath(m_mountTable->sourceAt(mountDir()), cipherDir())) {
                finishSuccess(QStringLiteral("unlock"));
                return;
            }
            finishFailure(op, exitCode, errorOutput, crashed);
        } else {
            finishFailure(op, exitCode, errorOutput, crashed);
        }
    }
}

void Backend::finishSuccess(const QString &op) {
    m_pollTimer.start(1500);
    m_lockVerifyTimer.stop();
    if (op == QLatin1String("unlock")) {
        m_externalMount = false;
        setState(QStringLiteral("unlocked"));
        clearError();
        setBusy(false, QString());
        if (notificationsEnabled())
            m_notifier->notify(tr("Vault unlocked"),
                               tr("Your files are ready at %1.").arg(mountDir()), 1,
                               {QStringLiteral("open"), tr("Open"),
                                QStringLiteral("dismiss"), tr("Dismiss")});
        maybeFinishDeferredExit(true);
        return;
    }
    if (op == QLatin1String("create")) {
        setState(QStringLiteral("locked"));
        clearError();
        setBusy(false, QString());
        emit toast(QStringLiteral("created"), vaultName());
        emit vaultCreated();
        maybeFinishDeferredExit(true);
        return;
    }
    if (op == QLatin1String("lock") || op == QLatin1String("forceLock")) {
        m_runner->stopMount(true);
        maybeRemoveCreatedMountDir();
        m_holders.clear();
        m_holderCount = 0;
        emit holdersChanged();
        setState(QStringLiteral("locked"));
        clearError();
        setBusy(false, QString());
        if (m_state == QLatin1String("locked") && notificationsEnabled())
            m_notifier->notify(tr("Vault locked"), tr("Your files are encrypted again."), 1);
        emit toast(QStringLiteral("locked"), vaultName());
        if (m_pendingForget)
            finishForget();
        maybeFinishDeferredExit(true);
        return;
    }
    if (op == QLatin1String("repair")) {
        setState(m_config->hasVault() ? QStringLiteral("locked") : QStringLiteral("noVault"));
        clearError();
        setBusy(false, QString());
        if (m_pendingForget)
            finishForget();
        maybeFinishDeferredExit(true);
    }
}

void Backend::finishFailure(const QString &op, int exitCode, const QString &errorOutput, bool crashed) {
    m_lastExitCode = exitCode;
    m_pollTimer.start(1500);
    m_lockVerifyTimer.stop();
    QString kind = crashed ? QStringLiteral("processFailed") : m_runner->mapExitCode(exitCode);
    if (op == QLatin1String("lock") || op == QLatin1String("forceLock")) {
        kind = QStringLiteral("mountBusy");
        setState(QStringLiteral("unlocked"));
        setError(kind, errorOutput.isEmpty() ? tr("Close the apps using the vault and try again.")
                                             : errorOutput);
        collectHolders();
        emit lockBlocked();
        m_holderCount = m_holderCount > 0 ? m_holderCount : m_holders.size();
        setBusy(false, QString());
        // Legacy parity: a failed (including lazy) unmount is a critical alert.
        m_notifier->notify(tr("Vault Error"),
                           tr("Failed to lock vault at %1!").arg(mountDir()), 2);
        maybeFinishDeferredExit(false);
        return;
    }
    if (op == QLatin1String("repair")) {
        setState(QStringLiteral("broken"));
        setError(QStringLiteral("unknown"), detailOf(errorOutput, exitCode));
        m_pendingForget = false;
        setBusy(false, QString());
        m_notifier->notify(tr("Vault could not be locked"),
                           tr("Repair failed. %1").arg(detailOf(errorOutput, exitCode)), 2);
        maybeFinishDeferredExit(false);
        return;
    }
    if (op == QLatin1String("create")) {
        setState(QStringLiteral("noVault"));
        setError(kind, detailOf(errorOutput, exitCode));
        setBusy(false, QString());
        if (m_createdCipherDir && isEmptyDirectory(cipherDir()))
            QDir().rmdir(cipherDir());
        if (m_createdMountDir && isEmptyDirectory(mountDir()))
            QDir().rmdir(mountDir());
        maybeFinishDeferredExit(false);
        return;
    }
    setState(QStringLiteral("locked"));
    setError(kind == QLatin1String("processFailed") && crashed
                 ? QStringLiteral("processFailed")
                 : kind,
             detailOf(errorOutput, exitCode));
    setBusy(false, QString());
    maybeFinishDeferredExit(false);
}

void Backend::verifyLock() {
    const MountState state = m_mountTable->probe(mountDir());
    if (state != MountState::Mounted && state != MountState::Stale && state != MountState::Broken) {
        finishSuccess(m_pendingOp);
        return;
    }
    if (++m_verifyTicks >= 20) {
        finishFailure(m_pendingOp, 0, tr("The mount is still present."), false);
    }
}

void Backend::maybeRemoveCreatedMountDir() {
    if (!m_createdMountDir)
        return;
    m_createdMountDir = false;
    if (QFileInfo::exists(mountDir()) && isEmptyDirectory(mountDir()))
        QDir().rmdir(mountDir());
}

void Backend::collectHolders() {
    if (m_runner->lsofAvailable())
        m_runner->collectHolders(mountDir());
    else
        onHoldersReady(QVariantList(), 0);
}

void Backend::onHoldersReady(const QVariantList &holders, int total) {
    m_holders = holders.mid(0, 20);
    m_holderCount = total;
    emit holdersChanged();
}

void Backend::onSessionLock() {
    if (!m_state.isEmpty() && m_state == QLatin1String("unlocked") && lockOnSessionLock()) {
        if (m_busy)
            m_sessionLockWhileBusy = true;
        else
            lock();
    } else if (m_busy) {
        m_sessionLockWhileBusy = true;
    }
}

void Backend::onSleeping(bool sleeping) {
    if (sleeping)
        onSessionLock();
}
