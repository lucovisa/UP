#include "subscriptions/SubscriptionParser.hpp"
#include <QtTest>

class SubscriptionTest : public QObject {
    Q_OBJECT
private slots:
    void acceptsLists(){
        const QByteArray first="trojan://abc@example.org:443#One";
        const QByteArray second="vless://uuid@example.org:443?security=tls#Two";
        const QByteArray plain=first+"\r\n"+second+"\n";
        for(const auto& input:{plain,plain.toBase64(),plain.toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals)}){
            up::subscriptions::SubscriptionDocument doc;
            QVERIFY(up::subscriptions::SubscriptionParser::parse(input,&doc,nullptr));
            QCOMPARE(doc.routes.size(),2);
            QCOMPARE(doc.routes.at(0).rawUriOrJson.toUtf8(),first);
            QCOMPARE(doc.routes.at(1).title,QStringLiteral("Two"));
        }
    }
};
QTEST_GUILESS_MAIN(SubscriptionTest)
#include "test_subscriptions.moc"
