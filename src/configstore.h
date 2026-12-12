#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantMap>

// JSON config at ${XDG_CONFIG_HOME:-$HOME/.config}/personal-vault/config.json.
// Contains paths and settings only; never a secret. The legacy shell config is
// read once and never modified.
class ConfigStore : public QObject {
    Q_OBJECT

public:
    enum class Status { Missing, Ok, Corrupt, Unreadable, WriteFailed };
    Q_ENUM(Status)

    explicit ConfigStore(const QString &configDirectory = {}, QObject *parent = nullptr);

    bool load();
    bool save();
    bool isLoaded() const { return m_loaded; }
    bool hasVault() const;

    QVariantMap vault() const { return m_vault; }
    void setVault(const QVariantMap &vault);
    void clearVault();

    QVariantMap settings() const { return m_settings; }
    void setSetting(const QString &key, const QVariant &value);

    QString path() const { return m_path; }
    QString configDirectory() const { return m_directory; }
    Status status() const { return m_status; }
    QString errorDetail() const { return m_errorDetail; }

    // Imports the legacy shell config once. Never sources or executes it.
    void importLegacyIfNeeded();
    // Test seam: production always uses the hardcoded legacy path below.
    void setLegacyConfigPath(const QString &path) { m_legacyPath = path; }
    bool legacyImported() const { return m_legacyImported; }
    void setLegacyImported(bool imported);
    bool existingVaultDetected() const { return m_existingVaultDetected; }
    QString suggestedCipher() const { return m_suggestedCipher; }
    QString suggestedMount() const { return m_suggestedMount; }

    // Static helpers for validation and tests. expandPath only understands a
    // leading ~ and, for legacy import, literal $HOME / ${HOME}.
    static QString expandPath(const QString &path, bool allowHomeVariable = false);
    static QVariantMap parseLegacyConfig(const QString &contents);
    static QString canonicalize(const QString &path);

signals:
    void changed();

private:
    void applyDefaults();
    void readLegacyNotice(const QJsonObject &root);

    QString m_directory;
    QString m_path;
    QString m_legacyPath;
    bool m_loaded = false;
    QVariantMap m_vault;
    QVariantMap m_settings;
    Status m_status = Status::Missing;
    QString m_errorDetail;
    bool m_legacyImported = false;
    bool m_existingVaultDetected = false;
    QString m_suggestedCipher;
    QString m_suggestedMount;
};
