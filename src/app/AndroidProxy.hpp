#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>

extern "C" int UPStart(const char*);
extern "C" void UPStop();

namespace up::app {
inline QByteArray androidConfig(const QString& uri, int port){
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
    } else if(protocol!="vless" && protocol!="trojan") return {};
    if(host.isEmpty() || secret.isEmpty() || remote<1 || remote>65535) return {};
    auto get=[&](QString key,QString fallback=QString()){
        auto value=params.value(key).toString();
        return value.isEmpty()?fallback:value;
    };
    auto security=get("security",protocol=="trojan"?"tls":"");
    auto transport=get("type","tcp");
    Object tls{{"serverName",get("sni",host)},{"fingerprint",get("fp","chrome")}};
    if(security=="reality"){
        if(get("pbk").isEmpty()) return {};
        tls.insert("publicKey",get("pbk"));
        tls.insert("shortId",get("sid"));
    } else if(security!="tls") return {};
    Object stream{{"network",transport},{"security",security},{security+"Settings",tls}};
    if(transport=="ws"){
        stream.insert("wsSettings",Object{{"path",get("path","/")},{"host",get("host",get("sni",host))}});
    } else if(transport=="grpc"){
        stream.insert("grpcSettings",Object{{"serviceName",get("serviceName")}});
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
    Object inbound{{"listen","127.0.0.1"},{"port",port},{"protocol","socks"},
                   {"settings",Object{{"auth","noauth"},{"udp",false}}}};
    Object outbound{{"protocol",protocol},{"settings",settings},{"streamSettings",stream}};
    return QJsonDocument(Object{{"log",Object{{"loglevel","none"}}},
        {"inbounds",QJsonArray{inbound}},{"outbounds",QJsonArray{outbound}}}).toJson(QJsonDocument::Compact);
}
}
