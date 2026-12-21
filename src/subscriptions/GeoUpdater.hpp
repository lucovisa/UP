#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

namespace up::subscriptions {

class GeoUpdater : public QObject {
    Q_OBJECT

public:
    explicit GeoUpdater(QObject* parent = nullptr);

    QString geoDirectory() const;
    void updateAsset(const QString& fileName,
                     const QString& downloadUrl,
                     const QString& expectedSha256);

signals:
    void assetUpdated(const QString& fileName, bool ok, const QString& message);

private:
    bool installVerifiedAsset(const QString& fileName,
                              const QString& stagedFilePath,
                              const QString& expectedSha256,
                              QString* errorOut);

    QNetworkAccessManager m_network;
};

}