#include "ApplicationController.hpp"
#include "ModeTypes.hpp"
#ifdef Q_OS_ANDROID
#include "AndroidProxy.hpp"
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
extern "C" int UPFetch(const char*,char*,int);
#endif
#include "subscriptions/SubscriptionParser.hpp"
#include <QCoreApplication>
#ifndef Q_OS_ANDROID
#include <QProcessEnvironment>
#endif
#include <QDir>
#include <QFileInfo>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>
#include <QRegularExpression>
#include <QFile>

namespace up::app {
#ifndef Q_OS_ANDROID
static QString dataDir(){ return QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(".."); }
static void prepare(QProcess& p){
    auto env=QProcessEnvironment::systemEnvironment();
    env.remove("LD_LIBRARY_PATH");
    env.remove("UP_BUILD_TOKEN");
    p.setProcessEnvironment(env);
    p.setWorkingDirectory(dataDir());
    p.setStandardErrorFile(QProcess::nullDevice());
    p.setProgram("/usr/bin/python3");
}

#endif
ApplicationController::ApplicationController(QObject* parent):QObject(parent){
    filtered.setSourceModel(&model);
    filtered.setFilterRole(up::ui::ServerListModel::TitleRole);
    filtered.setFilterCaseSensitivity(Qt::CaseInsensitive);
    filtered.setSortRole(up::ui::ServerListModel::TitleRole);
    filtered.setSortCaseSensitivity(Qt::CaseInsensitive);
#ifndef Q_OS_ANDROID
    prepare(proxy);
    prepare(updater);
    watchdog.setSingleShot(true);
    connect(&watchdog,&QTimer::timeout,this,[this]{ updater.kill(); });
    connect(&proxy,&QProcess::readyReadStandardOutput,this,[this]{
        if(proxy.readAllStandardOutput().trimmed()=="ready" && state=="starting") status("online");
    });
    connect(&proxy,&QProcess::finished,this,[this](int code,QProcess::ExitStatus){
        status(state=="stopping" ? "idle" : code==5 ? "tunError" : code==6 ? "missing" : code==3 ? "unsupported" : "failed");
    });
    connect(&proxy,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart) status("failed");
    });
    connect(&updater,&QProcess::finished,this,[this](int code,QProcess::ExitStatus result){
        watchdog.stop();
        updateState=code==0 && result==QProcess::NormalExit ?
            QString::fromUtf8(updater.readAllStandardOutput()).trimmed() : QStringLiteral("updateError");
        emit changed();
    });
    connect(&updater,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart){ watchdog.stop(); updateState="updateError"; emit changed(); }
    });
