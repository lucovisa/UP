#include "ApplicationController.hpp"
#include "ModeTypes.hpp"
#ifdef Q_OS_ANDROID
#include "AndroidProxy.hpp"
#include <QtConcurrent/QtConcurrentRun>
#include <QFutureWatcher>
extern "C" int UPCheckIP(int,const char*,char*);
extern "C" int UPFetch(const char*,char*,int,char*);
#endif
#include "subscriptions/SubscriptionParser.hpp"
#include "subscriptions/ProfilePolicy.hpp"
#include <QCoreApplication>
#include <QSaveFile>
#include <QCryptographicHash>
#ifndef Q_OS_ANDROID
#include <QProcessEnvironment>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QNetworkProxy>
#include <QUdpSocket>
#include <utility>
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
#include <QDateTime>
#include <QUuid>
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
           S_ISDIR(folder.st_mode) && folder.st_uid==geteuid() && !(folder.st_mode&(S_IWOTH|S_IWGRP)) &&
           ::lstat(QFile::encodeName(path).constData(),&item)==0 && S_ISREG(item.st_mode) &&
           item.st_uid==geteuid() && item.st_nlink==1 && !(item.st_mode&(S_IWOTH|S_IWGRP)) &&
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
    connect(&proxy,&QProcess::finished,this,[this](int code,QProcess::ExitStatus exit){
        if(state=="stopping")return status("idle");
        if(exit!=QProcess::NormalExit)return status("failed");
        static const QMap<int,QString> errors{
            {3,"unsupported"},{5,"tunError"},{6,"missing"},{7,"portBusy"},
            {8,"coreAccess"},{9,"coreRejected"},{10,"coreBusy"},{11,"coreTimeout"},
            {12,"realityTransport"},{13,"realityKey"}
        };
        status(errors.value(code,"failed"));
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
        data.resize(UPFetch("https://api.github.com/repos/lucovisa/UP/releases/latest",data.data(),2097152,nullptr));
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
bool ApplicationController::desktopLogo(bool enabled){
#ifdef Q_OS_ANDROID
    Q_UNUSED(enabled)
    return false;
#else
    const auto data=QDir(dataDir()).canonicalPath();
    if(data.isEmpty() || QFileInfo(data).fileName()!="data")return false;
    QFile entry(QFileInfo(data).absolutePath()+"/UP.desktop");
    QFile asset(":/up.png");
    if(!trustedBinary(entry.fileName()) || !entry.open(QIODevice::ReadOnly) ||
       entry.size()>32768 || !asset.open(QIODevice::ReadOnly))return false;
    auto text=entry.readAll();
    entry.close();
    if(!text.startsWith("[Desktop Entry]\n") || !text.contains("\nName=UP\n") ||
       text.count("\nIcon=")!=1 || data.contains(QRegularExpression("[\\x00-\\x1f]")))return false;
    const auto start=text.indexOf("\nIcon=")+6;
    const auto end=text.indexOf('\n',start);
    if(end<start)return false;
    const auto icon=text.mid(start,end-start);
    static const QRegularExpression managed("/data/\\.up-[0-9a-f]{64}\\.png$");
    const auto last=QString::fromUtf8(icon);
    if(icon!="go-up-symbolic" && icon!="UP" && !managed.match(last).hasMatch() &&
       !icon.endsWith("/data/launcher-icon.png"))return false;
    const auto image=asset.readAll();
    if(!image.startsWith("\x89PNG"))return false;
    auto filename=[](const QByteArray& bytes){
        return ".up-"+QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())+".png";
    };
    const auto leaf=filename(image);
    const auto target=QDir(data).filePath(leaf);
    auto safeRead=[](const QString& name){
        struct stat st{};
        if(::lstat(QFile::encodeName(name),&st)!=0 || !S_ISREG(st.st_mode) ||
           st.st_nlink!=1 || st.st_uid!=geteuid() || st.st_size>4194304)return QByteArray();
        QFile file(name);
        return file.open(QIODevice::ReadOnly)?file.read(4194305):QByteArray();
    };
    bool created=false;
    if(enabled && safeRead(target)!=image){
        QFile output(target);
        if(!output.open(QIODevice::WriteOnly|QIODevice::NewOnly))return false;
        if(output.write(image)!=image.size() || !output.flush()){
            output.remove();
            return false;
        }
        created=true;
    }
    auto desired=enabled?target.toUtf8():QByteArray("go-up-symbolic");
    desired.replace("\\","\\\\");
    if(icon!=desired){
        text.replace(start,end-start,desired);
        QSaveFile out(entry.fileName());
        if(!out.open(QIODevice::WriteOnly) || out.write(text)!=text.size() ||
           !out.setPermissions(QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner) || !out.commit()){
            if(created)QFile::remove(target);
            return false;
        }
    }
    if(managed.match(last).hasMatch() && icon!=desired){
        const auto old=QFileInfo(last).fileName();
        const auto oldPath=QDir(data).filePath(old);
        const auto bytes=safeRead(oldPath);
        if(old!=leaf || !enabled){
            if(bytes.startsWith("\x89PNG") && filename(bytes)==old)QFile::remove(oldPath);
        }
    }
    return true;
#endif
}

bool ApplicationController::tunReady() const {
#ifdef Q_OS_ANDROID
    return false;
#else
    QFile flags("/sys/class/net/up0/flags");
    QFile owner("/sys/class/net/up0/owner");
    if(::access("/dev/net/tun",R_OK|W_OK)!=0 || !QFile::exists("/sys/class/net/up0/tun_flags") ||
       !flags.open(QIODevice::ReadOnly) || !(flags.readAll().trimmed().toUInt(nullptr,16)&1))return false;
    if(owner.open(QIODevice::ReadOnly)){
        const auto uid=owner.readAll().trimmed().toLongLong();
        if(uid>=0 && uid!=geteuid())return false;
    }
    return true;
#endif
}

void ApplicationController::setupTun(){
#ifndef Q_OS_ANDROID
    if(busy() || isConnected() || ipRunning)return;
    if(tunReady())return status("tunReady");
    if(!QFile::exists("/dev/net/tun") || !QFileInfo("/usr/bin/nmcli").isExecutable() ||
       !QFileInfo("/usr/bin/pkexec").isExecutable())return status("tunTools");
    if(QFile::exists("/sys/class/net/up0"))return status("tunConflict");
    const auto uid=QString::number(geteuid());
    const auto id=QUuid::createUuidV5(QUuid("{4d91ae70-44cd-49ed-8961-84a5630ec226}"),uid).toString(QUuid::WithoutBraces);
    status("tunSetup");
    auto *cmd=new QProcess(this);
    QTimer::singleShot(120000,cmd,[cmd]{
        if(cmd->state()!=QProcess::NotRunning)cmd->kill();
    });
    auto env=QProcessEnvironment();
    env.insert("PATH","/usr/bin:/bin");
    env.insert("LC_ALL","C");
    cmd->setProcessEnvironment(env);
    cmd->setWorkingDirectory("/");
    cmd->setStandardInputFile(QProcess::nullDevice());
    cmd->setStandardErrorFile(QProcess::nullDevice());

    auto finish=[this,cmd](QString result){
        cmd->deleteLater();
        status(result);
    };
    connect(cmd,&QProcess::errorOccurred,this,[finish](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart)finish("tunTools");
    });
    connect(cmd,&QProcess::finished,this,[this,cmd,id,uid,finish](int code,QProcess::ExitStatus exit){
        if(exit!=QProcess::NormalExit)return finish("tunError");
        const auto stage=cmd->property("stage").toString();
        if(stage.isEmpty() && code!=0)return finish("tunTools");
        if(stage.isEmpty() && !cmd->readAllStandardOutput().split('\n').contains(id.toLatin1())){
            if(QFile::exists("/sys/class/net/up0"))return finish("tunConflict");
            cmd->setProperty("stage","add");
            cmd->start("/usr/bin/pkexec",{"--disable-internal-agent","/usr/bin/nmcli","--wait","20",
                       "connection","add","type","tun","ifname","up0","con-name","UP-up0",
                       "connection.uuid",id,"tun.mode","tun","tun.owner",uid,"tun.pi","no",
                       "ipv4.method","manual","ipv4.addresses","172.30.0.1/32","ipv4.never-default","yes",
                       "ipv6.method","disabled","connection.autoconnect","yes"});
            return;
        }
        if(stage=="add" && (code==126 || code==127))return finish("tunCancelled");
        if(tunReady())return finish("tunReady");
        if(code!=0 || stage=="activate")return finish("tunError");
        cmd->setProperty("stage","activate");
        cmd->start("/usr/bin/nmcli",{"--wait","20","connection","up","uuid",id});
    });
    cmd->start("/usr/bin/nmcli",{"--wait","5","--get-values","UUID","connection","show"});
#endif
}

