#include "subscriptions/SubscriptionParser.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

namespace up::subscriptions {

namespace {

// Поддержка стандартного и url safe base64 без привязки к схемам ссылок
QByteArray decodeBase64Flexible(const QByteArray& input) {
    QByteArray normalized = input.trimmed();
    normalized.replace('-', '+');
    normalized.replace('_', '/');
    const int rem = normalized.size() % 4;
    if (rem != 0) {
        normalized.append(QByteArray(4 - rem, '='));
    }
    return QByteArray::fromBase64(normalized);
}

}

SubscriptionFormat SubscriptionParser::detectFormat(const QByteArray& rawPayload) {
    const QByteArray trimmed = rawPayload.trimmed();
    if (trimmed.startsWith('{')) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(trimmed, &err);
        if (err.error == QJsonParseError::NoError && doc.isObject()) {
            const QJsonObject obj = doc.object();
            if (obj.contains(QStringLiteral("routes")) || obj.contains(QStringLiteral("schema"))) {
                return SubscriptionFormat::SchemaV3Json;
            }
            if (obj.contains(QStringLiteral("outbounds"))) {
                return SubscriptionFormat::SingBoxJson;
            }
        }
        return SubscriptionFormat::Unknown;
    }

    const QByteArray decoded = trimmed.contains("://") ? QByteArray{} : decodeBase64Flexible(trimmed);
    if (!decoded.isEmpty() && (decoded.contains("://") || decoded.contains('\n'))) {
        return SubscriptionFormat::Base64List;
    }
    if (trimmed.contains("://")) {
        return SubscriptionFormat::Base64List;
    }
    return SubscriptionFormat::Unknown;
}

bool SubscriptionParser::parse(const QByteArray& rawPayload,
                               SubscriptionDocument* outDoc,
                               QString* errorOut) {
    if (!outDoc) {
        return false;
    }

    const SubscriptionFormat fmt = detectFormat(rawPayload);
    if (fmt == SubscriptionFormat::SchemaV3Json) {
        return SchemaV3Document::parseJson(rawPayload, outDoc, errorOut);
    }

    if (fmt == SubscriptionFormat::SingBoxJson) {
        SubscriptionDocument doc;
        doc.schemaVersion = 3;
        doc.rawSingBoxConfig = rawPayload.trimmed();
        *outDoc = doc;
        return true;
    }

    if (fmt == SubscriptionFormat::Base64List) {
        const QByteArray trimmed = rawPayload.trimmed();
        QByteArray decoded = trimmed.contains("://") ? QByteArray{} : decodeBase64Flexible(trimmed);
        const QString text = (!decoded.isEmpty() && decoded.contains("://"))
                                 ? QString::fromUtf8(decoded)
                                 : QString::fromUtf8(trimmed);

        SubscriptionDocument doc;
        doc.schemaVersion = 3;
        const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        int idx = 0;
        for (const QString& line : lines) {
            const QString entry = line.trimmed();
            if (entry.isEmpty()) {
                continue;
            }
            RouteProfile profile;
            profile.id = QString::number(++idx);
            profile.title = entry.section(QLatin1Char('#'), 1);
            profile.rawUriOrJson = entry;
            doc.routes.append(profile);
        }
        *outDoc = doc;
        return true;
    }

    if (errorOut) *errorOut = QStringLiteral("Неизвестный формат подписки");
    return false;
}

}