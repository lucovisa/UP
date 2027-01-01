#include "subscriptions/SubscriptionParser.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QStringList>
#include <QRegularExpression>

namespace up::subscriptions {
namespace {
using Obj = QJsonObject;
QByteArray decode(QByteArray input) {
    input.replace("\n","").replace("\r","").replace(" ","").replace("\t","");
    input.replace('-','+').replace('_','/');
    return QByteArray::fromBase64(input,QByteArray::AbortOnBase64DecodingErrors);
}
QByteArray unwrap(QByteArray data){
    if(data.startsWith("\xef\xbb\xbf")) data.remove(0,3);
    data=data.trimmed();
    if(!data.startsWith('{') && !data.startsWith('[') && !data.contains("://")){
        const auto plain=decode(data).trimmed();
        if(plain.startsWith('{') || plain.startsWith('[') || plain.contains("://")) return plain;
    }
    return data;
}
QString encode(const QString& text){return QString::fromLatin1(QUrl::toPercentEncoding(text));}
QString field(const Obj& obj,const QString& key){return obj.value(key).toVariant().toString();}
bool enabled(const Obj& obj,const QString& key){
    const auto value=field(obj,key).toLower();
    return value=="true" || value=="1";
}
QString b64(const QString& text){
    return QString::fromLatin1(text.toUtf8().toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals));
}
QString ssLink(QString uri){
    QString body=uri.mid(5).section('#',0,0);
    if(body.contains('?') && !body.section('?',1).isEmpty()) return {};
    body=body.section('?',0,0);
    const bool legacy=!body.contains('@');
    if(legacy)body=QString::fromUtf8(decode(body.toUtf8()));
    const auto split=body.lastIndexOf('@');
    if(split<=0)return {};
    QString user=body.left(split);
    if(!legacy){
        user=QUrl::fromPercentEncoding(user.toUtf8());
        if(!user.contains(':'))user=QString::fromUtf8(decode(user.toUtf8()));
    }
    const auto method=user.section(':',0,0);
    const auto password=user.section(':',1);
    if(!QStringList{"aes-128-gcm","aes-256-gcm","chacha20-ietf-poly1305"}.contains(method) ||
       password.isEmpty() || password.contains(QChar(u'\0')))return {};
    auto endpoint=body.mid(split+1);
    if(endpoint.endsWith('/'))endpoint.chop(1);
    if(endpoint.contains('/')||endpoint.contains('?')||endpoint.contains('#'))return {};
    return "ss://"+method+":"+encode(password)+"@"+endpoint;
}

// Import connection fields only
QString fromObject(const Obj& obj){
    if(obj.contains("uri"))return field(obj,"uri");
    const bool xray=obj.contains("protocol");
    const bool clash=obj.contains("cipher") || obj.contains("port");
    auto proto=field(obj,xray?"protocol":"type").toLower();
    if(proto=="shadowsocks")proto="ss";
    if(!QStringList{"ss","vmess","vless","trojan"}.contains(proto))return {};
    auto peer=xray?obj.value("settings").toObject():obj;
    auto stream=obj.value("streamSettings").toObject();
    auto tls=obj.value("tls").toObject();
    auto transport=obj.value("transport").toObject();
    if(xray){
        for(const auto key:{"vnext","servers"}){
            auto list=peer.value(key).toArray();
            if(!list.isEmpty())peer=list.first().toObject();
        }
    }
    const auto users=peer.value("users").toArray();
    const auto user=users.isEmpty()?peer:users.first().toObject();
    auto host=field(peer,xray?"address":"server");
    const int port=field(peer,(xray||clash)?"port":"server_port").toInt();
    auto secret=field(user,(proto=="ss"||proto=="trojan")?"password":xray?"id":"uuid");
    if(host.isEmpty()||secret.isEmpty()||port<1||port>65535||
       host.contains(QRegularExpression(R"([\s/@?#%\\])")) || !field(obj,"plugin").isEmpty() ||
       !field(obj,"detour").isEmpty() || !field(obj,"dialer-proxy").isEmpty() || stream.contains("sockopt"))return {};
    QUrl address;
    address.setScheme(proto);
    address.setHost(host);
    address.setPort(port);
    if(!address.isValid()||address.host().isEmpty())return {};
    const auto endpoint=address.authority(QUrl::FullyEncoded);
    if(obj.contains("proxySettings") || stream.contains("sockopt") ||
       (proto=="vless" && user.contains("encryption") && field(user,"encryption")!="none"))return {};
    if(proto=="ss"){
        if(enabled(tls,"enabled") || enabled(obj,"tls") || !transport.isEmpty() ||
           (!field(stream,"security").isEmpty() && field(stream,"security")!="none"))return {};
        const auto method=field(peer,clash&&!xray?"cipher":"method");
        return "ss://"+b64(method+":"+secret)+"@"+endpoint;
    }
    auto net=field(xray?stream:clash?obj:transport,(!xray&&!clash)?"type":"network");
    if(net.isEmpty())net="tcp";
    auto reality=clash?obj.value("reality-opts").toObject():tls.value("reality").toObject();
    auto security=field(stream,"security");
    if(!xray){
        if(!enabled(tls,"enabled") && !enabled(obj,"tls") && !(clash && proto=="trojan" && !obj.contains("tls")))return {};
        security=(enabled(reality,"enabled") || (clash && !reality.isEmpty()))?"reality":"tls";
    } else tls=stream.value(security+"Settings").toObject();
    if((security!="tls" && security!="reality")||enabled(tls,"insecure")||enabled(obj,"skip-cert-verify")||
       enabled(tls,"allowInsecure")||tls.contains("certificate")||tls.contains("certificate_path"))return {};
    auto sni=field(tls,xray?"serverName":"server_name");
    auto fp=field(tls,"fingerprint");
    if(!xray)fp=clash?field(obj,"client-fingerprint"):field(tls.value("utls").toObject(),"fingerprint");
    if(clash && !xray)sni=field(obj,obj.contains("servername")?"servername":"sni");
    if(tls.contains("pinnedPeerCertificateChainSha256")||tls.contains("pinnedPeerCertificatePublicKeySha256")||
       tls.contains("certificate_public_key_sha256")||tls.contains("certificates"))return {};
    if(xray)transport=stream.value(net+"Settings").toObject();
    else if(clash)transport=obj.value(net+"-opts").toObject();
    if(transport.contains("extra") || transport.contains("downloadSettings"))return {};
    auto path=field(transport,"path");
    auto header=field(transport,"host");
    if(header.isEmpty())header=field(transport.value("headers").toObject(),"Host");
    if(net=="grpc")path=field(transport,xray?"serviceName":clash?"grpc-service-name":"service_name");
    if(proto=="vmess"){
        if(security!="tls")return {};
        Obj vm{{"add",host},{"port",port},{"id",secret},{"net",net},{"tls",security},{"sni",sni},
               {"host",header},{"path",path},{"fp",fp}};
        return "vmess://"+b64(QString::fromUtf8(QJsonDocument(vm).toJson(QJsonDocument::Compact)));
    }
    QStringList params;
    auto put=[&](QString key,QString value){if(!value.isEmpty())params.append(key+"="+encode(value));};
    put("security",security);put("type",net);put("sni",sni);put("fp",fp);
    put("host",header);put("flow",field(user,"flow"));
    put(net=="grpc"?"serviceName":"path",path);
    if(net=="xhttp")put("mode",field(transport,"mode"));
    if(security=="reality"){
        auto key=xray?field(tls,"publicKey"):field(reality,clash?"public-key":"public_key");
        if(xray && key.isEmpty())key=field(tls,"password");
        if(key.isEmpty())return {};
        put("pbk",key);
        put("sid",xray?field(tls,"shortId"):field(reality,clash?"short-id":"short_id"));
    }
    return proto+"://"+encode(secret)+"@"+endpoint+"?"+params.join('&');
}
}

