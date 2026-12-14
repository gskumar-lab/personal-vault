#include "configstore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
QString homePath() { return QDir::homePath(); }

QString cleanName(QString name) {
    name = name.trimmed();
    name.remove(QRegularExpression(QStringLiteral("[\\x00-\\x1f\\x7f/]")));
    if (name.size() > 64)
        name.truncate(64);
    return name;
}

QString defaultName(const QString &cipherDir) {
    QString base = QFileInfo(cipherDir).fileName();
    while (base.startsWith(QLatin1Char('.')) && base.size() > 1)
        base.remove(0, 1);
    return cleanName(base.isEmpty() ? QStringLiteral("Vault") : base);
}

QString defaultConfigDirectory() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return (base.isEmpty() ? QDir::homePath() + QStringLiteral("/.config") : base) +
           QStringLiteral("/personal-vault");
}
}  // namespace

ConfigStore::ConfigStore(const QString &configDirectory, QObject *parent)
    : QObject(parent),
      m_directory(configDirectory.isEmpty() ? defaultConfigDirectory() : configDirectory) {
    m_path = m_directory + "/config.json";
    applyDefaults();
}

void ConfigStore::applyDefaults() {
    m_vault = QVariantMap();
    m_settings = QVariantMap{{QStringLiteral("notifications"), true},
                             {QStringLiteral("idleLockMinutes"), 0},
                             {QStringLiteral("lockOnSessionLock"), true},
                             {QStringLiteral("keepOpenOnQuit"), false},
                             {QStringLiteral("textSizePercent"), 100},
                             {QStringLiteral("existingNoticeDismissed"), false}};
    m_existingVaultDetected = false;
    m_suggestedCipher.clear();
    m_suggestedMount.clear();
}

bool ConfigStore::hasVault() const {
    return m_vault.value(QStringLiteral("cipherDir")).toString().isEmpty() == false &&
           m_vault.value(QStringLiteral("mountDir")).toString().isEmpty() == false;
}

QString ConfigStore::expandPath(const QString &path) {
    QString value = path.trimmed();
    if (value.isEmpty() || value.contains(QChar('\0')) || value.contains(QLatin1Char('\n')) ||
        value.contains(QLatin1Char('\r')))
        return {};
    if (value == QLatin1String("~"))
        value = homePath();
    else if (value.startsWith(QStringLiteral("~/")))
        value = homePath() + value.mid(1);
    const QString cleaned = QDir::cleanPath(value);
    return cleaned.startsWith(QLatin1Char('/')) ? cleaned : QString();
}

QString ConfigStore::canonicalize(const QString &path) {
    QString cleaned = QDir::cleanPath(path);
    if (cleaned.isEmpty())
        return {};
    QFileInfo info(cleaned);
    if (info.exists()) {
        const QString canonical = info.canonicalFilePath();
        return canonical.isEmpty() ? cleaned : canonical;
    }
    QString ancestor = info.absolutePath();
    if (ancestor.isEmpty())
        return cleaned;
    QStringList tail;
    if (!info.fileName().isEmpty() && info.fileName() != QLatin1String("."))
        tail.prepend(info.fileName());
    while (!QFileInfo::exists(ancestor) && ancestor != QLatin1String("/")) {
        const QString part = QFileInfo(ancestor).fileName();
        const QString parent = QFileInfo(ancestor).absolutePath();
        if (part.isEmpty() || parent == ancestor)
            break;
        tail.prepend(part);
        ancestor = parent;
    }
    QString base = QFileInfo(ancestor).canonicalFilePath();
    if (base.isEmpty())
        base = ancestor;
    for (const auto &part : tail)
        base += QLatin1Char('/') + part;
    return QDir::cleanPath(base);
}

bool ConfigStore::load() {
    applyDefaults();
    m_status = Status::Missing;
    m_errorDetail.clear();
    m_loaded = true;

    QFile file(m_path);
    if (!file.exists())
        return true;
    if (!file.open(QIODevice::ReadOnly)) {
        m_status = Status::Unreadable;
        m_errorDetail = file.errorString();
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        m_status = Status::Corrupt;
        m_errorDetail = parseError.errorString();
        return false;
    }
    const QJsonObject root = document.object();
    const QJsonObject vaultJson = root.value(QStringLiteral("vault")).toObject();
    if (!vaultJson.isEmpty()) {
        QVariantMap vault;
        for (const auto &key : {QStringLiteral("cipherDir"), QStringLiteral("mountDir"), QStringLiteral("name")}) {
            const QString value = vaultJson.value(key).toString();
            if (key == QLatin1String("name"))
                vault.insert(key, cleanName(value));
            else
                vault.insert(key, canonicalize(expandPath(value)));
        }
        if (!vault.value(QStringLiteral("cipherDir")).toString().isEmpty() &&
            !vault.value(QStringLiteral("mountDir")).toString().isEmpty())
            m_vault = vault;
    }
    const QJsonObject settingsJson = root.value(QStringLiteral("settings")).toObject();
    for (auto it = settingsJson.begin(); it != settingsJson.end(); ++it) {
        if (it.key() == QLatin1String("notifications"))
            m_settings.insert(it.key(), it.value().toBool(true));
        else if (it.key() == QLatin1String("idleLockMinutes"))
            m_settings.insert(it.key(), qBound(0, it.value().toInt(0), 1440));
        else if (it.key() == QLatin1String("lockOnSessionLock"))
            m_settings.insert(it.key(), it.value().toBool(true));
        else if (it.key() == QLatin1String("keepOpenOnQuit"))
            m_settings.insert(it.key(), it.value().toBool(false));
        else if (it.key() == QLatin1String("textSizePercent"))
            m_settings.insert(it.key(), qBound(80, it.value().toInt(100), 160));
        else if (it.key() == QLatin1String("existingNoticeDismissed"))
            m_settings.insert(it.key(), it.value().toBool(false));
    }
    m_status = Status::Ok;
    return true;
}

