#include "core/CoreManager.hpp"

#include "core/Sha256Verifier.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace up::core {

namespace {

// Имена внешних ядер фиксированы как точки входа без привязки к протоколам
QString binaryNameFor(CoreKind core) {
    return core == CoreKind::Xray ? QStringLiteral("xray") : QStringLiteral("sing-box");
}

}

CoreManager::CoreManager(QObject* parent)
    : QObject(parent) {
    m_coreProcess.setProcessChannelMode(QProcess::MergedChannels);
    m_tun2proxyProcess.setProcessChannelMode(QProcess::MergedChannels);

    connect(&m_coreProcess, &QProcess::readyRead, this, &CoreManager::onProcessReadyRead);
    connect(&m_tun2proxyProcess, &QProcess::readyRead, this, &CoreManager::onProcessReadyRead);
    connect(&m_coreProcess,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this,
            &CoreManager::onProcessFinished);
}

CoreManager::~CoreManager() {
    stop();
}

QString CoreManager::coresDirectory() const {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath(QStringLiteral("cores"));
}

QString CoreManager::binaryPath(CoreKind core) const {
    return QDir(coresDirectory()).filePath(binaryNameFor(core));
}

bool CoreManager::isBinaryInstalled(CoreKind core) const {
    const QFileInfo info(binaryPath(core));
    return info.exists() && info.isFile() && info.isExecutable();
}

bool CoreManager::launchMainProcess(CoreKind core, const QString& configPath, QString* errorOut) {
    const QString bin = binaryPath(core);
    if (!isBinaryInstalled(core)) {
        if (errorOut) *errorOut = QStringLiteral("Внешнее ядро не установлено");
        return false;
    }

    QString error;
    if (!ConfigValidator::validateConfigFile(core, bin, configPath, &error)) {
        if (errorOut) *errorOut = error;
        return false;
    }

    QStringList args;
    if (core == CoreKind::Xray) {
        args << QStringLiteral("run") << QStringLiteral("-c") << configPath;
    } else {
        args << QStringLiteral("run") << QStringLiteral("-c") << configPath;
    }

    m_coreProcess.setProgram(bin);
    m_coreProcess.setArguments(args);
    m_coreProcess.start();

    if (!m_coreProcess.waitForStarted(4000)) {
        if (errorOut) *errorOut = QStringLiteral("Не удалось запустить ядро");
        return false;
    }
    return true;
}

bool CoreManager::launchTun2Proxy(const QString& configPath, QString* errorOut) {
    const QString bin = QDir(coresDirectory()).filePath(QStringLiteral("tun2proxy"));
    if (!QFileInfo::exists(bin)) {
        if (errorOut) *errorOut = QStringLiteral("Бинарник tun2proxy не найден");
        return false;
    }

    // Конфиг передаётся целиком извне чтобы не зашивать параметры туннеля в код
    m_tun2proxyProcess.setProgram(bin);
    m_tun2proxyProcess.setArguments({QStringLiteral("--config"), configPath});
    m_tun2proxyProcess.start();

    if (!m_tun2proxyProcess.waitForStarted(4000)) {
        if (errorOut) *errorOut = QStringLiteral("Не удалось запустить tun2proxy");
        return false;
    }
    return true;
}

bool CoreManager::startWithConfig(CoreKind core,
                                  RunMode mode,
                                  const QString& configPath,
                                  const QString& tun2proxyConfigPath) {
    if (isRunning()) {
        stop();
    }

    m_stopping = false;
    QString error;

    if (!launchMainProcess(core, configPath, &error)) {
        emit errorOccurred(error);
        return false;
    }

    if (mode == RunMode::Tun2Proxy && !tun2proxyConfigPath.isEmpty()) {
        if (!launchTun2Proxy(tun2proxyConfigPath, &error)) {
            stop();
            emit errorOccurred(error);
            return false;
        }
    }

    emit runningChanged(true);
    return true;
}

void CoreManager::stop() {
    m_stopping = true;

    if (m_tun2proxyProcess.state() != QProcess::NotRunning) {
        m_tun2proxyProcess.terminate();
        if (!m_tun2proxyProcess.waitForFinished(2000)) {
            m_tun2proxyProcess.kill();
            m_tun2proxyProcess.waitForFinished(1000);
        }
    }

    if (m_coreProcess.state() != QProcess::NotRunning) {
        m_coreProcess.terminate();
        if (!m_coreProcess.waitForFinished(3000)) {
            m_coreProcess.kill();
            m_coreProcess.waitForFinished(1000);
        }
    }

    m_stopping = false;
    emit runningChanged(false);
}

bool CoreManager::isRunning() const {
    return m_coreProcess.state() != QProcess::NotRunning;
}

bool CoreManager::installVerifiedBinary(CoreKind core,
                                        const QString& stagedBinaryPath,
                                        const QString& expectedSha256,
                                        QString* errorOut) {
    if (!Sha256Verifier::verifyFile(stagedBinaryPath, expectedSha256, errorOut)) {
        return false;
    }

    QDir dir(coresDirectory());
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) *errorOut = QStringLiteral("Не удалось создать каталог ядер");
        return false;
    }

    QFile src(stagedBinaryPath);
    if (!src.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = src.errorString();
        return false;
    }

    const QString destPath = binaryPath(core);
    QSaveFile dest(destPath);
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

    QFile::setPermissions(destPath,
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
                              QFileDevice::ReadGroup | QFileDevice::ExeGroup |
                              QFileDevice::ReadOther | QFileDevice::ExeOther);
    return true;
}

void CoreManager::downloadBinaryFromGitHub(CoreKind core,
                                           const QString& downloadUrl,
                                           const QString& expectedSha256) {
#if defined(UP_PLATFORM_ANDROID)
    Q_UNUSED(expectedSha256)
    emit downloadFinished(core, false, QStringLiteral("На Android ядра обновляются через плагин"));
    return;
#endif

    QNetworkRequest req{QUrl(downloadUrl)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply* reply = m_network.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, core, expectedSha256]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit downloadFinished(core, false, reply->errorString());
            return;
        }

        QTemporaryFile tempFile;
        tempFile.setAutoRemove(true);
        if (!tempFile.open()) {
            emit downloadFinished(core, false, tempFile.errorString());
            return;
        }

        const QByteArray data = reply->readAll();
        if (tempFile.write(data) != data.size() || !tempFile.flush()) {
            emit downloadFinished(core, false, tempFile.errorString());
            return;
        }

        const QString tempPath = tempFile.fileName();
        tempFile.close();

        QString error;
        if (!installVerifiedBinary(core, tempPath, expectedSha256, &error)) {
            emit downloadFinished(core, false, error);
            return;
        }

        emit downloadFinished(core, true, QStringLiteral("Ядро обновлено"));
    });
}

void CoreManager::onProcessReadyRead() {
    auto* proc = qobject_cast<QProcess*>(sender());
    if (!proc) {
        return;
    }

    while (proc->canReadLine()) {
        const QString line = QString::fromUtf8(proc->readLine()).trimmed();
        if (!line.isEmpty()) {
            emit logLine(line);
        }
    }
}

void CoreManager::onProcessFinished(int exitCode, QProcess::ExitStatus status) {
    Q_UNUSED(exitCode)
    Q_UNUSED(status)

    if (m_tun2proxyProcess.state() != QProcess::NotRunning) {
        m_tun2proxyProcess.kill();
        m_tun2proxyProcess.waitForFinished(1000);
    }

    emit runningChanged(false);
    if (!m_stopping) {
        emit errorOccurred(QStringLiteral("Процесс ядра завершился неожиданно"));
    }
}

}