#pragma once

#include "core/CoreManager.hpp"
#include "network/KillSwitchController.hpp"
#include "network/PingService.hpp"
#include "subscriptions/GeoUpdater.hpp"
#include "ui/ServerListModel.hpp"
#include "security/SecretStore.hpp"

#include <memory>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QStringList>

namespace up::app {

class ApplicationController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString runMode READ runMode WRITE setRunMode NOTIFY runModeChanged)
    Q_PROPERTY(bool localDns READ localDns WRITE setLocalDns NOTIFY localDnsChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filterTextChanged)
    Q_PROPERTY(QString logsText READ logsText NOTIFY logsTextChanged)
    Q_PROPERTY(up::ui::ServerListModel* serversModel READ serversModel CONSTANT)

public:
    explicit ApplicationController(QObject* parent = nullptr);

    bool isConnected() const;
    QString statusText() const;
    QString runMode() const;
    void setRunMode(const QString& mode);
    bool localDns() const;
    void setLocalDns(bool enabled);
    QString filterText() const;
    void setFilterText(const QString& text);
    QString logsText() const;
    up::ui::ServerListModel* serversModel();

    Q_INVOKABLE void importSubscriptionPayload(const QString& rawPayload);
    Q_INVOKABLE void fetchSubscription(const QString& url);
    Q_INVOKABLE void connectConfigFile(const QString& configPath, const QString& killSwitchIp = {});
    Q_INVOKABLE void disconnectCore();
    Q_INVOKABLE void pingAll(const QString& host, int port);
    Q_INVOKABLE void updateCoreBinary(const QString& coreName,
                                      const QString& url,
                                      const QString& expectedSha256);
    Q_INVOKABLE void updateGeoAsset(const QString& fileName,
                                    const QString& url,
                                    const QString& expectedSha256);

signals:
    void connectedChanged();
    void statusTextChanged();
    void runModeChanged();
    void localDnsChanged();
    void filterTextChanged();
    void logsTextChanged();

private:
    up::core::RunMode parseRunMode() const;
    up::core::CoreKind activeCoreKind() const;
    void appendLog(const QString& line);
    void setStatus(const QString& text);

    up::core::CoreManager m_coreManager;
    up::subscriptions::GeoUpdater m_geoUpdater;
    up::network::PingService m_pingService;
    up::network::KillSwitchController m_killSwitch;
    up::ui::ServerListModel m_serversModel;
    QNetworkAccessManager m_network;
    std::unique_ptr<up::security::SecretStore> m_secretStore;

    QString m_runMode = QStringLiteral("Sing-box");
    bool m_localDns = true;
    QString m_filterText;
    QString m_statusText = QStringLiteral("Отключено");
    QStringList m_logs;
};

}
