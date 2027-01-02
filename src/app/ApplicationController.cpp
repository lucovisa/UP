#include "ApplicationController.hpp"
#include "ModeTypes.hpp"
#ifdef Q_OS_ANDROID
#include "AndroidProxy.hpp"
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
extern "C" int UPCheckIP(int,const char*,char*);
extern "C" int UPFetch(const char*,char*,int);
#endif
#include "subscriptions/SubscriptionParser.hpp"
#include "subscriptions/ProfilePolicy.hpp"
#include <QCoreApplication>
#ifndef Q_OS_ANDROID
#include <QProcessEnvironment>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QTcpSocket>
#include <QUrl>
#include <QUrlQuery>
#include <QRegularExpression>
#include <QFile>
#include <QSet>
#include <QVersionNumber>
#include <QJsonArray>
#include <QRandomGenerator>
#include <array>

namespace up::app {
#ifndef Q_OS_ANDROID
static QString runtimeDir(){ return QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(".."); }
static QString dataDir(){ return QDir(runtimeDir()).absoluteFilePath(".."); }
static bool trustedBinary(const QString& path){
    struct stat item{};
    struct stat folder{};
    return ::lstat(QFile::encodeName(QFileInfo(path).absolutePath()).constData(),&folder)==0 &&
           S_ISDIR(folder.st_mode) && folder.st_uid==geteuid() && !(folder.st_mode&S_IWOTH) &&
           ::lstat(QFile::encodeName(path).constData(),&item)==0 && S_ISREG(item.st_mode) &&
           item.st_uid==geteuid() && item.st_nlink==1 && !(item.st_mode&S_IWOTH) &&
           QFileInfo(path).isExecutable();
}

static void prepare(QProcess& p){
    const auto source=QProcessEnvironment::systemEnvironment();
    QProcessEnvironment env;
    env.insert("PATH","/usr/bin:/bin");
    for(const QString key:QStringList{"HOME","TMPDIR","LANG","LC_ALL","XDG_CONFIG_HOME",
            "XDG_DATA_HOME","XDG_STATE_HOME","XDG_CACHE_HOME","SSL_CERT_DIR","SSL_CERT_FILE"}){
        if(source.contains(key)) env.insert(key,source.value(key));
    }
    p.setProcessEnvironment(env);
    p.setWorkingDirectory(runtimeDir());
    p.setStandardErrorFile(QProcess::nullDevice());
    p.setProgram("/usr/bin/python3");
}

#endif
ApplicationController::ApplicationController(QObject* parent):QObject(parent){
    std::array<quint32,4> random{};
    QRandomGenerator::system()->fillRange(random.data(),random.size());
    localPassword=QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(random.data()),sizeof(random)).toHex());
    filtered.setSourceModel(&model);
    filtered.setFilterRole(up::ui::ServerListModel::TitleRole);
    filtered.setFilterCaseSensitivity(Qt::CaseInsensitive);
    filtered.setSortRole(up::ui::ServerListModel::TitleRole);
    filtered.setSortCaseSensitivity(Qt::CaseInsensitive);
