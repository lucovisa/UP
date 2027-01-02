#pragma once
#include <QJsonArray>
#include <QString>

namespace up::subscriptions {
QJsonArray amneziaProfiles(const QString& uri, qsizetype& budget, QString& issue);
}
