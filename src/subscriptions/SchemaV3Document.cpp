#include "subscriptions/SchemaV3Document.hpp"

#include <QJsonArray>
#include <QJsonDocument>

namespace up::subscriptions {

bool SchemaV3Document::parseJson(const QByteArray& payload,
                               SubscriptionDocument* outDoc,
                               QString* errorOut) {
    if (!outDoc) {
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = parseError.errorString();
        return false;
    }

    const QJsonObject root = doc.object();
    SubscriptionDocument result;
    result.schemaVersion = root.value(QStringLiteral("schema")).toInt(3);
    result.title = root.value(QStringLiteral("title")).toString();

    // Сырые конфиги ядер сохраняем без разбора полей протоколов
    if (root.contains(QStringLiteral("singbox_config"))) {
        const QJsonValue val = root.value(QStringLiteral("singbox_config"));
        if (val.isObject()) {
            result.rawSingBoxConfig = QJsonDocument(val.toObject()).toJson(QJsonDocument::Compact);
        } else if (val.isString()) {
            result.rawSingBoxConfig = val.toString().toUtf8();
        }
    }

    if (root.contains(QStringLiteral("xray_config"))) {
        const QJsonValue val = root.value(QStringLiteral("xray_config"));
        if (val.isObject()) {
            result.rawXrayConfig = QJsonDocument(val.toObject()).toJson(QJsonDocument::Compact);
        } else if (val.isString()) {
            result.rawXrayConfig = val.toString().toUtf8();
        }
    }

    const QJsonArray routes = root.value(QStringLiteral("routes")).toArray();
    for (const QJsonValue& item : routes) {
        if (!item.isObject()) {
            continue;
        }
        const QJsonObject obj = item.toObject();
        RouteProfile profile;
        profile.id = obj.value(QStringLiteral("id")).toString();
        profile.title = obj.value(QStringLiteral("name")).toString();
        profile.transportHint = obj.value(QStringLiteral("label")).toString();
        profile.rawUriOrJson = obj.value(QStringLiteral("uri")).toString();
        profile.rawObject = obj;
        result.routes.append(profile);
    }

    *outDoc = result;
    return true;
}

}