#ifndef Q_OS_ANDROID
    prepare(proxy);
    prepare(updater);
    prepare(clientUpdater);
    const auto failed=QDir(dataDir()).filePath("state/up-failed");
    if(QFile::remove(failed)) appUpdateState="appError";
    clientWatchdog.setSingleShot(true);
    connect(&clientWatchdog,&QTimer::timeout,&clientUpdater,&QProcess::kill);
    connect(&clientUpdater,&QProcess::finished,this,[this](int code,QProcess::ExitStatus exit){
        clientWatchdog.stop();
        const auto output=QString::fromUtf8(clientUpdater.readAllStandardOutput()).trimmed();
        const auto key=output.section(' ',0,0);
        const QStringList allowed{"appReady","appCurrent","appAvailable","appManual","appMissing"};
        appUpdateState=(code==0 && exit==QProcess::NormalExit && allowed.contains(key))?key:QStringLiteral("appError");
        releaseTag=appUpdateState=="appError"?QString():output.section(' ',1,1);
        emit appUpdateChanged();
    });
    connect(&clientUpdater,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart){
            clientWatchdog.stop();
            appUpdateState="appError";
            emit appUpdateChanged();
        }
    });
    watchdog.setSingleShot(true);
    connect(&watchdog,&QTimer::timeout,this,[this]{ updater.kill(); });
    connect(&proxy,&QProcess::readyReadStandardOutput,this,[this]{
        while(proxy.canReadLine()){
            if(proxy.readLine().trimmed()=="ready" && state=="starting")status("online");
        }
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
    if(clientUpdater.state()!=QProcess::NotRunning){clientUpdater.kill();clientUpdater.waitForFinished();}
#endif
}
void ApplicationController::checkApp(bool install,bool automatic){
    if(ipRunning || isConnected() || busy() || appUpdateState=="appReady" || appUpdateState=="appChecking" || appUpdateState=="appDownloading")return;
    releaseTag.clear();
#ifdef Q_OS_ANDROID
    Q_UNUSED(install)
    Q_UNUSED(automatic)
    appUpdateState="appChecking";
    emit appUpdateChanged();
    auto *watcher=new QFutureWatcher<QByteArray>(this);
    connect(watcher,&QFutureWatcher<QByteArray>::finished,this,[this,watcher]{
        watcher->deleteLater();
        const auto reply=QJsonDocument::fromJson(watcher->result()).object();
        const auto tag=reply.value("tag_name").toString();
        appUpdateState=reply.value("up_no_release").toBool()?"appMissing":"appError";
        if(!reply.value("draft").toBool(true) && !reply.value("prerelease").toBool(true) &&
           QRegularExpression("^[a-zA-Z0-9][a-zA-Z0-9._+-]{0,127}$").match(tag).hasMatch()){
            const auto local=QCoreApplication::applicationVersion();
            const auto parse=[](QString text){
                if(text.startsWith('v',Qt::CaseInsensitive))text.remove(0,1);
                return QVersionNumber::fromString(text).normalized();
            };
            const QRegularExpression numeric("^[vV]?[0-9]{1,9}([.][0-9]{1,9}){0,3}$");
            const bool ordered=numeric.match(local).hasMatch() && numeric.match(tag).hasMatch();
            releaseTag=tag;
            if(local==tag || (ordered && parse(tag)<=parse(local)))appUpdateState="appCurrent";
            else {
                appUpdateState="appMissing";
                for(const auto& item:reply.value("assets").toArray()){
                    const auto asset=item.toObject();
                    if(asset.value("name").toString()=="UP.apk" && asset.value("state").toString()=="uploaded")
                        appUpdateState="appManual";
                }
            }
        }
        emit appUpdateChanged();
    });
    watcher->setFuture(QtConcurrent::run([]{
        QByteArray data(2097152,Qt::Uninitialized);
        data.resize(UPFetch("https://api.github.com/repos/lucovisa/UP/releases/latest",data.data(),2097152));
        return data;
    }));
#else
    if(clientUpdater.state()!=QProcess::NotRunning)return;
    const auto operation=install?(automatic?"auto":"install"):"check";
    appUpdateState=install?"appDownloading":"appChecking";
    emit appUpdateChanged();
    clientWatchdog.start(240000);
    clientUpdater.setArguments({"-I","-B","app_update.py",operation});
    clientUpdater.start();
#endif
}

void ApplicationController::checkCore(bool install){
#ifndef Q_OS_ANDROID
    if(ipRunning || isConnected() || busy() || updater.state()!=QProcess::NotRunning) return;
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
    return trustedBinary(QDir(dataDir()).filePath(path));
#else
    return false;
#endif
}
void ApplicationController::downloadHelper(const QString& mode){
#ifndef Q_OS_ANDROID
    if(ipRunning||busy()||isConnected()||updater.state()!=QProcess::NotRunning) return;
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
    feed={};
    local={};
    suggested=-1;
    model.setFromSubscription({});
    status("idle");
}
void ApplicationController::fetchSubscription(const QString& url){
    if(busy()||isConnected()||ipRunning) return;
    localImport=false;
    if(subscriptionHost(url).isEmpty())return status("badUrl");
    const auto u=QUrl(url.trimmed(),QUrl::StrictMode).adjusted(QUrl::RemoveFragment);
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
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::AuthenticationReuseAttribute,QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute,false);
    req.setTransferTimeout(15000);
    req.setDecompressedSafetyCheckThreshold(4*1024*1024);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::AlwaysNetwork);
    req.setMaximumRedirectsAllowed(4);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::SameOriginRedirectPolicy);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
    auto *reply=network.get(req);
    QTimer::singleShot(30000,reply,[reply]{ if(reply->isRunning()) reply->abort(); });
    static constexpr int limit=4*1024*1024;
    reply->setReadBufferSize(limit+1);
    connect(reply,&QNetworkReply::metaDataChanged,reply,[reply]{
        if(reply->header(QNetworkRequest::ContentLengthHeader).toLongLong()>limit)reply->abort();
    });
    connect(reply,&QNetworkReply::readyRead,reply,[reply]{ if(reply->bytesAvailable()>limit) reply->abort(); });
    connect(reply,&QNetworkReply::finished,this,[this,reply]{
        reply->deleteLater();
        if(reply->error()!=QNetworkReply::NoError || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200 || reply->bytesAvailable()>limit) return status("networkError");
        auto data=reply->readAll();
        decodeInput(data);
    });
