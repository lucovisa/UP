#pragma once

#include <QByteArray>
#include <QString>

namespace up::core {

enum class CoreKind {
    Xray,
    SingBox
};

class ConfigValidator {
public:
    static bool validateConfigFile(CoreKind core,
                                   const QString& coreBinaryPath,
                                   const QString& configPath,
                                   QString* errorOut = nullptr,
                                   int timeoutMs = 10000);

    static bool writeValidatedAtomic(CoreKind core,
                                     const QString& coreBinaryPath,
                                     const QString& targetConfigPath,
                                     const QByteArray& jsonPayload,
                                     QString* errorOut = nullptr);
};

}