void ApplicationController::forget(){
    if(busy()||isConnected()) return;
    cancelProbe();
    feeds.clear();
    local={};
    suggested=-1;
    model.setFromSubscription({});
    status("idle");
}
static QString headerText(QByteArray bytes,int limit){
    if(bytes.size()>4096)return {};
    if(bytes.toLower().startsWith("base64:")){
        bytes=bytes.mid(7).trimmed().replace('-','+').replace('_','/');
        bytes=QByteArray::fromBase64(bytes,QByteArray::AbortOnBase64DecodingErrors);
    }
    if(!bytes.isValidUtf8())return {};
    auto value=QString::fromUtf8(bytes).left(limit);
    value.remove(QRegularExpression(QStringLiteral("[\\x00-\\x09\\x0b-\\x1f\\x7f\\x{202A}-\\x{202E}\\x{2066}-\\x{2069}]")));
    return value.trimmed();
}

static QVariantMap feedHeaders(const QByteArray& title,const QByteArray& usage,const QByteArray& note,const QByteArray& interval){
    QVariantMap info{{"title",headerText(title,96)},{"notice",headerText(note,512)},
                     {"loaded",QDateTime::currentMSecsSinceEpoch()}};
    bool ok=false;
    const auto hours=interval.toInt(&ok);
    if(ok && hours>0 && hours<=8760)info["suggestedHours"]=hours;
    if(usage.size()<=1024)for(auto field:usage.split(';')){
        const auto pair=field.trimmed().split('=');
        if(pair.size()!=2)continue;
        const auto key=QString::fromLatin1(pair.first().trimmed().toLower());
        const auto value=pair.last().trimmed().toULongLong(&ok);
        if(!ok || value>9007199254740991ULL)continue;
        if(key=="expire" && value>0 && value<253402300800ULL)info[key]=double(value)*1000;
        if(key=="upload" || key=="download" || key=="total")info[key]=double(value);
    }
    return info;
}

