#include "Amnezia.hpp"
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <zlib.h>

namespace up::subscriptions {
namespace {
QByteArray unpack(QByteArray raw, qsizetype& budget){
    if(raw.isEmpty() || raw.size()>524288 || budget<=0)return {};
    raw=QByteArray::fromBase64(raw.replace('-','+').replace('_','/'),QByteArray::AbortOnBase64DecodingErrors);
    if(raw.startsWith('{')){
        if(raw.size()>budget)return {};
        budget-=raw.size();
        return raw;
    }
    if(raw.size()<7)return {};
    // The four byte prefix is only a size hint
    z_stream stream{};
    stream.next_in=reinterpret_cast<Bytef*>(raw.data()+4);
    stream.avail_in=static_cast<uInt>(raw.size()-4);
    if(inflateInit(&stream)!=Z_OK)return {};
    QByteArray result;
    char chunk[8192];
    int code;
    do{
        stream.next_out=reinterpret_cast<Bytef*>(chunk);
        stream.avail_out=sizeof(chunk);
        code=inflate(&stream,Z_NO_FLUSH);
        const auto count=qsizetype(sizeof(chunk)-stream.avail_out);
        budget-=count;
        if(budget<0 || result.size()+count>1048576){
            inflateEnd(&stream);
            return {};
        }
        result.append(chunk,count);
    }while(code==Z_OK);
    const bool ok=code==Z_STREAM_END && !stream.avail_in;
    inflateEnd(&stream);
    return ok?result:QByteArray();
}

QJsonObject object(const QJsonValue& value){
    if(value.isString()) return QJsonDocument::fromJson(value.toString().toUtf8()).object();
    return value.toObject();
}
}

QJsonArray amneziaProfiles(const QString& uri, qsizetype& budget, QString& issue){
    const auto raw=unpack(uri.mid(6).section('#',0,0).trimmed().toLatin1(),budget);
    const auto root=QJsonDocument::fromJson(raw).object();
    QJsonArray profiles;
    if(root.isEmpty()){issue="invalidVpn";return profiles;}
    const auto api=root.value("api_config").toObject();
    if(root.contains("api_config") || root.contains("auth_data")){
        issue=api.value("service_type").toString()=="amnezia-free" &&
              api.value("service_protocol").toString()=="awg"?"amneziaFree":"amneziaService";
        return profiles;
    }
    auto append=[&](const QJsonValue& v){
        if(v.isString() && !v.toString().trimmed().startsWith('{')){
            const auto link=v.toString().trimmed();
            if(link.contains("://") && !link.startsWith("vpn://",Qt::CaseInsensitive))profiles.append(link);
            return;
        }
        const auto cfg=object(v);
        if(cfg.contains("outbounds") || cfg.contains("protocol") || cfg.contains("uri"))profiles.append(cfg);
    };
    append(root);
    append(root.value("config"));
    const auto containers=root.value("containers").toArray();
    for(const auto& item:containers){
        const auto group=item.toObject();
        const auto type=group.value("container").toString();
        if(type=="amnezia-xray"){
            const auto x=group.value("xray").toObject();
            const auto last=x.value("last_config");
            append(last);
            append(object(last).value("config"));
            append(x.value("config"));
        }else if(type=="amnezia-shadowsocks"){
            const auto ss=group.value("shadowsocks").toObject();
            auto config=object(ss.value("last_config"));
            if(config.contains("config"))config=object(config.value("config"));
            if(config.isEmpty() || config.contains("plugin"))continue;
            config.insert("type","shadowsocks");
            if(!config.contains("server"))config.insert("server",root.value("hostName"));
            if(!config.contains("server_port"))config.insert("server_port",config.take("port"));
            profiles.append(config);
        }else if(type=="amnezia-awg" || type=="amnezia-awg2")issue="amneziaAwg";
    }
    if(profiles.isEmpty() && issue.isEmpty())issue="amneziaUnsupported";
    return profiles;
}
}
