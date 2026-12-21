#include "network/PingService.hpp"

#include <QElapsedTimer>
#include <QTcpSocket>
#include <QTimer>

namespace up::network {

PingService::PingService(QObject* parent)
    : QObject(parent) {}

void PingService::probeAll(const QVector<PingTarget>& targets, int timeoutMs) {
    if (targets.isEmpty()) {
        emit finished();
        return;
    }

    auto remaining = std::make_shared<int>(targets.size());

    for (const PingTarget& target : targets) {
        if (target.host.isEmpty() || target.port == 0) {
            emit resultReady(target.id, -1, false);
            if (--(*remaining) == 0) {
                emit finished();
            }
            continue;
        }

        auto* socket = new QTcpSocket(this);
        auto* timer = new QTimer(this);
        auto* clock = new QElapsedTimer();
        auto finishedOne = std::make_shared<bool>(false);

        timer->setSingleShot(true);
        timer->setInterval(timeoutMs);

        // Завершаем замер ровно один раз чтобы не сбить счётчик пакета
        auto complete = [this, socket, timer, clock, remaining, finishedOne, id = target.id](
                            bool ok) {
            if (*finishedOne) {
                return;
            }
            *finishedOne = true;
            timer->stop();

            const int elapsed = ok ? static_cast<int>(clock->elapsed()) : -1;
            emit resultReady(id, elapsed, ok);

            socket->abort();
            socket->deleteLater();
            timer->deleteLater();
            delete clock;

            if (--(*remaining) == 0) {
                emit finished();
            }
        };

        connect(socket, &QTcpSocket::connected, this, [complete]() { complete(true); });
        connect(socket,
                &QTcpSocket::errorOccurred,
                this,
                [complete](QAbstractSocket::SocketError) { complete(false); });
        connect(timer, &QTimer::timeout, this, [complete]() { complete(false); });

        clock->start();
        timer->start();
        socket->connectToHost(target.host, target.port);
    }
}

}