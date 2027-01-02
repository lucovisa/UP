#include "ui/ServerListModel.hpp"

namespace up::ui {

ServerListModel::ServerListModel(QObject* parent)
    : QAbstractListModel(parent) {}

int ServerListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_items.size());
}

QVariant ServerListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }

    const ServerItem& item = m_items.at(index.row());
    switch (role) {
    case IdRole:
        return item.id;
    case TitleRole:
        return item.title;
    case TransportHintRole:
        return item.transportHint;
    case GroupRole:
        return item.groupId;
    case LatencyMsRole:
        return item.latencyMs;
    default:
        return {};
    }
}

QHash<int, QByteArray> ServerListModel::roleNames() const {
    return {
        {IdRole, "serverId"},
        {TitleRole, "title"},
        {TransportHintRole, "transportHint"},
        {GroupRole,"groupId"},
        {LatencyMsRole, "latencyMs"}
    };
}

void ServerListModel::setFromSubscription(const up::subscriptions::SubscriptionDocument& doc) {
    beginResetModel();
    m_items.clear();
    m_items.reserve(doc.routes.size());

    int counter = 0;
    for (const auto& route : doc.routes) {
        ServerItem item;
        item.id = route.id.isEmpty() ? QString::number(++counter) : route.id;
        item.title = route.title.isEmpty() ? item.id : route.title;
        item.groupId=route.groupId;
        item.transportHint = route.transportHint;
        item.rawUriOrJson = route.rawUriOrJson;
        m_items.append(item);
    }
    endResetModel();
}

void ServerListModel::updateLatency(const QString& id, int latencyMs) {
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == id) {
            m_items[i].latencyMs = latencyMs;
            const QModelIndex idx = index(i, 0);
            emit dataChanged(idx, idx, {LatencyMsRole});
            return;
        }
    }
}

QString ServerListModel::rawAt(int row) const {
    if (row < 0 || row >= m_items.size()) {
        return {};
    }
    return m_items.at(row).rawUriOrJson;
}

QList<ServerItem> ServerListModel::items() const {
    return m_items;
}

}