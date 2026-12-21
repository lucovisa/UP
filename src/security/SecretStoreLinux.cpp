#include "security/SecretStore.hpp"

#include <libsecret/secret.h>

namespace up::security {

namespace {

// Схема связки ключей без привязки к форматам подписок
const SecretSchema* upSecretSchema() {
    static const SecretSchema schema = {
        "io.github.upproxy.Secrets",
        SECRET_SCHEMA_NONE,
        {
            {"key", SECRET_SCHEMA_ATTRIBUTE_STRING},
            {nullptr, SECRET_SCHEMA_ATTRIBUTE_INVALID}
        }
    };
    return &schema;
}

}

class SecretStoreLinux final : public SecretStore {
public:
    bool writeSecret(const QString& key,
                     const QString& secret,
                     QString* errorOut = nullptr) override {
        GError* error = nullptr;
        const QByteArray keyUtf8 = key.toUtf8();
        const QByteArray secretUtf8 = secret.toUtf8();

        const gboolean ok = secret_password_store_sync(
            upSecretSchema(),
            SECRET_COLLECTION_DEFAULT,
            "UP Secret",
            secretUtf8.constData(),
            nullptr,
            &error,
            "key",
            keyUtf8.constData(),
            nullptr);

        if (!ok) {
            if (errorOut) {
                *errorOut = error ? QString::fromUtf8(error->message)
                                  : QStringLiteral("Ошибка записи в Keyring");
            }
            if (error) g_error_free(error);
            return false;
        }
        return true;
    }

    bool readSecret(const QString& key,
                    QString* outSecret,
                    QString* errorOut = nullptr) override {
        if (!outSecret) {
            return false;
        }

        GError* error = nullptr;
        const QByteArray keyUtf8 = key.toUtf8();

        gchar* raw = secret_password_lookup_sync(
            upSecretSchema(),
            nullptr,
            &error,
            "key",
            keyUtf8.constData(),
            nullptr);

        if (error) {
            if (errorOut) *errorOut = QString::fromUtf8(error->message);
            g_error_free(error);
            return false;
        }

        if (!raw) {
            if (errorOut) *errorOut = QStringLiteral("Секрет не найден");
            return false;
        }

        *outSecret = QString::fromUtf8(raw);
        secret_password_free(raw);
        return true;
    }

    bool removeSecret(const QString& key,
                      QString* errorOut = nullptr) override {
        GError* error = nullptr;
        const QByteArray keyUtf8 = key.toUtf8();

        const gboolean ok = secret_password_clear_sync(
            upSecretSchema(),
            nullptr,
            &error,
            "key",
            keyUtf8.constData(),
            nullptr);

        if (!ok) {
            if (errorOut) {
                *errorOut = error ? QString::fromUtf8(error->message)
                                  : QStringLiteral("Ошибка удаления из Keyring");
            }
            if (error) g_error_free(error);
            return false;
        }
        return true;
    }
};

// Создание экземпляра хранилища для Linux
std::unique_ptr<SecretStore> SecretStore::create() {
    return std::make_unique<SecretStoreLinux>();
}

}