bool ConfigStore::save() {
    QDir directory(m_directory);
    if (!directory.exists() && !directory.mkpath(m_directory)) {
        m_status = Status::WriteFailed;
        m_errorDetail = QStringLiteral("Could not create config directory");
        return false;
    }
    QFile::setPermissions(m_directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    // A corrupt file is preserved until the user's next save, then archived.
    if (m_status == Status::Corrupt) {
        const QString archive = m_path + QStringLiteral(".corrupt-") +
                                QString::number(QDateTime::currentMSecsSinceEpoch());
        QFile::rename(m_path, archive);
    }

    QJsonObject vaultJson;
    if (hasVault()) {
        vaultJson.insert(QStringLiteral("cipherDir"), m_vault.value(QStringLiteral("cipherDir")).toString());
        vaultJson.insert(QStringLiteral("mountDir"), m_vault.value(QStringLiteral("mountDir")).toString());
        vaultJson.insert(QStringLiteral("name"), m_vault.value(QStringLiteral("name")).toString());
    }
    QJsonObject settingsJson;
    for (auto it = m_settings.constBegin(); it != m_settings.constEnd(); ++it)
        settingsJson.insert(it.key(), QJsonValue::fromVariant(it.value()));
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    if (hasVault())
        root.insert(QStringLiteral("vault"), vaultJson);
    root.insert(QStringLiteral("settings"), settingsJson);

    QSaveFile file(m_path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_status = Status::WriteFailed;
        m_errorDetail = file.errorString();
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        m_status = Status::WriteFailed;
        m_errorDetail = file.errorString();
        return false;
    }
    QFile::setPermissions(m_path, QFile::ReadOwner | QFile::WriteOwner);
    m_status = Status::Ok;
    m_errorDetail.clear();
    m_loaded = true;
    emit changed();
    return true;
}

void ConfigStore::setVault(const QVariantMap &vault) {
    QVariantMap normalized;
    const QString cipher = canonicalize(expandPath(vault.value(QStringLiteral("cipherDir")).toString()));
    const QString mount = canonicalize(expandPath(vault.value(QStringLiteral("mountDir")).toString()));
    normalized.insert(QStringLiteral("cipherDir"), cipher);
    normalized.insert(QStringLiteral("mountDir"), mount);
    QString name = cleanName(vault.value(QStringLiteral("name")).toString());
    if (name.isEmpty())
        name = defaultName(cipher);
    normalized.insert(QStringLiteral("name"), name);
    m_vault = normalized;
    emit changed();
}

void ConfigStore::clearVault() {
    m_vault.clear();
    emit changed();
}

void ConfigStore::setSetting(const QString &key, const QVariant &value) {
    const bool booleanKey = key == QLatin1String("notifications") ||
                            key == QLatin1String("lockOnSessionLock") ||
                            key == QLatin1String("keepOpenOnQuit") ||
                            key == QLatin1String("existingNoticeDismissed");
    const bool idleKey = key == QLatin1String("idleLockMinutes");
    const bool textSizeKey = key == QLatin1String("textSizePercent");
    if (!booleanKey && !idleKey && !textSizeKey)
        return;
    if (booleanKey)
        m_settings.insert(key, value.toBool());
    else if (idleKey)
        m_settings.insert(key, qBound(0, value.toInt(), 1440));
    else
        m_settings.insert(key, qBound(80, value.toInt(), 160));
    emit changed();
}

void ConfigStore::detectExistingVaultIfNeeded() {
    if (m_status != Status::Missing && m_status != Status::Ok)
        return;
    const QString cipher = homePath() + "/.vault_cipher";
    if (QFileInfo::exists(cipher + "/gocryptfs.conf")) {
        m_existingVaultDetected = true;
        m_suggestedCipher = canonicalize(cipher);
        m_suggestedMount = canonicalize(homePath() + "/Vault");
        emit changed();
    }
}