#endif
}
ApplicationController::~ApplicationController(){
#ifdef Q_OS_ANDROID
    UPStop();
#else
    if(proxy.state()!=QProcess::NotRunning){
        proxy.closeWriteChannel();
        proxy.waitForFinished(4000);
    }
    if(updater.state()!=QProcess::NotRunning){updater.kill();updater.waitForFinished();}
#endif
}
void ApplicationController::checkCore(bool install){
#ifndef Q_OS_ANDROID
    if(updater.state()!=QProcess::NotRunning) return;
    updateState="checking";
    emit changed();
    watchdog.start(120000);
    updater.setArguments({"-I","-B","engine.py",install?"install":"check"});
    updater.start();
#endif
}
bool ApplicationController::available(const QString& mode) const {
    const auto selected=parseMode(mode);
    if(selected==Mode::Proxy) return true;
#ifndef Q_OS_ANDROID
    if(selected==Mode::XrayTun) return true;
    const auto path=helperPath(selected);
    if(path.isEmpty()) return false;
    QFileInfo file(QDir(dataDir()).filePath(path));
    return file.isFile() && !file.isSymLink() && file.isExecutable();
#else
    return false;
#endif
}
void ApplicationController::downloadHelper(const QString& mode){
#ifndef Q_OS_ANDROID
    if(busy()||isConnected()||updater.state()!=QProcess::NotRunning) return;
    if(helperPath(parseMode(mode)).isEmpty()) return;
    updateState="downloading";
    emit changed();
    watchdog.start(120000);
    updater.setArguments({"-I","-B","engine.py",mode});
    updater.start();
#endif
}
void ApplicationController::forget(){
    if(busy()||isConnected()) return;
    ++generation;
    model.setFromSubscription({});
    status("idle");
}
void ApplicationController::fetchSubscription(const QString& url){
    if(busy()||isConnected()) return;
    QUrl u(url.trimmed(),QUrl::StrictMode);
    if(!u.isValid()||u.scheme()!="https"||u.host().isEmpty()||!u.userInfo().isEmpty()) return status("badUrl");
    status("loading");
#ifdef Q_OS_ANDROID
    auto *watcher=new QFutureWatcher<QByteArray>(this);
    connect(watcher,&QFutureWatcher<QByteArray>::finished,this,[this,watcher]{
        watcher->deleteLater();
        auto data=watcher->result();
        if(data.isEmpty()) return status("networkError");
        parseSubscription(data);
    });
    watcher->setFuture(QtConcurrent::run([address=u.toEncoded()]{
        QByteArray data(4194304,Qt::Uninitialized);
        data.resize(UPFetch(address.constData(),data.data(),4194304));
        return data;
    }));
#else
    QNetworkRequest req(u);
    req.setTransferTimeout(15000);
    req.setMaximumRedirectsAllowed(4);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::SameOriginRedirectPolicy);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
    auto *reply=network.get(req);
    QTimer::singleShot(30000,reply,[reply]{ if(reply->isRunning()) reply->abort(); });
    static constexpr int limit=4*1024*1024;
    reply->setReadBufferSize(limit+1);
    connect(reply,&QNetworkReply::readyRead,reply,[reply]{ if(reply->bytesAvailable()>limit) reply->abort(); });
    connect(reply,&QNetworkReply::finished,this,[this,reply]{
        reply->deleteLater();
        if(reply->error()!=QNetworkReply::NoError || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200 || reply->bytesAvailable()>limit) return status("networkError");
        parseSubscription(reply->readAll());
    });
