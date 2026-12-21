#include "app/ApplicationController.hpp"

#include "subscriptions/SubscriptionParser.hpp"

#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace up::app {

ApplicationController::ApplicationController(QObject* parent)
    : QObject(parent),
      m_secretStore(up::security::SecretStore::create()) {
    connect(&m_coreManager, &up::core::CoreManager::runningChanged, this, [this](bool running) {
        if (!running) {
            m_killSwitch.disable();
        }
        setStatus(running ? QStringLiteral("Подключено") : QStringLiteral("Отключено"));
        emit connectedChanged();
    });

    connect(&m_coreManager, &up::core::CoreManager::logLine, this, [this](const QString& line) {
        appendLog(line);
    });

    connect(&m_coreManager, &up::core::CoreManager::errorOccurred, this, [this](const QString& msg) {
        appendLog(msg);
        setStatus(QStringLiteral("Ошибка"));
    });

    connect(&m_geoUpdater,
            &up::subscriptions::GeoUpdater::assetUpdated,
            this,
            [this](const QString& name, bool ok, const QString& msg) {
                appendLog(name + QStringLiteral(" ") + msg);
                if (!ok) {
                    setStatus(QStringLiteral("Ошибка обновления базы"));
                }
            });

    connect(&m_pingService,
            &up::network::PingService::resultReady,
            this,
            [this](const QString& id, int latencyMs, bool ok) {
                m_serversModel.updateLatency(id, ok ? latencyMs : -1);
            });
}

bool ApplicationController::isConnected() const {
    return m_coreManager.isRunning();
}

QString ApplicationController::statusText() const {
    return m_statusText;
}

QString ApplicationController::runMode() const {
    return m_runMode;
}

void ApplicationController::setRunMode(const QString& mode) {
    if (m_runMode == mode) {
        return;
    }
    m_runMode = mode;
    emit runModeChanged();
}

bool ApplicationController::localDns() const {
    return m_localDns;
}

void ApplicationController::setLocalDns(bool enabled) {
    if (m_localDns == enabled) {
        return;
    }
    m_localDns = enabled;
    emit localDnsChanged();
}

QString ApplicationController::filterText() const {
    return m_filterText;
}

void ApplicationController::setFilterText(const QString& text) {
    if (m_filterText == text) {
        return;
    }
    m_filterText = text;
    emit filterTextChanged();
}

QString ApplicationController::logsText() const {
    return m_logs.join(QLatin1Char('\n'));
}

up::ui::ServerListModel* ApplicationController::serversModel() {
    return &m_serversModel;
}

up::core::RunMode ApplicationController::parseRunMode() const {
    if (m_runMode == QStringLiteral("Прокси")) return up::core::RunMode::Proxy;
    if (m_runMode == QStringLiteral("TUN")) return up::core::RunMode::Tun;
    if (m_runMode == QStringLiteral("Xray TUN")) return up::core::RunMode::XrayTun;
    if (m_runMode == QStringLiteral("tun2proxy")) return up::core::RunMode::Tun2Proxy;
    return up::core::RunMode::SingBox;
}

up::core::CoreKind ApplicationController::activeCoreKind() const {
    if (m_runMode == QStringLiteral("Xray TUN")) {
        return up::core::CoreKind::Xray;
    }
    return up::core::CoreKind::SingBox;
}

void ApplicationController::appendLog(const QString& line) {
    if (m_logs.size() >= 1000) {
        m_logs.removeFirst();
    }
    m_logs.append(line);
    emit logsTextChanged();
}

void ApplicationController::setStatus(const QString& text) {
    if (m_statusText == text) {
        return;
    }
    m_statusText = text;
    emit statusTextChanged();
}

void ApplicationController::importSubscriptionPayload(const QString& rawPayload) {
    up::subscriptions::SubscriptionDocument doc;
    QString err;
    if (!up::subscriptions::SubscriptionParser::parse(rawPayload.toUtf8(), &doc, &err)) {
        appendLog(err);
        return;
    }
    m_serversModel.setFromSubscription(doc);
    appendLog(QStringLiteral("Загружено маршрутов ") + QString::number(doc.routes.size()));
}

void ApplicationController::fetchSubscription(const QString& url) {
    QNetworkRequest req{QUrl(url)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply* reply = m_network.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            appendLog(reply->errorString());
            return;
        }
        importSubscriptionPayload(QString::fromUtf8(reply->readAll()));
    });
}

void ApplicationController::connectConfigFile(const QString& configPath,
                                              const QString& killSwitchIp) {
    QString resolvedPath = configPath.trimmed();
    if (resolvedPath.startsWith(QStringLiteral("file://"))) {
        resolvedPath = QUrl(resolvedPath).toLocalFile();
    }

    const QFileInfo configInfo(resolvedPath);
    if (resolvedPath.isEmpty() || !configInfo.exists() || !configInfo.isFile()) {
        appendLog(QStringLiteral("Файл конфигурации не найден"));
        setStatus(QStringLiteral("Конфиг не найден"));
        return;
    }

    const up::core::RunMode mode = parseRunMode();
    if (mode != up::core::RunMode::Proxy) {
        QString ksErr;
        if (!m_killSwitch.enable(QStringLiteral("tun0"), killSwitchIp, &ksErr)) {
            appendLog(ksErr);
            return;
        }
    }

    if (!m_coreManager.startWithConfig(activeCoreKind(), mode, configInfo.absoluteFilePath())) {
        m_killSwitch.disable();
    }
}

void ApplicationController::disconnectCore() {
    m_coreManager.stop();
    m_killSwitch.disable();
}

void ApplicationController::pingAll(const QString& host, int port) {
    QVector<up::network::PingTarget> targets;
    const auto list = m_serversModel.items();
    targets.reserve(list.size());
    for (const auto& item : list) {
        targets.append({item.id, host, static_cast<quint16>(port)});
    }
    m_pingService.probeAll(targets);
}

void ApplicationController::updateCoreBinary(const QString& coreName,
                                             const QString& url,
                                             const QString& expectedSha256) {
    const auto kind = (coreName.toLower() == QStringLiteral("xray"))
                          ? up::core::CoreKind::Xray
                          : up::core::CoreKind::SingBox;
    m_coreManager.downloadBinaryFromGitHub(kind, url, expectedSha256);
}

void ApplicationController::updateGeoAsset(const QString& fileName,
                                           const QString& url,
                                           const QString& expectedSha256) {
    m_geoUpdater.updateAsset(fileName, url, expectedSha256);
}

}