SubscriptionFormat SubscriptionParser::detectFormat(const QByteArray& payload){
    const auto data=unwrap(payload);
    if(data.startsWith('{')||data.startsWith('[')){
        const auto doc=QJsonDocument::fromJson(data);
        if(doc.isNull())return SubscriptionFormat::Unknown;
        if(doc.object().contains("routes")||doc.object().contains("schema"))return SubscriptionFormat::SchemaV3Json;
        return SubscriptionFormat::SingBoxJson;
    }
    return data.contains("://")?SubscriptionFormat::Base64List:SubscriptionFormat::Unknown;
}

bool SubscriptionParser::parse(const QByteArray& payload,SubscriptionDocument* out,QString* error){
    if(!out || payload.size()>4194304)return false;
    const auto data=unwrap(payload);
    SubscriptionDocument result;
    auto add=[&](QString uri,QString title={}){
        uri=uri.trimmed();
        if(uri.size()>16384 || !uri.contains("://") || result.routes.size()>=3000)return;
        if(!QStringList{"ss","vmess","vless","trojan"}.contains(uri.section("://",0,0).toLower()))return;
        if(uri.contains(QChar(u'\0')) || uri.contains('\n') || uri.contains('\r'))return;
        if(title.isEmpty())title=uri.section('#',1);
        if(uri.startsWith("ss://",Qt::CaseInsensitive))uri=ssLink(uri);
        if(uri.isEmpty())return;
        RouteProfile route;
        route.id=QString::number(result.routes.size()+1);
        route.title=title.left(256);
        route.rawUriOrJson=uri;
        result.routes.append(route);
    };
    if(data.startsWith('{') || data.startsWith('[')){
        auto doc=QJsonDocument::fromJson(data);
        auto items=doc.isArray()?doc.array():QJsonArray{doc.object()};
        auto item=[&](const QJsonValue& value,QString fallback={}){
            if(value.isString())return add(value.toString());
            const auto o=value.toObject();
            auto title=field(o,"name");
            if(title.isEmpty())title=field(o,"tag");
            add(fromObject(o),title.isEmpty()?fallback:title);
        };
        for(const auto& v:items){
            if(result.routes.size()>=3000)break;
            item(v);
            const auto o=v.toObject();
            const auto fallback=field(o,"remarks").left(256);
            for(auto key:{"outbounds","proxies","routes","servers","links"}){
                const auto nodes=o.value(key).toArray();
                for(const auto& node:nodes){
                    if(result.routes.size()>=3000)break;
                    item(node,fallback);
                }
            }
        }
    } else {
        for(qsizetype pos=0;pos<data.size() && result.routes.size()<3000;){
            auto end=data.indexOf('\n',pos);
            if(end<0)end=data.size();
            if(end-pos<=16384)add(QString::fromUtf8(data.mid(pos,end-pos)));
            pos=end+1;
        }
    }
    if(result.routes.isEmpty()){
        if(error)*error=QStringLiteral("No supported profiles");
        return false;
    }
    *out=std::move(result);
    return true;
}
}
