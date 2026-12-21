#pragma once

#include <QObject>
#include <QString>
#include <QVector>

namespace up::network {

struct PingTarget {
    QString id;
    QString host;
    quint16 port = 0;
};

class PingService : public QObject {
    Q_OBJECT

public:
    explicit PingService(QObject* parent = nullptr);

    void probeAll(const QVector<PingTarget>& targets, int timeoutMs = 2500);

signals:
    void resultReady(const QString& id, int latencyMs, bool ok);
    void finished();
};

}