void ApplicationController::fetchSubscription(const QString& url){
    fetchGroup(url,"1");
}
void ApplicationController::fetchGroup(const QString& url,const QString& group,int previousRow){
    if(busy()||isConnected()||ipRunning) return;
    retainRow=previousRow;
    localImport=false;
    const auto normalized=subscriptionUrl(url);
    if(normalized.isEmpty() || !QRegularExpression("^[0-9]{1,14}$").match(group).hasMatch())return status("badUrl");
    pendingGroup=group;
    pendingInfo.clear();
    const auto u=QUrl(normalized,QUrl::StrictMode);
    status("loading");
#ifdef Q_OS_ANDROID
    using Response=QPair<QByteArray,QVariantMap>;
    auto *watcher=new QFutureWatcher<Response>(this);
    connect(watcher,&QFutureWatcher<Response>::finished,this,[this,watcher]{
        watcher->deleteLater();
        const auto result=watcher->result();
        if(result.first.isEmpty())return status("networkError");
        pendingInfo=result.second;
        parseSubscription(result.first);
    });
    watcher->setFuture(QtConcurrent::run([address=u.toEncoded()]{
        QByteArray data(4194304,Qt::Uninitialized);
        QByteArray meta(12288,0);
        data.resize(UPFetch(address.constData(),data.data(),4194304,meta.data()));
        const auto fields=QByteArray(meta.constData()).split(char(1));
        return Response{data,feedHeaders(fields.value(0),fields.value(1),fields.value(2),fields.value(3))};
    }));
#else
    QNetworkRequest req(u);
    req.setRawHeader("User-Agent","UP/1.0");
    req.setRawHeader("Accept","text/plain, application/json, application/yaml, */*;q=0.5");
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
        const int http=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if(http==401 || http==403 || http==404 || http==410)return status("feedDenied");
        if(http==429)return status("feedLimited");
        if(reply->error()==QNetworkReply::SslHandshakeFailedError)return status("feedTls");
        if(reply->error()!=QNetworkReply::NoError || http!=200 || reply->bytesAvailable()>limit)return status("networkError");
        auto data=reply->readAll();
        pendingInfo=feedHeaders(reply->rawHeader("profile-title"),reply->rawHeader("subscription-userinfo"),
                                reply->rawHeader("announce"),reply->rawHeader("profile-update-interval"));
        const auto start=data.left(256).trimmed().toLower();
        if(start.startsWith("<!doctype html") || start.startsWith("<html"))return status("feedHtml");
        decodeInput(data);
    });
