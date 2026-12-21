#include "core/Sha256Verifier.hpp"

#include <QFile>
#include <openssl/evp.h>

#include <array>

namespace up::core {

namespace {

// Потоковое вычисление дайджеста без загрузки всего файла в память
QString digestStream(QFile& file, QString* errorOut) {
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) {
        if (errorOut) *errorOut = QStringLiteral("Не удалось создать контекст EVP");
        return {};
    }

    if (EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr) != 1) {
        EVP_MD_CTX_free(ctx);
        if (errorOut) *errorOut = QStringLiteral("Ошибка инициализации SHA256");
        return {};
    }

    std::array<char, 65536> buffer{};
    while (!file.atEnd()) {
        const qint64 read = file.read(buffer.data(), static_cast<qint64>(buffer.size()));
        if (read < 0) {
            EVP_MD_CTX_free(ctx);
            if (errorOut) *errorOut = file.errorString();
            return {};
        }
        if (read > 0 && EVP_DigestUpdate(ctx, buffer.data(), static_cast<size_t>(read)) != 1) {
            EVP_MD_CTX_free(ctx);
            if (errorOut) *errorOut = QStringLiteral("Ошибка обновления хеша");
            return {};
        }
    }

    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int digestLen = 0;
    const int ok = EVP_DigestFinal_ex(ctx, digest.data(), &digestLen);
    EVP_MD_CTX_free(ctx);

    if (ok != 1) {
        if (errorOut) *errorOut = QStringLiteral("Ошибка финализации хеша");
        return {};
    }

    return QByteArray(reinterpret_cast<const char*>(digest.data()),
                      static_cast<qsizetype>(digestLen))
        .toHex()
        .toLower();
}

}

QString Sha256Verifier::hashData(const QByteArray& data) {
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int digestLen = 0;
    if (EVP_Digest(data.constData(),
                   static_cast<size_t>(data.size()),
                   digest.data(),
                   &digestLen,
                   EVP_sha256(),
                   nullptr) != 1) {
        return {};
    }

    return QByteArray(reinterpret_cast<const char*>(digest.data()),
                      static_cast<qsizetype>(digestLen))
        .toHex()
        .toLower();
}

QString Sha256Verifier::hashFile(const QString& filePath, QString* errorOut) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = file.errorString();
        return {};
    }
    return digestStream(file, errorOut);
}

bool Sha256Verifier::verifyFile(const QString& filePath,
                                const QString& expectedHex,
                                QString* errorOut) {
    const QString actual = hashFile(filePath, errorOut);
    if (actual.isEmpty()) {
        return false;
    }

    const QString normalized = expectedHex.trimmed().toLower();
    if (normalized.size() != 64) {
        if (errorOut) *errorOut = QStringLiteral("Неверная длина ожидаемого SHA256");
        return false;
    }

    if (actual != normalized) {
        if (errorOut) *errorOut = QStringLiteral("Контрольная сумма SHA256 не совпала");
        return false;
    }
    return true;
}

}