#endif
}
void ApplicationController::importProfiles(const QString& text,bool jsonOnly){
    if(busy()||isConnected()||ipRunning)return;
    localImport=true;
    const auto data=text.trimmed().toUtf8();
    if(data.size()>4194304 || data.isEmpty() || data.contains('\0'))return status("badInput");
    if(jsonOnly && QJsonDocument::fromJson(data).isNull())return status("badJson");
    status("loading");
    decodeInput(data);
}
void ApplicationController::decodeInput(const QByteArray& data){
#ifndef Q_OS_ANDROID
        auto trimmed=data.trimmed();
        if(!trimmed.startsWith('{') && !trimmed.startsWith('[') &&
           (trimmed.startsWith("proxies:") || trimmed.contains("\nproxies:"))){
            auto *worker=new QProcess(this);
            prepare(*worker);
            worker->setArguments({"-I","-B","clash.py"});
            connect(worker,&QProcess::finished,this,[this,worker](int code,QProcess::ExitStatus exit){
                worker->deleteLater();
                auto output=worker->readAllStandardOutput();
                if(code!=0||exit!=QProcess::NormalExit||!output.startsWith('{'))return status("empty");
                parseSubscription(output);
            });
            connect(worker,&QProcess::errorOccurred,this,[this,worker](QProcess::ProcessError e){
                if(e==QProcess::FailedToStart){worker->deleteLater();status("failed");}
            });
            QTimer::singleShot(9000,worker,&QProcess::kill);
            worker->start();
            worker->write(data);
            worker->closeWriteChannel();
            return;
        }
#endif
    parseSubscription(data);
}
void ApplicationController::exportProfile(int row,int port,bool protectedPort){
#ifndef Q_OS_ANDROID
    auto raw=model.rawAt(row);
    if(raw.isEmpty() || busy() || isConnected() || ipRunning || port<1024 || port>65535){emit exported(QString());return;}
    auto *worker=new QProcess(this);
    prepare(*worker);
    worker->setArguments({"-I","-B","engine.py","export"});
    connect(worker,&QProcess::finished,this,[this,worker](int code,QProcess::ExitStatus exit){
        worker->deleteLater();
        const auto name=QString::fromLatin1(worker->readAllStandardOutput()).trimmed();
        const bool ok=code==0 && exit==QProcess::NormalExit &&
            QRegularExpression("^UP-[a-zA-Z0-9_]{8,32}[.]json$").match(name).hasMatch();
        emit exported(ok?name:QString());
    });
    connect(worker,&QProcess::errorOccurred,this,[this,worker](QProcess::ProcessError error){
        if(error==QProcess::FailedToStart){worker->deleteLater();emit exported(QString());}
    });
    QTimer::singleShot(30000,worker,&QProcess::kill);
    worker->start();
    worker->write(QJsonDocument(QJsonObject{{"uri",raw},{"port",port},{"localAuth",protectedPort}}).toJson(QJsonDocument::Compact));
    worker->closeWriteChannel();
#else
    Q_UNUSED(row)
    Q_UNUSED(port)
    Q_UNUSED(protectedPort)
    emit exported(QString());
#endif
}
void ApplicationController::parseSubscription(const QByteArray& payload){
        subscriptions::SubscriptionDocument doc;
        QString issue;
        if(!subscriptions::SubscriptionParser::parse(payload,&doc,&issue))return status(issue.isEmpty()?"empty":issue);
        subscriptions::SubscriptionDocument valid;
        static const QRegularExpression controls(QStringLiteral("[\\p{Cc}]"));
        for(auto route:doc.routes){
            auto raw=route.rawUriOrJson;
            if(raw.size()>16384 || raw.contains(controls))continue;
            auto scheme=raw.section("://",0,0).toLower();
            if(scheme!="ss" && scheme!="vmess" && scheme!="trojan" && scheme!="vless" && scheme!="hy2") continue;
            QUrl link(raw);
            const QUrlQuery query(link);
            QString net=query.queryItemValue("type"),tls=query.queryItemValue("security");
            if(scheme!="vmess"){
                if(link.userName(QUrl::FullyDecoded).contains(controls) || link.password(QUrl::FullyDecoded).contains(controls))continue;
                QSet<QString> keys;
                bool invalid=false;
                const auto params=query.queryItems(QUrl::FullyDecoded);
                if(params.size()>64)continue;
                for(const auto& item:params){
                    const auto key=subscriptions::optionKey(item.first);
                    if(scheme=="hy2" && !QStringList{"sni","insecure","allowInsecure"}.contains(item.first))invalid=true;
                    if(key.contains(controls) || item.second.contains(controls) || keys.contains(key) ||
                       !subscriptions::allowedOption(key,item.second))invalid=true;
                    if(invalid)break;
                    keys.insert(key);
                }
                if(invalid)continue;
            }
            if(scheme=="hy2"){
                if(link.path()!="" && link.path()!="/")continue;
                tls="tls";
                net="hysteria";
            }
            if(scheme=="trojan" && tls.isEmpty()) tls="tls";
            if(scheme=="ss"){
                if(link.password().isEmpty() || link.hasQuery() ||
                   !QStringList{"aes-128-gcm","aes-256-gcm","chacha20-ietf-poly1305"}.contains(link.userName()))continue;
                tls="aead";
            }
            if(scheme=="vmess"){
                auto encoded=raw.mid(8).section('#',0,0).toUtf8().replace('-','+').replace('_','/');
                auto obj=QJsonDocument::fromJson(QByteArray::fromBase64(encoded,QByteArray::AbortOnBase64DecodingErrors)).object();
                const int port=obj.value("port").toVariant().toInt();
                if(obj.value("add").toString().isEmpty() || obj.value("id").toString().isEmpty() || port<1 || port>65535)continue;
                if(!subscriptions::allowedOptions(obj) || obj.value("tls").toString()!="tls")continue;
                bool unsafe=false;
                for(auto it=obj.constBegin();it!=obj.constEnd();++it)
                    if(it.key()!="ps" && it.value().toString().contains(controls))unsafe=true;
                QUrl vmHost;
                vmHost.setHost(obj.value("add").toString());
                if(unsafe || vmHost.host().isEmpty())continue;
                if(!obj.value("ps").toString().isEmpty())route.title=obj.value("ps").toString();
                net=obj.value("net").toString();
                tls=obj.value("tls").toString();
            } else if(!link.isValid() || link.host().isEmpty() || link.port()<1 || link.userName().isEmpty()) continue;
            if(scheme!="ss" && (tls=="aead" || (tls=="reality" && query.queryItemValue("pbk").isEmpty())))continue;
            if(scheme!="ss" && scheme!="vmess" && link.userInfo(QUrl::FullyEncoded).contains(':'))continue;
            if(net=="xhttp"){
                const auto mode=query.queryItemValue("mode");
                if(!mode.isEmpty() && !QStringList{"auto","packet-up","stream-up","stream-one"}.contains(mode))continue;
            }
            if(scheme!="vmess" && scheme!="ss" && query.queryItemValue("encryption")!="" && query.queryItemValue("encryption")!="none")continue;
            if(route.title.isEmpty()) route.title=scheme.toUpper()+" "+QString::number(valid.routes.size()+1);
            route.title=QUrl::fromPercentEncoding(route.title.left(256).toUtf8()).simplified();
            route.title.remove(QRegularExpression(QStringLiteral("[\\p{Cc}\\x{202A}-\\x{202E}\\x{2066}-\\x{2069}]")));
            if(net.isEmpty()) net="tcp";
            if((scheme!="hy2" && !QStringList{"tcp","raw","ws","grpc","xhttp"}.contains(net)) || (tls!="tls" && tls!="reality" && tls!="aead")) continue;
            route.transportHint=(scheme+" / "+net+" / "+tls).toUpper();
            route.id=QString::number(valid.routes.size()+1);
            valid.routes.append(route);
            if(valid.routes.size()==3000) break;
        }
        if(valid.routes.isEmpty()) return status("empty");
        suggested=-1;
        if(localImport){
            auto next=local;
            QSet<QString> seen;
            for(const auto& route:local.routes)seen.insert(route.rawUriOrJson);
            for(const auto& route:valid.routes){
                if(seen.contains(route.rawUriOrJson))continue;
                seen.insert(route.rawUriOrJson);
                next.routes.append(route);
            }
            if(next.routes.size()+feed.routes.size()>3000)return status("tooMany");
            if(next.routes.size()==local.routes.size())return status("duplicate");
            if(next.routes.size()==local.routes.size()+1)suggested=feed.routes.size()+local.routes.size();
            local=next;
        }else{
            if(valid.routes.size()+local.routes.size()>3000)return status("tooMany");
            feed=valid;
        }
        auto combined=feed;
        combined.routes.append(local.routes);
        for(qsizetype i=0;i<combined.routes.size();++i)combined.routes[i].id=QString::number(i+1);
        if(combined.routes.size()==1)suggested=0;
        ++generation;
        model.setFromSubscription(combined);
        status("idle");
        emit loaded();
}
bool ApplicationController::checkIp(bool throughProxy){
    if(ipRunning || busy() || throughProxy!=isConnected())return false;
    if(throughProxy && (activePort<1024 || activePort>65535))return false;
    const int port=throughProxy?activePort:0;
    const QByteArray password=(throughProxy && protectedSession)?localPassword.toLatin1():QByteArray();
    if(throughProxy && protectedSession && password.size()!=32)return false;
    ipRunning=true;
    emit ipBusyChanged();
    auto finish=[this,throughProxy](const QByteArray& result){
        const auto text=QString::fromLatin1(result.trimmed());
        const QHostAddress address(text);
        const bool valid=throughProxy==isConnected() && !busy() && text.size()<=15 &&
            address.protocol()==QAbstractSocket::IPv4Protocol && address.toString()==text &&
            address.isGlobal() && !address.isPrivateUse() && !address.isMulticast();
        ipRunning=false;
        emit ipBusyChanged();
        emit ipChecked(throughProxy,valid?text:QString());
    };
#ifdef Q_OS_ANDROID
    auto *watcher=new QFutureWatcher<QByteArray>(this);
    connect(watcher,&QFutureWatcher<QByteArray>::finished,this,[watcher,finish]{
        watcher->deleteLater();
        finish(watcher->result());
    });
    watcher->setFuture(QtConcurrent::run([port,password]{
        QByteArray data(16,Qt::Uninitialized);
        data.resize(UPCheckIP(port,password.constData(),data.data()));
        return data;
    }));
#else
    auto *worker=new QProcess(this);
    prepare(*worker);
    QStringList args{"-I","-B","ip_check.py",throughProxy?QString::number(port):QStringLiteral("direct")};
    if(!password.isEmpty())args.append("auth");
    worker->setArguments(args);
    connect(worker,&QProcess::finished,this,[worker,finish](int code,QProcess::ExitStatus exit){
        worker->deleteLater();
        finish(code==0 && exit==QProcess::NormalExit?worker->readAllStandardOutput():QByteArray());
    });
    connect(worker,&QProcess::errorOccurred,this,[worker,finish](QProcess::ProcessError error){
        if(error==QProcess::FailedToStart){
            worker->deleteLater();
            finish(QByteArray());
        }
    });
    QTimer::singleShot(throughProxy?12000:4000,worker,&QProcess::kill);
    worker->start();
    if(!password.isEmpty())worker->write(password);
    worker->closeWriteChannel();
#endif
    return true;
}

