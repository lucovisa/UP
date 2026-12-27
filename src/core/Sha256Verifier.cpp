#include "core/Sha256Verifier.hpp"

#include <QCryptographicHash>
#include <QByteArrayView>
#include <QFile>

namespace up::core {

namespace {

// Потоковое вычисление SHA-256 без загрузки всего файла в память
QString digestStream(QFile& file, QString* errorOut) {
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buffer(65536, Qt::Uninitialized);

    while (!file.atEnd()) {
        const qint64 read = file.read(buffer.data(), buffer.size());
        if (read < 0) {
            if (errorOut) *errorOut = file.errorString();
            return {};
        }
        if (read > 0) {
            hash.addData(QByteArrayView(buffer.constData(), read));
        }
    }

    return QString::fromLatin1(hash.result().toHex());
}

} // namespace

QString Sha256Verifier::hashData(const QByteArray& data) {
    return QString::fromLatin1(
        QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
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

} // namespace up::core
