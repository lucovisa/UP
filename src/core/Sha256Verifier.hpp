#pragma once

#include <QByteArray>
#include <QString>

namespace up::core {

class Sha256Verifier {
public:
    static QString hashData(const QByteArray& data);
    static QString hashFile(const QString& filePath, QString* errorOut = nullptr);
    static bool verifyFile(const QString& filePath,
                           const QString& expectedHex,
                           QString* errorOut = nullptr);
};

}