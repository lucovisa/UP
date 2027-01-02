#pragma once
#include "ui/ServerListModel.hpp"
#include <QNetworkAccessManager>
#ifndef Q_OS_ANDROID
#include <QProcess>
#endif
#include <QTimer>
#include <QElapsedTimer>
#include <QUrl>
#include <QPointer>
#include <QTcpSocket>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QVariantMap>

namespace up::app {
class ServerFilter final : public QSortFilterProxyModel {
    bool lessThan(const QModelIndex& a,const QModelIndex& b) const override {
        const auto key=ui::ServerListModel::GroupRole;
        return a.data(key)==b.data(key)?QSortFilterProxyModel::lessThan(a,b):a.row()<b.row();
    }
};

class ApplicationController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString probingGroup READ probingGroup NOTIFY probeProgress)
    Q_PROPERTY(int probeCount READ probeCount NOTIFY probeProgress)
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
    bool busy() const { return state=="tunSetup" || state=="loading" || state=="starting" || state=="stopping"; }
    QAbstractItemModel* serversModel(){ return &filtered; }
    Q_INVOKABLE void search(const QString& text){ filtered.setFilterFixedString(text.trimmed()); }
    Q_INVOKABLE bool available(const QString& mode) const;
    Q_INVOKABLE void downloadHelper(const QString& mode);
    Q_INVOKABLE void sortNames(bool enabled){ filtered.sort(enabled?0:-1); }
    Q_INVOKABLE QVariantMap firstProfile() const {
        if(suggested<0 || suggested>=model.rowCount())return {};
        const auto first=model.index(suggested,0);
        return {{"row",suggested},{"title",first.data(up::ui::ServerListModel::TitleRole)},
                {"protocol",first.data(up::ui::ServerListModel::TransportHintRole)}};
    }
    Q_INVOKABLE bool desktopLogo(bool enabled);
    Q_INVOKABLE QString pasteProfile() const;
    Q_INVOKABLE QString readProfiles(const QUrl& file) const;
    Q_INVOKABLE QString readQr(const QUrl& file) const;
    Q_INVOKABLE QString subscriptionHost(const QString& text) const;
    Q_INVOKABLE QString serverLink(const QVariantMap& fields) const;
    Q_INVOKABLE void importProfiles(const QString& text,bool jsonOnly);
    Q_INVOKABLE void exportProfile(int row,int port,bool protectedPort=false);
    Q_INVOKABLE QString sessionPassword() const { return localPassword; }
    Q_INVOKABLE QString subscriptionUrl(const QString& text) const;
    Q_INVOKABLE void fetchGroup(const QString& url,const QString& group,int previousRow=-1);
    Q_INVOKABLE bool removeGroup(const QString& key);
    Q_INVOKABLE bool removeNode(int row);
    Q_INVOKABLE QVariantMap groupInfo(const QString& id) const;
    Q_INVOKABLE int nodeCount() const {return model.rowCount();}
    Q_INVOKABLE int firstTcp(const QString& id) const;
    Q_INVOKABLE bool tunReady() const;
    Q_INVOKABLE void setupTun();
    Q_INVOKABLE void fetchSubscription(const QString& url);
    Q_INVOKABLE void startServer(int row,int port,const QString& mode,const QVariantMap& options);
    Q_INVOKABLE void disconnectCore();
    Q_INVOKABLE void checkCore(bool install);
    Q_INVOKABLE void checkApp(bool install,bool automatic);
    Q_INVOKABLE void forget();
    Q_INVOKABLE QVariantList tunnelCounters() const;
    Q_INVOKABLE void readVersions();
    QString probingGroup() const { return probeGroupId; }
    int probeCount() const { return probeComplete; }
    Q_INVOKABLE void probeGroup(const QString& group,int seconds);
    Q_INVOKABLE void probe(int row,int seconds);

signals:
    void exported(const QString& name);
    void ipBusyChanged();
    void ipChecked(bool throughProxy,const QString& address);
    void versionRead(const QString& name,const QString& value);
    void probeProgress();
    void measured(int row,int latency);
    void changed();
    void appUpdateChanged();
    void loaded();
private:
    void decodeInput(const QByteArray& data);
    void parseSubscription(const QByteArray& payload);
    void status(const QString& value){ state=value; emit changed(); }
    QString state="idle",updateState,appUpdateState,releaseTag;
    up::ui::ServerListModel model;
    ServerFilter filtered;
    QSet<QAbstractSocket*> probes;
    QSet<int> probing;
    QList<int> queue;
    QString probeGroupId;
    int probeTimeout=4000;
    int probeTotal=0;
    int probeComplete=0;
    quint64 probeEpoch=0;
    void pumpProbes();
    void beginProbe(int row);
#ifndef Q_OS_ANDROID
    QNetworkAccessManager network;
    QProcess proxy,updater,clientUpdater;
    QTimer clientWatchdog;
    QTimer watchdog;
#endif
    QString localPassword;
    bool protectedSession=false;
    bool ipRunning=false;
    bool localImport=false;
    int suggested=-1;
    struct Group {
        QString id;
        subscriptions::SubscriptionDocument doc;
        QVariantMap info;
    };
    void rebuild();
    void cancelProbe();
    QString pendingGroup;
    QVariantMap pendingInfo;
    QList<Group> feeds;
    subscriptions::SubscriptionDocument local;
    int retainRow=-1;
    int onlineProbe=-1;
    QElapsedTimer onlineClock;
    int activePort=0;
};
}
