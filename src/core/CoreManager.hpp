#pragma once

#include "core/ConfigValidator.hpp"

#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QString>

namespace up::core {

enum class RunMode {
    Proxy,
    Tun,
    XrayTun,
    SingBox,
    Tun2Proxy
};

class CoreManager : public QObject {
    Q_OBJECT

public:
    explicit CoreManager(QObject* parent = nullptr);
    ~CoreManager() override;

    QString coresDirectory() const;
    QString binaryPath(CoreKind core) const;
    bool isBinaryInstalled(CoreKind core) const;

    bool startWithConfig(CoreKind core,
                         RunMode mode,
                         const QString& configPath,
                         const QString& tun2proxyConfigPath = {});
    void stop();
    bool isRunning() const;

    void downloadBinaryFromGitHub(CoreKind core,
                                  const QString& downloadUrl,
                                  const QString& expectedSha256);

signals:
    void runningChanged(bool running);
    void logLine(const QString& line);
    void downloadFinished(CoreKind core, bool ok, const QString& message);
    void errorOccurred(const QString& message);

private slots:
    void onProcessReadyRead();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);

private:
    bool launchMainProcess(CoreKind core, const QString& configPath, QString* errorOut);
    bool launchTun2Proxy(const QString& configPath, QString* errorOut);
    bool installVerifiedBinary(CoreKind core,
                               const QString& stagedArchiveOrBinaryPath,
                               const QString& expectedSha256,
                               QString* errorOut);

    QNetworkAccessManager m_network;
    QProcess m_coreProcess;
    QProcess m_tun2proxyProcess;
    bool m_stopping = false;
};

}