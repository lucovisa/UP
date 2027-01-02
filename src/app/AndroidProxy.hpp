#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QVariant>
#include <QUrlQuery>

extern "C" int UPStart(const char*);
extern "C" void UPStop();

namespace up::app {
inline QByteArray flatAndroidConfig(const QByteArray& config){
    auto root=QJsonDocument::fromJson(config).object();
    auto outbounds=root.value("outbounds").toArray();
    if(outbounds.isEmpty())return {};
    auto outbound=outbounds.first().toObject();
    const auto settings=outbound.value("settings").toObject();
    const auto peers=settings.value(settings.contains("servers")?"servers":"vnext").toArray();
    if(peers.isEmpty())return {};
    auto peer=peers.first().toObject();
    auto users=peer.take("users").toArray();
    if(!users.isEmpty()){
        const auto user=users.first().toObject();
        for(auto it=user.begin();it!=user.end();++it)peer.insert(it.key(),it.value());
    }
    outbound.insert("settings",peer);
    root.insert("outbounds",QJsonArray{outbound});
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

inline QByteArray androidConfig(const QString& uri, int port,const QString& localPassword={}){
    using Object = QJsonObject;
    if(port<1024 || port>65535) return {};
    QUrl url(uri);
    const auto protocol=url.scheme();
    QString host=url.host(), secret=url.userName(QUrl::FullyDecoded);
    int remote=url.port();
    Object params;
    for(const auto& item:QUrlQuery(url).queryItems(QUrl::FullyDecoded))
        params.insert(item.first,item.second);
    if(protocol=="vmess"){
        auto raw=uri.mid(8).section('#',0,0).toUtf8().replace('-','+').replace('_','/');
        auto vm=QJsonDocument::fromJson(QByteArray::fromBase64(raw)).object();
        host=vm["add"].toString();
        secret=vm["id"].toString();
        remote=vm["port"].toVariant().toInt();
        params=vm;
        params.insert("type",vm.value("net"));
        params.insert("security",vm.value("tls"));
    } else if(protocol!="hy2" && protocol!="ss" && protocol!="vless" && protocol!="trojan") return {};
    if(host.isEmpty() || secret.isEmpty() || remote<1 || remote>65535) return {};
    auto get=[&](QString key,QString fallback=QString()){
        auto value=params.value(key).toString();
        return value.isEmpty()?fallback:value;
    };
    Object inbound{{"listen","127.0.0.1"},{"port",port},{"protocol","socks"},
                   {"settings",Object{{"auth","noauth"},{"udp",false}}}};
    if(!localPassword.isEmpty()){
        if(localPassword.size()!=32)return {};
        Object account{{"user","up"},{"pass",localPassword}};
        inbound.insert("settings",Object{{"auth","password"},{"accounts",QJsonArray{account}},{"udp",false}});
    }
    auto wrap=[&](const Object& outbound){
        return QJsonDocument(Object{{"log",Object{{"loglevel","none"}}},
            {"inbounds",QJsonArray{inbound}},{"outbounds",QJsonArray{outbound}}}).toJson(QJsonDocument::Compact);
    };
    if(protocol=="hy2"){
        if(!url.password().isEmpty() || (url.path()!="" && url.path()!="/"))return {};
        for(auto it=params.constBegin();it!=params.constEnd();++it){
            if(it.key()=="sni")continue;
            if((it.key()!="insecure" && it.key()!="allowInsecure") ||
               (it.value().toString()!="0" && it.value().toString().toLower()!="false"))return {};
        }
        Object settings{{"address",host},{"port",remote},{"version",2}};
        Object stream{{"network","hysteria"},{"security","tls"},
                      {"tlsSettings",Object{{"serverName",get("sni",host)},{"alpn",QJsonArray{"h3"}}}},
                      {"hysteriaSettings",Object{{"version",2},{"auth",secret}}}};
        return wrap(Object{{"protocol","hysteria"},{"settings",settings},{"streamSettings",stream}});
    }
    if(protocol=="ss"){
        const auto password=url.password(QUrl::FullyDecoded);
        if(password.isEmpty()||!QStringList{"aes-128-gcm","aes-256-gcm","chacha20-ietf-poly1305"}.contains(secret))return {};
        Object peer{{"address",host},{"port",remote},{"method",secret},{"password",password}};
        return wrap(Object{{"protocol","shadowsocks"},{"settings",Object{{"servers",QJsonArray{peer}}}}});
    }
    auto security=get("security",protocol=="trojan"?"tls":"");
    auto transport=get("type","tcp");
    Object tls{{"serverName",get("sni",host)},{"fingerprint",get("fp","chrome")}};
    if(security=="reality"){
        if(get("pbk").isEmpty()) return {};
        tls.insert("publicKey",get("pbk"));
        tls.insert("shortId",get("sid"));
    } else if(security!="tls") return {};
    Object stream{{"network",transport},{"security",security},{security+"Settings",tls}};
    if(transport=="ws" || transport=="httpupgrade"){
        stream.insert(transport+"Settings",Object{{"path",get("path","/")},{"host",get("host",get("sni",host))}});
    } else if(transport=="grpc"){
        stream.insert("grpcSettings",Object{{"serviceName",get("serviceName",get("path"))}});
    } else if(transport=="xhttp"){
        stream.insert("xhttpSettings",Object{{"path",get("path","/")},{"host",get("host",get("sni",host))},{"mode",get("mode","auto")}});
    } else if(transport!="tcp" && transport!="raw") return {};
    Object peer{{"address",host},{"port",remote}};
    if(protocol=="trojan") peer.insert("password",secret);
    else {
        Object user{{"id",secret}};
        if(protocol=="vless"){
            user.insert("encryption","none");
            user.insert("flow",get("flow"));
        } else user.insert("security","auto");
        peer.insert("users",QJsonArray{user});
    }
    Object settings;
    settings.insert(protocol=="trojan"?"servers":"vnext",QJsonArray{peer});
    return wrap(Object{{"protocol",protocol},{"settings",settings},{"streamSettings",stream}});
}
}
