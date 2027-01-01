#include "subscriptions/SubscriptionParser.hpp"
#include <QtTest>
#include "app/AndroidProxy.hpp"

class SubscriptionTest : public QObject {
    Q_OBJECT
private slots:
    void jsonFeeds(){
        using namespace up::subscriptions;
        SubscriptionDocument doc;
        const QByteArray data=R"([
            {"outbounds":[{"protocol":"trojan","settings":{"servers":[{"address":"example.org","port":443,"password":"pw"}]},"streamSettings":{"security":"tls"}}]},
            {"outbounds":[{"type":"vless","server":"example.org","server_port":443,"uuid":"test","tls":{"enabled":true},"transport":{"type":"ws","path":"/test"}}]},
            {"proxies":[{"type":"trojan","server":"example.org","port":"443","password":"example","name":"Server"}]},
            {"routes":[{"name":"One","uri":"trojan://abc@example.org:443"}]},
            {"outbounds":[{"type":"direct"}],"inbounds":[{"listen":"0.0.0.0"}]}
        ])";
        for(const auto& payload:{data,data.toBase64()}){
            QVERIFY(SubscriptionParser::parse(payload,&doc));
            QCOMPARE(doc.routes.size(),4);
            QCOMPARE(doc.routes[2].title,QStringLiteral("Server"));
            for(auto route:doc.routes){
                auto config=up::app::androidConfig(route.rawUriOrJson,10808);
                QVERIFY(!config.isEmpty());
                QVERIFY(config.contains("127.0.0.1"));
                QVERIFY(!config.contains("0.0.0.0"));
                QVERIFY(!up::app::flatAndroidConfig(config).isEmpty());
            }
        }
    }
    void shadowsocks(){
        using namespace up::subscriptions;
        SubscriptionDocument doc;
        QByteArray credentials="aes-128-gcm:pass:word";
        const QByteArray modern="ss://"+credentials.toBase64()+"@example.org:443#First";
        const QByteArray legacy="ss://"+(credentials+"@example.org:443").toBase64();
        for(const auto& link:{modern,legacy}){
            QVERIFY(SubscriptionParser::parse(link,&doc));
            auto config=up::app::androidConfig(doc.routes.first().rawUriOrJson,10808);
            QVERIFY(config.contains("pass:word"));
        }
        QVERIFY(!SubscriptionParser::parse("ss://rc4:a@example.org:80",&doc));
        QVERIFY(!SubscriptionParser::parse("ss://aes-128-gcm:a@example.org:80/?plugin=x",&doc));
    }
    void rejectUnsafe(){
        using namespace up::subscriptions;
        SubscriptionDocument doc;
        QVERIFY(!SubscriptionParser::parse(R"({"proxies":[{"server":"example.org","port":443,"type":"trojan","password":"test","skip-cert-verify":true}]})",&doc));
        QVERIFY(!SubscriptionParser::parse(R"({"outbounds":[{"type":"direct"}]})",&doc));
        QVERIFY(!SubscriptionParser::parse(QByteArray(4194305,'x'),&doc));
    }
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