void ApplicationController::probe(int row,int seconds){
    if(isConnected() || busy() || ipRunning){emit measured(row,-2);return;}
    if(pendingProbe) {
        pendingProbe->setProperty("done",true);
        pendingProbe->abort();
        pendingProbe->deleteLater();
        pendingProbe=nullptr;
    }
    auto raw=model.rawAt(row);
    QUrl url(raw);
    if(url.scheme()=="hy2"){emit measured(row,-2);return;}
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
    if(busy()||isConnected()||ipRunning) return;
    if(pendingProbe){
        pendingProbe->setProperty("done",true);
        pendingProbe->abort();
        pendingProbe->deleteLater();
        pendingProbe=nullptr;
    }
    protectedSession=options.value("localAuth").toBool();
    if(protectedSession && (mode!="proxy" || options.value("udp").toBool() || localPassword.size()!=32))
        return status("authConflict");
    activePort=port;
    if(!available(mode)) return status("missing");
#ifdef Q_OS_ANDROID
    auto config=androidConfig(model.rawAt(row),port,protectedSession?localPassword:QString());
    if(config.isEmpty()) return status("unsupported");
    status("starting");
    const auto compact=flatAndroidConfig(config);
    const bool running=(!compact.isEmpty() && UPStart(compact.constData())) || UPStart(config.constData());
    status(running ? "online" : "failed");
#else
    if(proxy.state()!=QProcess::NotRunning) return;
    auto raw=model.rawAt(row);
    if(raw.isEmpty()||port<1024||port>65535) return status("failed");
    status("starting");
    proxy.setArguments({"-I","-B","engine.py","serve"});
    proxy.start();
    QJsonObject request{{"localAuth",protectedSession}};
    for(const auto key:{"udp","localDns","mux","ip"})
        request.insert(key,QJsonValue::fromVariant(options.value(key)));
    if(protectedSession)request.insert("sessionPassword",localPassword);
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
        if(!trustedBinary(path))continue;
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
