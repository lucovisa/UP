#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace up::subscriptions {

struct RouteProfile {
    QString id;
    QString title;
    QString transportHint;
    QString rawUriOrJson;
    QJsonObject rawObject;
    QString groupId;
};

struct SubscriptionDocument {
    int schemaVersion = 3;
    QString title;
    QList<RouteProfile> routes;
    QByteArray rawSingBoxConfig;
    QByteArray rawXrayConfig;
};

class SchemaV3Document {
public:
    static bool parseJson(const QByteArray& payload,
                          SubscriptionDocument* outDoc,
                          QString* errorOut = nullptr);
};

}