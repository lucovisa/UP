#include "network/KillSwitchController.hpp"

#include <QProcess>
#include <QTemporaryFile>

namespace up::network {

KillSwitchController::KillSwitchController(QObject* parent)
    : QObject(parent) {}

KillSwitchController::~KillSwitchController() {
    if (m_active) {
        disable();
    }
}

bool KillSwitchController::runNftScript(const QString& script, QString* errorOut) {
#if defined(UP_PLATFORM_ANDROID)
    Q_UNUSED(script)
    if (errorOut) *errorOut = QStringLiteral("На Android блокировка задаётся через VpnService");
    return false;
#else
    QTemporaryFile file;
    file.setAutoRemove(true);
    if (!file.open()) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }

    const QByteArray payload = script.toUtf8();
    if (file.write(payload) != payload.size() || !file.flush()) {
        if (errorOut) *errorOut = file.errorString();
        return false;
    }

    QProcess proc;
    proc.setProgram(QStringLiteral("nft"));
    proc.setArguments({QStringLiteral("-f"), file.fileName()});
    proc.start();

    if (!proc.waitForStarted(3000) || !proc.waitForFinished(5000)) {
        if (errorOut) *errorOut = QStringLiteral("Ошибка выполнения nftables");
        return false;
    }

    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        if (errorOut) *errorOut = QString::fromUtf8(proc.readAllStandardError()).trimmed();
        return false;
    }
    return true;
#endif
}

bool KillSwitchController::enable(const QString& interfaceName,
                                  const QString& allowedEndpointIp,
                                  QString* errorOut) {
#if defined(UP_PLATFORM_ANDROID)
    Q_UNUSED(interfaceName)
    Q_UNUSED(allowedEndpointIp)
    // Блокировка утечек при падении туннеля делегируется системному слою Android
    m_active = true;
    emit stateChanged(true);
    return true;
#else
    const QString iface = interfaceName.isEmpty() ? QStringLiteral("tun0") : interfaceName;
    const QString endpointRule = allowedEndpointIp.isEmpty()
                                       ? QString()
                                       : QStringLiteral("ip daddr %1 accept\n").arg(allowedEndpointIp);

    const QString rules = QStringLiteral(
                              "table inet up_killswitch {\n"
                              "  chain output {\n"
                              "    type filter hook output priority 0; policy drop;\n"
                              "    oifname \"lo\" accept\n"
                              "    oifname \"%1\" accept\n"
                              "    %2"
                              "  }\n"
                              "}\n")
                              .arg(iface, endpointRule);

    QString error;
    if (!runNftScript(rules, &error)) {
        if (errorOut) *errorOut = error;
        emit errorOccurred(error);
        return false;
    }

    m_active = true;
    emit stateChanged(true);
    return true;
#endif
}

bool KillSwitchController::disable(QString* errorOut) {
#if defined(UP_PLATFORM_ANDROID)
    m_active = false;
    emit stateChanged(false);
    return true;
#else
    QString error;
    const bool ok = runNftScript(QStringLiteral("delete table inet up_killswitch\n"), &error);
    m_active = false;
    emit stateChanged(false);
    if (!ok && errorOut) {
        *errorOut = error;
    }
    return ok;
#endif
}

bool KillSwitchController::isActive() const {
    return m_active;
}

}