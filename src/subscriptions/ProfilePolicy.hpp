#pragma once

#include <QJsonObject>
#include <QStringList>
#include <QSet>
#include <QString>
#include <QVariant>

namespace up::subscriptions {

inline bool validShadowsocks(const QString &method,const QString &password){
    if(password.isEmpty() || password.size()>4096 || password.contains(QChar(u'\0')))return false;
    if(QStringList{"aes-128-gcm","aes-256-gcm","chacha20-ietf-poly1305"}.contains(method))return true;
    if(!QStringList{"2022-blake3-aes-128-gcm","2022-blake3-aes-256-gcm","2022-blake3-chacha20-poly1305"}.contains(method))return false;
    const auto parts=password.split(':');
    if(parts.size()>8 || (method.contains("chacha20") && parts.size()>1))return false;
    const int size=method.contains("128")?16:32;
    for(const auto &part:parts){
        const auto bytes=QByteArray::fromBase64(part.toLatin1(),QByteArray::AbortOnBase64DecodingErrors);
        if(bytes.size()!=size || bytes.toBase64()!=part.toLatin1())return false;
    }
    return true;
}

inline QString optionKey(QString name){
    return name.remove('-').remove('_').toLower();
}

inline bool allowedOption(const QString& key,const QString& value){
    if(key.isEmpty())return false;
    if(key=="allowinsecure" || key=="insecure" || key=="skipcertverify" || key=="tlsinsecure" || key=="insecureskipverify" || key=="skipverify" || key=="skipcertificateverification")
        return value=="0" || value.compare("false",Qt::CaseInsensitive)==0;
    if(key=="verify" || key=="tlsverify" || key=="verifycert" || key=="verifycertificate")
        return value=="1" || value.compare("true",Qt::CaseInsensitive)==0;
    // Do not discard unsupported peer verification options
    return !key.startsWith("pinnedpeer") && !key.startsWith("pinsha") &&
           !key.startsWith("certificate") && !key.startsWith("verifypeer") &&
           key!="pin" && key!="pincert" && key!="disablesystemroot" && key!="extra";
}

inline bool allowedOptions(const QJsonObject& obj){
    QSet<QString> seen;
    for(auto it=obj.constBegin();it!=obj.constEnd();++it){
        const auto key=optionKey(it.key());
        if(seen.contains(key))return false;
        seen.insert(key);
        const auto& value=it.value();
        const auto text=value.isObject() || value.isArray()?QString():value.toVariant().toString();
        if(!allowedOption(key,text))return false;
    }
    return true;
}
}
