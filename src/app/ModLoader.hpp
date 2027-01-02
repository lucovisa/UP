#pragma once

#include <QFileSystemWatcher>
#include <QTimer>
#include <QVariantMap>

namespace up::app {

class ModLoader final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(QVariantMap values READ values NOTIFY changed)
    Q_PROPERTY(QString warning READ warning NOTIFY changed)

public:
    ModLoader(QString root, QString settings, QObject *parent = nullptr);
    QVariantList entries() const { return m_entries; }
    QVariantMap values() const { return m_values; }
    QString warning() const { return m_warning; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setEnabled(const QString &id, bool enabled);

signals:
    void changed();

private:
    QString m_root;
    QString m_settings;
    QVariantList m_entries;
    QVariantMap m_values;
    QString m_warning;
    QFileSystemWatcher m_watch;
    QTimer m_timer;
};

}
