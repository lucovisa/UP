#pragma once

#include "subscriptions/SchemaV3Document.hpp"

#include <QAbstractListModel>
#include <QList>
#include <QString>

namespace up::ui {

struct ServerItem {
    QString id;
    QString title;
    QString transportHint;
    QString rawUriOrJson;
    int latencyMs = -1;
    QString groupId;
};

class ServerListModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        TransportHintRole,
        GroupRole,
        LatencyMsRole
    };

    explicit ServerListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setFromSubscription(const up::subscriptions::SubscriptionDocument& doc);
    void updateLatency(const QString& id, int latencyMs);
    QString rawAt(int row) const;
    QList<ServerItem> items() const;

private:
    QList<ServerItem> m_items;
};

}