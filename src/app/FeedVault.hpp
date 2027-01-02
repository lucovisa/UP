#pragma once
#include <QObject>
#include <QByteArray>

namespace up::app {
class FeedVault final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool present READ present NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
public:
    explicit FeedVault(const QString &path,QObject *parent=nullptr);
    ~FeedVault() override;
    bool present() const;
    bool ready() const { return !key.isEmpty(); }
    Q_INVOKABLE bool create(const QString &password,const QString &json);
    Q_INVOKABLE QString unlock(const QString &password);
    Q_INVOKABLE bool save(const QString &json);
    Q_INVOKABLE void lock();
signals:
    void changed();
private:
    QByteArray readFile() const;
    bool writeFile(const QString &json);
    QString file;
    QByteArray key,salt,previous;
};
}