#endif
}
void ApplicationController::parseSubscription(const QByteArray& payload){
        subscriptions::SubscriptionDocument doc;
        if(!subscriptions::SubscriptionParser::parse(payload,&doc,nullptr)) return status("empty");
        subscriptions::SubscriptionDocument valid;
        for(auto route:doc.routes){
            auto raw=route.rawUriOrJson;
            if(raw.size()>16384) continue;
            auto scheme=raw.section("://",0,0).toLower();
            if(scheme!="vmess" && scheme!="trojan" && scheme!="vless") continue;
            QUrl link(raw);
            const QUrlQuery query(link);
            QString net=query.queryItemValue("type"),tls=query.queryItemValue("security");
            if(scheme=="trojan" && tls.isEmpty()) tls="tls";
            if(scheme=="vmess"){
                auto obj=QJsonDocument::fromJson(QByteArray::fromBase64(raw.mid(8).section('#',0,0).toUtf8(),QByteArray::Base64UrlEncoding)).object();
                if(obj.isEmpty()) obj=QJsonDocument::fromJson(QByteArray::fromBase64(raw.mid(8).toUtf8())).object();
                if(obj.value("add").toString().isEmpty()) continue;
                route.title=obj.value("ps").toString();
                net=obj.value("net").toString();
                tls=obj.value("tls").toString();
            } else if(!link.isValid() || link.host().isEmpty() || link.port()<1 || link.userName().isEmpty()) continue;
            if(route.title.isEmpty()) route.title=scheme.toUpper()+" "+QString::number(valid.routes.size()+1);
            route.title=QUrl::fromPercentEncoding(route.title.left(256).toUtf8()).simplified();
            if(net.isEmpty()) net="tcp";
            if(!QStringList{"tcp","raw","ws","grpc"}.contains(net) || (tls!="tls" && tls!="reality")) continue;
            route.transportHint=(scheme+" / "+net+" / "+tls).toUpper();
            route.id=QString::number(valid.routes.size()+1);
            valid.routes.append(route);
            if(valid.routes.size()==3000) break;
        }
        if(valid.routes.isEmpty()) return status("empty");
        ++generation;
        model.setFromSubscription(valid);
        status("idle");
        emit loaded();
}
void ApplicationController::probe(int row,int seconds){
    if(pendingProbe) {
        pendingProbe->setProperty("done",true);
        pendingProbe->abort();
        pendingProbe->deleteLater();
        pendingProbe=nullptr;
    }
    auto raw=model.rawAt(row);
    QUrl url(raw);
    QString host=url.host();
    int port=url.port();
    if(url.scheme()=="vmess"){
        auto b=raw.mid(8).section('#',0,0).toUtf8().replace('-','+').replace('_','/');
        auto obj=QJsonDocument::fromJson(QByteArray::fromBase64(b)).object();
        host=obj.value("add").toString();
        port=obj.value("port").toVariant().toInt();
    }
    if(host.isEmpty()||port<1||port>65535){emit measured(row,-2);return;}
    auto *socket=new QTcpSocket(this);
    pendingProbe=socket;
    QElapsedTimer clock;
    clock.start();
    auto done=[this,socket,clock,row,epoch=generation](bool ok){
        if(socket!=pendingProbe.data() || socket->property("done").toBool()) return;
        socket->setProperty("done",true);
        pendingProbe=nullptr;
        if(epoch==generation){
            const int ms=ok?int(clock.elapsed()):-2;
            model.updateLatency(QString::number(row+1),ms);
            emit measured(row,ms);
        }
        socket->abort();
        socket->deleteLater();
    };
    connect(socket,&QTcpSocket::connected,socket,[done]{done(true);});
    connect(socket,&QTcpSocket::errorOccurred,socket,[done]{done(false);});
    QTimer::singleShot(qBound(1,seconds,15)*1000,socket,[done]{done(false);});
    socket->connectToHost(host,quint16(port));
}
void ApplicationController::startServer(int row,int port,const QString& mode,const QVariantMap& options){
    if(busy()||isConnected()) return;
    if(!available(mode)) return status("missing");
#ifdef Q_OS_ANDROID
    auto config=androidConfig(model.rawAt(row),port);
    if(config.isEmpty()) return status("unsupported");
    status("starting");
    status(UPStart(config.constData()) ? "online" : "failed");
#else
    if(proxy.state()!=QProcess::NotRunning) return;
    auto raw=model.rawAt(row);
    if(raw.isEmpty()||port<1024||port>65535) return status("failed");
    status("starting");
    proxy.setArguments({"-I","-B","engine.py","serve"});
    proxy.start();
    auto request=QJsonObject::fromVariantMap(options);
    request.insert("uri",raw);
    request.insert("port",port);
    request.insert("mode",mode);
    proxy.write(QJsonDocument(request).toJson(QJsonDocument::Compact)+'\n');
#endif
}
QVariantList ApplicationController::tunnelCounters() const {
    QVariantList result;
#ifndef Q_OS_ANDROID
    for(const auto& direction:{"rx_bytes","tx_bytes"}){
        QFile file(QStringLiteral("/sys/class/net/up0/statistics/")+direction);
        if(!file.open(QIODevice::ReadOnly)) return {};
        bool valid=false;
        auto value=file.readAll().trimmed().toULongLong(&valid);
        if(!valid) return {};
        result.append(QVariant::fromValue(value));
    }
#endif
    return result;
}
void ApplicationController::readVersions(){
#ifndef Q_OS_ANDROID
    for(const QString name:QStringList{"xray","sing-box","tun2proxy-bin"}){
        const auto path=QDir(dataDir()).filePath("bin/"+name);
        const QFileInfo file(path);
        if(file.isSymLink() || !file.isFile() || !file.isExecutable()) continue;
        auto *proc=new QProcess(this);
        prepare(*proc);
        proc->setProgram(path);
        proc->setArguments({name=="tun2proxy-bin"?"--version":"version"});
        connect(proc,&QProcess::finished,this,[this,proc,name]{
            const auto output=QString::fromUtf8(proc->readAllStandardOutput().left(256));
            const auto match=QRegularExpression(QStringLiteral("[0-9]+[.][0-9]+[.][0-9]+")).match(output);
            if(match.hasMatch()) emit versionRead(name,match.captured());
            proc->deleteLater();
        });
        connect(proc,&QProcess::errorOccurred,proc,[proc](QProcess::ProcessError e){
            if(e==QProcess::FailedToStart) proc->deleteLater();
        });
        QTimer::singleShot(3000,proc,&QProcess::kill);
        proc->start();
    }
#endif
}
void ApplicationController::disconnectCore(){
    if(!isConnected()) return;
    status("stopping");
#ifdef Q_OS_ANDROID
    UPStop();
    status("idle");
#else
    proxy.closeWriteChannel();
#endif
}
}
