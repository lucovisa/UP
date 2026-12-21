#pragma once

#include <QObject>
#include <QString>

namespace up::network {

class KillSwitchController : public QObject {
    Q_OBJECT

public:
    explicit KillSwitchController(QObject* parent = nullptr);
    ~KillSwitchController() override;

    bool enable(const QString& interfaceName, const QString& allowedEndpointIp, QString* errorOut = nullptr);
    bool disable(QString* errorOut = nullptr);
    bool isActive() const;

signals:
    void stateChanged(bool active);
    void errorOccurred(const QString& message);

private:
    bool runNftScript(const QString& script, QString* errorOut);

    bool m_active = false;
};

}