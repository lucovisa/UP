#include "security/SecretStore.hpp"

#include <QJniEnvironment>
#include <QJniObject>

namespace up::security {

class SecretStoreAndroid final : public SecretStore {
public:
    bool writeSecret(const QString& key,
                     const QString& secret,
                     QString* errorOut = nullptr) override {
        QJniEnvironment env;
        const QJniObject jKey = QJniObject::fromString(key);
        const QJniObject jSecret = QJniObject::fromString(secret);

        const jboolean ok = QJniObject::callStaticMethod<jboolean>(
            "io/github/upproxy/KeystoreBridge",
            "putSecret",
            "(Ljava/lang/String;Ljava/lang/String;)Z",
            jKey.object<jstring>(),
            jSecret.object<jstring>());

        if (!ok && errorOut) {
            *errorOut = QStringLiteral("Ошибка записи в Android Keystore");
        }
        return ok == JNI_TRUE;
    }

    bool readSecret(const QString& key,
                    QString* outSecret,
                    QString* errorOut = nullptr) override {
        if (!outSecret) {
            return false;
        }

        const QJniObject jKey = QJniObject::fromString(key);
        const QJniObject res = QJniObject::callStaticMethod<jstring>(
            "io/github/upproxy/KeystoreBridge",
            "getSecret",
            "(Ljava/lang/String;)Ljava/lang/String;",
            jKey.object<jstring>());

        if (!res.isValid()) {
            if (errorOut) *errorOut = QStringLiteral("Секрет не найден в Keystore");
            return false;
        }

        *outSecret = res.toString();
        return true;
    }

    bool removeSecret(const QString& key,
                      QString* errorOut = nullptr) override {
        const QJniObject jKey = QJniObject::fromString(key);
        const jboolean ok = QJniObject::callStaticMethod<jboolean>(
            "io/github/upproxy/KeystoreBridge",
            "removeSecret",
            "(Ljava/lang/String;)Z",
            jKey.object<jstring>());

        if (!ok && errorOut) {
            *errorOut = QStringLiteral("Ошибка удаления из Android Keystore");
        }
        return ok == JNI_TRUE;
    }
};

// Создание экземпляра хранилища для Android
std::unique_ptr<SecretStore> SecretStore::create() {
    return std::make_unique<SecretStoreAndroid>();
}

}
