#pragma once
#include "ui/ServerListModel.hpp"
#include <QNetworkAccessManager>
#ifndef Q_OS_ANDROID
#include <QProcess>
#endif
#include <QTimer>

namespace up::app {
class ApplicationController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ isConnected NOTIFY changed)
    Q_PROPERTY(QString state MEMBER state NOTIFY changed)
    Q_PROPERTY(QString updateState MEMBER updateState NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(up::ui::ServerListModel* serversModel READ serversModel CONSTANT)
public:
    explicit ApplicationController(QObject* parent=nullptr);
    ~ApplicationController() override;
    bool isConnected() const { return state=="online"; }
    bool busy() const { return state=="loading" || state=="starting" || state=="stopping"; }
    up::ui::ServerListModel* serversModel(){ return &model; }
    Q_INVOKABLE void fetchSubscription(const QString& url);
    Q_INVOKABLE void startServer(int row,int port);
    Q_INVOKABLE void disconnectCore();
    Q_INVOKABLE void checkCore(bool install);
    Q_INVOKABLE void forget();
    Q_INVOKABLE void probe(int row);
signals:
    void changed();
    void loaded();
private:
    void parseSubscription(const QByteArray& payload);
    void status(const QString& value){ state=value; emit changed(); }
    QString state="idle",updateState;
    up::ui::ServerListModel model;
#ifndef Q_OS_ANDROID
    QNetworkAccessManager network;
    QProcess proxy,updater;
    QTimer watchdog;
#endif
    int generation=0;
};
}