#endif
}
void ApplicationController::importProfiles(const QString& text,bool jsonOnly){
    if(busy()||isConnected()||ipRunning)return;
    localImport=true;
    const auto data=text.trimmed().toUtf8();
    if(data.size()>4194304 || data.isEmpty() || data.contains('\0'))return status("badInput");
    if(jsonOnly && QJsonDocument::fromJson(data).isNull()){
        if(!data.startsWith('{') || !data.contains('\n'))return status("badJson");
        for(qsizetype pos=0;pos<data.size();){
            auto end=data.indexOf('\n',pos);
            if(end<0)end=data.size();
            const auto row=data.mid(pos,end-pos).trimmed();
            if(!row.isEmpty() && !QJsonDocument::fromJson(row).isObject())return status("badJson");
            pos=end+1;
        }
    }
    status("loading");
    decodeInput(data);
}
void ApplicationController::decodeInput(const QByteArray& data){
#ifndef Q_OS_ANDROID
        const auto trimmed=subscriptions::SubscriptionParser::unpack(data);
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
            worker->write(trimmed);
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
                   !subscriptions::validShadowsocks(link.userName(),link.password(QUrl::FullyDecoded)))continue;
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
            const auto encryption=query.queryItemValue("encryption",QUrl::FullyDecoded);
            if(!encryption.isEmpty() && encryption!="none" && (scheme!="vless" ||
               !QRegularExpression("^mlkem768x25519plus[.][a-zA-Z0-9._+-]{10,4096}$").match(encryption).hasMatch()))continue;
            if(route.title.isEmpty()) route.title=scheme.toUpper()+" "+QString::number(valid.routes.size()+1);
            route.title=QUrl::fromPercentEncoding(route.title.left(256).toUtf8()).simplified();
            route.title.remove(QRegularExpression(QStringLiteral("[\\p{Cc}\\x{202A}-\\x{202E}\\x{2066}-\\x{2069}]")));
            if(net.isEmpty()) net="tcp";
            if((scheme!="hy2" && !QStringList{"tcp","raw","ws","grpc","xhttp","httpupgrade"}.contains(net)) || (tls!="tls" && tls!="reality" && tls!="aead")) continue;
            route.transportHint=(scheme+" / "+net+" / "+tls).toUpper();
            route.id=QString::number(valid.routes.size()+1);
            valid.routes.append(route);
            if(valid.routes.size()==3000) break;
        }
        if(valid.routes.isEmpty()) return status("empty");
        const auto retained=localImport?QString():model.rawAt(retainRow);
        const auto retainedGroup=model.index(retainRow,0).data(ui::ServerListModel::GroupRole);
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
            if(next.routes.size()-local.routes.size()+model.rowCount()>3000)return status("tooMany");
            if(next.routes.size()==local.routes.size())return status("duplicate");
            suggested=model.rowCount();
            local=next;
        }else{
            int offset=0,index=0;
            for(const auto& f:feeds){
                if(f.id==pendingGroup)break;
                offset+=f.doc.routes.size();
                ++index;
            }
            const auto replace=index<feeds.size();
            const auto previous=replace?feeds.at(index).doc.routes.size():0;
            if(model.rowCount()-previous+valid.routes.size()>3000 || (!replace && feeds.size()>=64))return status("tooMany");
            Group group{pendingGroup,valid,pendingInfo};
            if(replace)feeds[index]=group;
            else feeds.append(group);
            suggested=offset;
        }
        rebuild();
        if(!retained.isEmpty()){
            suggested=-1;
            for(int i=0;i<model.rowCount();++i)
                if(model.rawAt(i)==retained && model.index(i,0).data(ui::ServerListModel::GroupRole)==retainedGroup){suggested=i;break;}
        }
        status("idle");
        emit loaded();
}

