#include "subscriptions/GeoUpdater.hpp"

#include "core/Sha256Verifier.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace up::subscriptions {

namespace {

// Ограничиваем имя файла чтобы исключить выход за пределы каталога баз
bool isSafeAssetName(const QString& name) {
    if (name.isEmpty() || name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\')) ||
        name.contains(QStringLiteral(".."))) {
        return false;
    }
    return name.endsWith(QStringLiteral(".dat")) || name.endsWith(QStringLiteral(".srs")) ||
           name.endsWith(QStringLiteral(".db"));
}

}

GeoUpdater::GeoUpdater(QObject* parent)
    : QObject(parent) {}

QString GeoUpdater::geoDirectory() const {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath(QStringLiteral("geo"));
}

bool GeoUpdater::installVerifiedAsset(const QString& fileName,
                                      const QString& stagedFilePath,
                                      const QString& expectedSha256,
                                      QString* errorOut) {
    if (!isSafeAssetName(fileName)) {
        if (errorOut) *errorOut = QStringLiteral("Недопустимое имя базы маршрутизации");
        return false;
    }

    if (!up::core::Sha256Verifier::verifyFile(stagedFilePath, expectedSha256, errorOut)) {
        return false;
    }

    QDir dir(geoDirectory());
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) *errorOut = QStringLiteral("Не удалось создать каталог баз");
        return false;
    }

    QFile src(stagedFilePath);
    if (!src.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = src.errorString();
        return false;
    }

    const QString targetPath = dir.filePath(fileName);
    QSaveFile dest(targetPath);
    dest.setDirectWriteFallback(false);
    if (!dest.open(QIODevice::WriteOnly)) {
        if (errorOut) *errorOut = dest.errorString();
        return false;
    }

    const QByteArray payload = src.readAll();
    if (dest.write(payload) != payload.size() || !dest.commit()) {
        dest.cancelWriting();
        if (errorOut) *errorOut = dest.errorString();
        return false;
    }

    return true;
}

void GeoUpdater::updateAsset(const QString& fileName,
                             const QString& downloadUrl,
                             const QString& expectedSha256) {
    if (!isSafeAssetName(fileName)) {
        emit assetUpdated(fileName, false, QStringLiteral("Недопустимое имя базы маршрутизации"));
        return;
    }

    QNetworkRequest req{QUrl(downloadUrl)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply* reply = m_network.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, fileName, expectedSha256]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit assetUpdated(fileName, false, reply->errorString());
            return;
        }

        QTemporaryFile tempFile;
        tempFile.setAutoRemove(true);
        if (!tempFile.open()) {
            emit assetUpdated(fileName, false, tempFile.errorString());
            return;
        }

        const QByteArray data = reply->readAll();
        if (tempFile.write(data) != data.size() || !tempFile.flush()) {
            emit assetUpdated(fileName, false, tempFile.errorString());
            return;
        }

        const QString tempPath = tempFile.fileName();
        tempFile.close();

        QString error;
        if (!installVerifiedAsset(fileName, tempPath, expectedSha256, &error)) {
            emit assetUpdated(fileName, false, error);
            return;
        }

        emit assetUpdated(fileName, true, QStringLiteral("База обновлена"));
    });
}

}