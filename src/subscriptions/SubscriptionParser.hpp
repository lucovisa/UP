#pragma once

#include "subscriptions/SchemaV3Document.hpp"

#include <QByteArray>
#include <QString>

namespace up::subscriptions {

enum class SubscriptionFormat {
    Unknown,
    SchemaV3Json,
    Base64List,
    SingBoxJson
};

class SubscriptionParser {
public:
    static QByteArray unpack(const QByteArray& data);
    static SubscriptionFormat detectFormat(const QByteArray& rawPayload);
    static bool parse(const QByteArray& rawPayload,
                      SubscriptionDocument* outDoc,
                      QString* errorOut = nullptr);
};

}