void ApplicationController::rebuild(){
    cancelProbe();
    subscriptions::SubscriptionDocument combined;
    auto append=[&](const QString& id,const subscriptions::SubscriptionDocument& doc){
        for(auto route:doc.routes){
            route.id=QString::number(combined.routes.size()+1);
            route.groupId=id;
            combined.routes.append(route);
        }
    };
    for(const auto& f:feeds)append(f.id,f.doc);
    append("local",local);
    model.setFromSubscription(combined);
}
QVariantMap ApplicationController::groupInfo(const QString& id) const {
    if(id=="local")return {{"count",int(local.routes.size())},{"first",model.rowCount()-int(local.routes.size())}};
    int offset=0;
    for(const auto& group:feeds){
        if(group.id!=id){offset+=group.doc.routes.size();continue;}
        auto info=group.info;
        info.insert("first",offset);
        info.insert("count",int(group.doc.routes.size()));
        return info;
    }
    return {};
}
bool ApplicationController::removeGroup(const QString& key){
    if(isConnected() || busy() || ipRunning)return false;
    if(key=="local")local={};
    else if(!feeds.removeIf([&](const Group& f){return f.id==key;}))return false;
    rebuild();
    suggested=model.rowCount()?0:-1;
    status("idle");
    return true;
}
bool ApplicationController::removeNode(int row){
    if(isConnected() || busy() || ipRunning || row<0 || row>=model.rowCount())return false;
    int offset=row;
    auto *doc=&local;
    for(auto& f:feeds){
        if(offset<f.doc.routes.size()){doc=&f.doc;break;}
        offset-=f.doc.routes.size();
    }
    if(offset>=doc->routes.size())return false;
    doc->routes.removeAt(offset);
    rebuild();
    suggested=qMin(row,model.rowCount()-1);
    status("idle");
    return true;
}
int ApplicationController::firstTcp(const QString& key) const {
    for(int i=0;i<model.rowCount();++i){
        auto item=model.index(i,0);
        if(!key.isEmpty() && item.data(ui::ServerListModel::GroupRole).toString()!=key)continue;
        if(!item.data(ui::ServerListModel::TransportHintRole).toString().startsWith("HY2 /"))return i;
    }
    return -1;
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
        if(onlineProbe>=0){
            const int row=onlineProbe;
            onlineProbe=-1;
            emit measured(row,valid?qMax(1,int(onlineClock.elapsed())):-2);
        }else emit ipChecked(throughProxy,valid?text:QString());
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

void ApplicationController::cancelProbe(){
    ++probeEpoch;
    queue.clear();
    auto active=std::exchange(probes,{});
    for(auto *socket:active){
        socket->abort();
        socket->deleteLater();
    }
    const auto pending=std::exchange(probing,{});
    for(int row:pending){
        model.updateLatency(QString::number(row+1),-1);
        emit measured(row,-1);
    }
    if(!probeGroupId.isEmpty()){
        probeGroupId.clear();
        emit probeProgress();
    }
}

void ApplicationController::probeGroup(const QString& group,int seconds){
    if(group.isEmpty() || busy() || ipRunning || isConnected())return;
    if(group==probeGroupId){cancelProbe();return;}
    const auto info=groupInfo(group);
    const int first=info.value("first").toInt();
    const int count=info.value("count").toInt();
    if(count<=0 || first<0 || first+count>model.rowCount())return;
    cancelProbe();
    probeGroupId=group;
    probeTotal=count;
    probeComplete=0;
    probeTimeout=qBound(1,seconds,15)*1000;
    for(int i=first;i<first+count;++i)queue.append(i);
    emit probeProgress();
    pumpProbes();
}

void ApplicationController::probe(int row,int seconds){
    if(busy() || ipRunning || row<0 || row>=model.rowCount()){emit measured(row,-2);return;}
    cancelProbe();
    if(isConnected()){
        onlineProbe=row;
        onlineClock.start();
        if(!checkIp(true)){onlineProbe=-1;emit measured(row,-2);}
        return;
    }
    probeTimeout=qBound(1,seconds,15)*1000;
    queue.append(row);
    pumpProbes();
}

void ApplicationController::pumpProbes(){
    while(!queue.isEmpty() && probes.size()<6){
        const int row=queue.takeFirst();
        probing.insert(row);
        model.updateLatency(QString::number(row+1),-3);
        beginProbe(row);
    }
}

void ApplicationController::beginProbe(int row){
    const auto raw=model.rawAt(row);
    QUrl url(raw);
    const bool quic=url.scheme()=="hy2";
    QString host=url.host();
    int port=url.port();
    if(url.scheme()=="vmess"){
        auto b=raw.mid(8).section('#',0,0).toUtf8().replace('-','+').replace('_','/');
        auto obj=QJsonDocument::fromJson(QByteArray::fromBase64(b)).object();
        host=obj.value("add").toString();
        port=obj.value("port").toVariant().toInt();
    }
    QAbstractSocket *socket=quic?static_cast<QAbstractSocket*>(new QUdpSocket(this)):new QTcpSocket(this);
    socket->setProxy(QNetworkProxy::NoProxy);
    probes.insert(socket);
    QElapsedTimer clock;
    clock.start();
    auto done=[this,socket,clock,row,epoch=probeEpoch](bool ok){
        if(epoch!=probeEpoch || !probes.remove(socket))return;
        probing.remove(row);
        socket->abort();
        socket->deleteLater();
        const int ms=ok?qMax(1,int(clock.elapsed())):-2;
        model.updateLatency(QString::number(row+1),ms);
        emit measured(row,ms);
        if(epoch!=probeEpoch || probeGroupId.isEmpty())return;
        ++probeComplete;
        if(probeComplete==probeTotal)probeGroupId.clear();
        emit probeProgress();
        if(!queue.isEmpty())QTimer::singleShot(0,this,[this,epoch]{
            if(epoch==probeEpoch)pumpProbes();
        });
    };
    if(host.isEmpty() || port<1 || port>65535){
        QTimer::singleShot(0,socket,[done]{done(false);});
        return;
    }
    if(quic){
        // QUIC version negotiation without credentials
        auto randomId=[]{
            const quint64 value=QRandomGenerator::system()->generate64();
            return QByteArray(reinterpret_cast<const char*>(&value),8);
        };
        auto dcid=randomId(),scid=randomId();
        connect(socket,&QAbstractSocket::connected,socket,[socket,dcid,scid,done]{
            QByteArray packet=QByteArray::fromHex("ca0a0a0a0a08")+dcid+char(8)+scid;
            packet=packet.leftJustified(1200,'\0');
            if(socket->write(packet)!=packet.size())done(false);
        });
        connect(socket,&QAbstractSocket::readyRead,socket,[socket,dcid,scid,done]{
            const auto response=socket->read(4096);
            const auto header=QByteArray::fromHex("0000000008")+scid+char(8)+dcid;
            if(response.size()>=27 && (response.size()-23)%4==0 && (response.at(0)&0x80)
               && response.mid(1,header.size())==header)done(true);
        });
    }else connect(socket,&QAbstractSocket::connected,socket,[done]{done(true);});
    connect(socket,&QAbstractSocket::errorOccurred,socket,[done]{done(false);});
    QTimer::singleShot(probeTimeout,socket,[done]{done(false);});
    socket->connectToHost(host,quint16(port));
}
void ApplicationController::startServer(int row,int port,const QString& mode,const QVariantMap& options){
    if(busy()||isConnected()||ipRunning) return;
    cancelProbe();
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
