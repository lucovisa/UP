#include "Amnezia.hpp"
#include "ProfilePolicy.hpp"
#include "subscriptions/SubscriptionParser.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>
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
    if(data.size()>4194304)return {};
    data=data.trimmed();
    if(data.startsWith("\xef\xbb\xbf")) data.remove(0,3);
    data=data.trimmed();
    if(!data.startsWith('{') && !data.startsWith('[') && !data.contains("://")){
        auto plain=decode(data).trimmed();
        if(plain.startsWith("\xef\xbb\xbf"))plain.remove(0,3);
        plain=plain.trimmed();
        if(plain.startsWith("proxies:") || plain.contains("\nproxies:"))return plain;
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
QString canonicalLink(const QString& uri){
    const auto scheme=uri.section("://",0,0).toLower();
    const bool directVm=scheme=="vmess" && uri.section('#',0,0).contains('@');
    if(!directVm && scheme!="trojan" && scheme!="vless" && scheme!="hy2")return uri;
    QUrl link(uri);
    if(!link.isValid() || link.host().isEmpty())return {};
    bool changed=false;
    if(link.port()==-1){link.setPort(443);changed=true;}
    const QUrlQuery original(link);
    if(original.queryItems().size()>64)return {};
    QUrlQuery converted;
    for(const auto& item:original.queryItems(QUrl::FullyEncoded)){
        auto key=item.first;
        auto value=item.second;
        const auto normalized=optionKey(key);
        if(normalized=="peer" || normalized=="servername" || normalized=="sni")key="sni";
        if(normalized=="allowinsecure")key="allowInsecure";
        if(scheme!="hy2"){
            static const QMap<QString,QString> aliases{
                {"network","type"},{"net","type"},{"type","type"},{"publickey","pbk"},
                {"shortid","sid"},{"fingerprint","fp"},{"servicename","serviceName"},
                {"spiderx","spx"},{"security","security"},{"tls","security"},{"alpn","alpn"},
                {"pbk","pbk"},{"sid","sid"},{"flow","flow"},{"fp","fp"},{"host","host"},
                {"path","path"},{"encryption","encryption"},{"authority","authority"}
            };
            key=aliases.value(normalized,key);
            if(key=="type"){
                value=value.toLower();
                if(value=="websocket")value="ws";
                if(value=="splithttp")value="xhttp";
            }
            if(key=="security"){
                value=value.toLower();
                if(value=="true" || value=="1")value="tls";
            }
        }
        changed|=item.first!=key || item.second!=value;
        converted.addQueryItem(key,value);
    }
    if(directVm){
        if(!link.password().isEmpty() || link.userName().isEmpty())return {};
        Obj vm{{"add",link.host()},{"port",link.port()},{"id",link.userName(QUrl::FullyDecoded)}};
        QSet<QString> seen;
        for(const auto& item:converted.queryItems(QUrl::FullyDecoded)){
            auto key=item.first;
            if(key=="type")key="net";
            if(key=="security")key="tls";
            if(!QStringList{"net","tls","sni","fp","alpn","path","host","serviceName","authority","mode","scy"}.contains(key)
               || seen.contains(key))return {};
            seen.insert(key);
            vm.insert(key,item.second);
        }
        if(field(vm,"tls")!="tls")return {};
        if(vm.contains("serviceName"))vm.insert("path",vm.value("serviceName"));
        return "vmess://"+b64(QString::fromUtf8(QJsonDocument(vm).toJson(QJsonDocument::Compact)));
    }
    if(!changed)return uri;
    link.setQuery(converted);
    return link.toString(QUrl::FullyEncoded);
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
    auto method=user.section(':',0,0);
    if(method=="chacha20-poly1305")method="chacha20-ietf-poly1305";
    const auto password=user.section(':',1);
    if(!validShadowsocks(method,password))return {};
    auto endpoint=body.mid(split+1);
    if(endpoint.endsWith('/'))endpoint.chop(1);
    if(endpoint.contains('/')||endpoint.contains('?')||endpoint.contains('#'))return {};
    return "ss://"+method+":"+encode(password)+"@"+endpoint;
}

// Import connection fields only
QString fromObject(const Obj& obj){
    if(!allowedOptions(obj))return {};
    for(const auto key:{"uri","link","url","rawUriOrJson"}){
        if(field(obj,key).contains("://"))return field(obj,key);
    }
    if(obj.contains("add") && obj.contains("id") && obj.contains("port") && field(obj,"tls")=="tls")
        return "vmess://"+b64(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
    const bool xray=obj.contains("protocol");
    const bool clash=obj.contains("cipher") || obj.contains("port");
    auto proto=field(obj,xray?"protocol":"type").toLower();
    if(proto.isEmpty() && obj.contains("server") && obj.contains("server_port") &&
       obj.contains("method") && obj.contains("password"))proto="ss";
    if(proto=="shadowsocks")proto="ss";
    if(proto=="hysteria2" || proto=="hy2" || (proto=="hysteria" && xray)){
        const auto peer=xray?obj.value("settings").toObject():obj;
        const auto stream=obj.value("streamSettings").toObject();
        const auto tls=xray?stream.value("tlsSettings").toObject():obj.value("tls").toObject();
        const auto hy=stream.value("hysteriaSettings").toObject();
        if(obj.contains("obfs") || obj.contains("ports") || obj.contains("server_ports") ||
           obj.contains("detour") || obj.contains("dialer-proxy") || obj.contains("proxySettings") ||
           stream.contains("sockopt") || !allowedOptions(tls) || obj.contains("fingerprint"))return {};
        if(xray && (field(stream,"security")!="tls" || field(stream,"network")!="hysteria" ||
           field(hy,"version")!="2" || field(peer,"version")!="2"))return {};
        if(!xray && !clash && !enabled(tls,"enabled"))return {};
        QUrl server;
        server.setHost(field(peer,xray?"address":"server"));
        server.setPort(field(peer,xray||clash?"port":"server_port").toInt());
        auto auth=xray?field(hy,"auth"):field(obj,"password");
        auto sni=clash&&!xray?field(obj,"sni"):field(tls,xray?"serverName":"server_name");
        if(server.host().isEmpty() || server.port()<1 || auth.isEmpty())return {};
        return "hy2://"+encode(auth)+"@"+server.authority(QUrl::FullyEncoded)+(sni.isEmpty()?QString():"?sni="+encode(sni));
    }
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
       (proto=="vless" && user.contains("encryption") && !user.value("encryption").isString()))return {};
    if(proto=="ss"){
        if(enabled(tls,"enabled") || enabled(obj,"tls") || !transport.isEmpty() ||
           (!field(stream,"security").isEmpty() && field(stream,"security")!="none"))return {};
        const auto method=field(peer,clash&&!xray?"cipher":"method");
        return "ss://"+b64(method+":"+secret)+"@"+endpoint;
    }
    auto net=field(xray?stream:clash?obj:transport,(!xray&&!clash)?"type":"network");
    if(net.isEmpty())net="tcp";
    if(net=="websocket")net="ws";
    if(net=="splithttp")net="xhttp";
    auto reality=clash?obj.value("reality-opts").toObject():tls.value("reality").toObject();
    auto security=field(stream,"security");
    if(!xray){
        if(!enabled(tls,"enabled") && !enabled(obj,"tls") && !(clash && proto=="trojan" && !obj.contains("tls")))return {};
        security=(enabled(reality,"enabled") || (clash && !reality.isEmpty()))?"reality":"tls";
    } else tls=stream.value(security+"Settings").toObject();
    if((security!="tls" && security!="reality") || !allowedOptions(tls))return {};
    auto sni=field(tls,xray?"serverName":"server_name");
    auto fp=field(tls,"fingerprint");
    if(!xray)fp=clash?field(obj,"client-fingerprint"):field(tls.value("utls").toObject(),"fingerprint");
    if(clash && !xray)sni=field(obj,obj.contains("servername")?"servername":"sni");
    if(xray)transport=stream.value(net+"Settings").toObject();
    else if(clash)transport=obj.value(net+"-opts").toObject();
    if(net=="xhttp" && transport.isEmpty())transport=stream.value("splithttpSettings").toObject();
    const auto alpnValue=(clash && !xray?obj:tls).value("alpn");
    QString alpn=alpnValue.toString();
    if(alpnValue.isArray()){
        QStringList items;
        for(const auto& value:alpnValue.toArray()){
            if(!value.isString())return {};
            items.append(value.toString());
        }
        alpn=items.join(',');
    }
    if(transport.contains("extra") || transport.contains("downloadSettings"))return {};
    auto path=field(transport,"path");
    auto header=field(transport,"host");
    if(header.isEmpty())header=field(transport.value("headers").toObject(),"Host");
    if(net=="grpc")path=field(transport,xray?"serviceName":clash?"grpc-service-name":"service_name");
    if(proto=="vmess"){
        if(security!="tls")return {};
        Obj vm{{"add",host},{"port",port},{"id",secret},{"net",net},{"tls",security},{"sni",sni},
               {"host",header},{"path",path},{"fp",fp},{"alpn",alpn},{"authority",field(transport,"authority")}};
        return "vmess://"+b64(QString::fromUtf8(QJsonDocument(vm).toJson(QJsonDocument::Compact)));
    }
    QStringList params;
    auto put=[&](QString key,QString value){if(!value.isEmpty())params.append(key+"="+encode(value));};
    put("security",security);put("type",net);put("sni",sni);put("fp",fp);
    if(proto=="vless")put("encryption",field(user,"encryption"));
    if(security=="tls")put("alpn",alpn);
    if(net=="grpc"){
        put("authority",field(transport,"authority"));
        if(enabled(transport,"multiMode"))put("mode","multi");
    }
    put("host",header);put("flow",field(user,"flow"));
    put(net=="grpc"?"serviceName":"path",path);
    if(net=="xhttp")put("mode",field(transport,"mode"));
    if(security=="reality"){
        auto key=xray?field(tls,"publicKey"):field(reality,clash?"public-key":"public_key");
        if(xray && key.isEmpty())key=field(tls,"password");
        if(key.isEmpty())return {};
        put("pbk",key);
        if(xray)put("spx",field(tls,"spiderX"));
        put("sid",xray?field(tls,"shortId"):field(reality,clash?"short-id":"short_id"));
    }
    return proto+"://"+encode(secret)+"@"+endpoint+"?"+params.join('&');
}
}

