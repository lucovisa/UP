#pragma once
#include "ui/ServerListModel.hpp"
#include <QNetworkAccessManager>
#ifndef Q_OS_ANDROID
#include <QProcess>
#endif
#include <QTimer>
#include <QPointer>
#include <QTcpSocket>
#include <QSortFilterProxyModel>
#include <QVariantMap>

namespace up::app {
class ApplicationController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ isConnected NOTIFY changed)
    Q_PROPERTY(QString state MEMBER state NOTIFY changed)
    Q_PROPERTY(QString updateState MEMBER updateState NOTIFY changed)
    Q_PROPERTY(QString appUpdateState MEMBER appUpdateState NOTIFY appUpdateChanged)
    Q_PROPERTY(QString releaseTag MEMBER releaseTag NOTIFY appUpdateChanged)
    Q_PROPERTY(bool ipBusy READ checkingIp NOTIFY ipBusyChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QAbstractItemModel* serversModel READ serversModel CONSTANT)
public:
    explicit ApplicationController(QObject* parent=nullptr);
    ~ApplicationController() override;
    bool isConnected() const { return state=="online"; }
    bool checkingIp() const { return ipRunning; }
    Q_INVOKABLE bool checkIp(bool throughProxy);
    bool busy() const { return state=="loading" || state=="starting" || state=="stopping"; }
    QAbstractItemModel* serversModel(){ return &filtered; }
    Q_INVOKABLE void search(const QString& text){ filtered.setFilterFixedString(text.trimmed()); }
    Q_INVOKABLE bool available(const QString& mode) const;
    Q_INVOKABLE void downloadHelper(const QString& mode);
    Q_INVOKABLE void sortNames(bool enabled){ filtered.sort(enabled?0:-1); }
    Q_INVOKABLE void fetchSubscription(const QString& url);
    Q_INVOKABLE void startServer(int row,int port,const QString& mode,const QVariantMap& options);
    Q_INVOKABLE void disconnectCore();
    Q_INVOKABLE void checkCore(bool install);
    Q_INVOKABLE void checkApp(bool install,bool automatic);
    Q_INVOKABLE void forget();
    Q_INVOKABLE QVariantList tunnelCounters() const;
    Q_INVOKABLE void readVersions();
    Q_INVOKABLE void probe(int row,int seconds);

signals:
    void ipBusyChanged();
    void ipChecked(bool throughProxy,const QString& address);
    void versionRead(const QString& name,const QString& value);
    void measured(int row,int latency);
    void changed();
    void appUpdateChanged();
    void loaded();
private:
    void parseSubscription(const QByteArray& payload);
    void status(const QString& value){ state=value; emit changed(); }
    QString state="idle",updateState,appUpdateState,releaseTag;
    up::ui::ServerListModel model;
    QSortFilterProxyModel filtered;
    QPointer<QTcpSocket> pendingProbe;
#ifndef Q_OS_ANDROID
    QNetworkAccessManager network;
    QProcess proxy,updater,clientUpdater;
    QTimer clientWatchdog;
    QTimer watchdog;
#endif
    bool ipRunning=false;
    int activePort=0;
    int generation=0;
};
}
