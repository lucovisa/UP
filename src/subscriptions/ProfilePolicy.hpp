#pragma once

#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QVariant>

namespace up::subscriptions {

inline QString optionKey(QString name){
    return name.remove('-').remove('_').toLower();
}

inline bool allowedOption(const QString& key,const QString& value){
    if(key.isEmpty())return false;
    if(key=="allowinsecure" || key=="insecure" || key=="skipcertverify" || key=="tlsinsecure")
        return value=="0" || value.compare("false",Qt::CaseInsensitive)==0;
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