QByteArray SubscriptionParser::unpack(const QByteArray& data){
    return unwrap(data);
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
    if(!out || payload.size()>4194304 || payload.contains('\0'))return false;
    auto data=unwrap(payload);
    data.replace("\r\n","\n").replace('\r','\n');
    QString issue;
    qsizetype budget=4194304;
    SubscriptionDocument result;
    auto add=[&](QString uri,QString title={}){
        uri=uri.trimmed();
        if(uri.startsWith('<') && uri.endsWith('>'))uri=uri.mid(1,uri.size()-2).trimmed();
        if(uri.startsWith("ss%3a%2f%2f",Qt::CaseInsensitive) || uri.startsWith("trojan%3a%2f%2f",Qt::CaseInsensitive)
            || uri.startsWith("vless%3a%2f%2f",Qt::CaseInsensitive) || uri.startsWith("vmess%3a%2f%2f",Qt::CaseInsensitive)
            || uri.startsWith("hy2%3a%2f%2f",Qt::CaseInsensitive))uri=QUrl::fromPercentEncoding(uri.toUtf8());
        if(uri.startsWith("hysteria2://",Qt::CaseInsensitive))uri="hy2://"+uri.mid(12);
        if(uri.startsWith("shadowsocks://",Qt::CaseInsensitive))uri="ss://"+uri.mid(14);
        if(uri.startsWith("vmess://",Qt::CaseInsensitive) && !uri.section('#',0,0).contains('@')){
            const auto body=uri.mid(8).section('#',0,0);
            if(body.contains('%'))uri="vmess://"+QUrl::fromPercentEncoding(body.toUtf8())+(uri.contains('#')?"#"+uri.section('#',1):"");
        }
        if(uri.size()>16384 || !uri.contains("://") || result.routes.size()>=3000)return;
        if(!QStringList{"ss","vmess","vless","trojan","hy2"}.contains(uri.section("://",0,0).toLower()))return;
        if(uri.contains(QChar(u'\0')) || uri.contains('\n') || uri.contains('\r'))return;
        if(title.isEmpty())title=uri.section('#',1);
        if(uri.startsWith("ss://",Qt::CaseInsensitive))uri=ssLink(uri);
        uri=canonicalLink(uri);
        if(uri.isEmpty())return;
        RouteProfile route;
        route.id=QString::number(result.routes.size()+1);
        route.title=title.left(256);
        route.rawUriOrJson=uri;
        result.routes.append(route);
    };
    auto consume=[&](const QJsonArray& items){
        auto item=[&](const QJsonValue& value,QString fallback={}){
            if(value.isString())return add(value.toString());
            const auto o=value.toObject();
            auto title=field(o,"name");
            if(title.isEmpty())title=field(o,"remarks");
            if(title.isEmpty())title=field(o,"tag");
            if(title.isEmpty())title=fallback;
            const auto settings=o.value("settings").toObject();
            for(auto key:{"vnext","servers"}){
                const auto peers=settings.value(key).toArray();
                if(peers.isEmpty())continue;
                for(const auto& peer:peers){
                    if(!peer.isObject() || result.routes.size()>=3000)break;
                    auto one=settings;
                    one.insert(key,QJsonArray{peer});
                    auto route=o;
                    route.insert("settings",one);
                    add(fromObject(route),title);
                }
                return;
            }
            add(fromObject(o),title);
        };
        for(const auto& v:items){
            if(result.routes.size()>=3000)break;
            item(v);
            const auto o=v.toObject();
            const auto fallback=field(o,"remarks").left(256);
            for(auto key:{"outbounds","proxies","routes","servers","links","configs","data","profiles"}){
                const auto nodes=o.value(key).toArray();
                for(const auto& node:nodes){
                    if(result.routes.size()>=3000)break;
                    item(node,fallback);
                }
            }
        }
    };
    if(!data.isValidUtf8())return false;
    if(data.startsWith('{') || data.startsWith('[')){
        const auto doc=QJsonDocument::fromJson(data);
        if(doc.isNull()){
            QJsonArray rows;
            for(qsizetype pos=0;pos<data.size();){
                auto end=data.indexOf('\n',pos);
                if(end<0)end=data.size();
                const auto line=data.mid(pos,end-pos).trimmed();
                pos=end+1;
                if(line.isEmpty())continue;
                const auto record=QJsonDocument::fromJson(line);
                if(!record.isObject() || rows.size()>=3000)return false;
                rows.append(record.object());
            }
            consume(rows);
        }else consume(doc.isArray()?doc.array():QJsonArray{doc.object()});
    }else{
        int wrappers=0;
        for(qsizetype pos=0;pos<data.size() && result.routes.size()<3000;){
            auto end=data.indexOf('\n',pos);
            if(end<0)end=data.size();
            const auto line=QByteArrayView(data).sliced(pos,end-pos).trimmed();
            if(line.first(qMin(qsizetype(6),line.size())).compare("vpn://",Qt::CaseInsensitive)==0){
                if(++wrappers>32 || budget<=0)break;
                consume(amneziaProfiles(QString::fromUtf8(line),budget,issue));
            }else if(line.size()<=16384)add(QString::fromUtf8(line));
            pos=end+1;
        }
    }
    if(result.routes.isEmpty()){
        if(error)*error=issue.isEmpty()?QStringLiteral("empty"):issue;
        return false;
    }
    *out=std::move(result);
    return true;
}
}
