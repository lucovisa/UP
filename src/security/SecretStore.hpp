#pragma once

#include <QString>
#include <memory>

namespace up::security {

class SecretStore {
public:
    virtual ~SecretStore() = default;

    // Фабрика создания платформенного хранилища секретов
    static std::unique_ptr<SecretStore> create();

    virtual bool writeSecret(const QString& key,
                             const QString& secret,
                             QString* errorOut = nullptr) = 0;
    virtual bool readSecret(const QString& key,
                            QString* outSecret,
                            QString* errorOut = nullptr) = 0;
    virtual bool removeSecret(const QString& key,
                              QString* errorOut = nullptr) = 0;
};

}
