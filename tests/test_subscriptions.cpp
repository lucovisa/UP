#include "subscriptions/SubscriptionParser.hpp"
#include "app/AndroidProxy.hpp"
#include <QCoreApplication>
#include <QDebug>
#include <cstdlib>

#define UP_CHECK(condition) do { if (!(condition)) { \
    qCritical() << __func__ << __LINE__ << #condition; \
    std::exit(EXIT_FAILURE); \
} } while (false)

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
        UP_CHECK(SubscriptionParser::parse(payload,&doc));
        UP_CHECK(doc.routes.size() == 4);
        UP_CHECK(doc.routes[2].title == QStringLiteral("Server"));
        for(auto route:doc.routes){
            auto config=up::app::androidConfig(route.rawUriOrJson,10808);
            UP_CHECK(!config.isEmpty());
            UP_CHECK(config.contains("127.0.0.1"));
            UP_CHECK(!config.contains("0.0.0.0"));
            UP_CHECK(!up::app::flatAndroidConfig(config).isEmpty());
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
        UP_CHECK(SubscriptionParser::parse(link,&doc));
        auto config=up::app::androidConfig(doc.routes.first().rawUriOrJson,10808);
        const auto flat=QJsonDocument::fromJson(up::app::flatAndroidConfig(config)).object();
        const auto outputs=flat.value("outbounds").toArray();
        UP_CHECK(outputs.size()==1);
        const auto ss=outputs.first().toObject();
        UP_CHECK(ss.value("protocol").toString()=="shadowsocks");
        const auto settings=ss.value("settings").toObject();
        UP_CHECK(!settings.contains("servers"));
        UP_CHECK(settings.value("method").toString()=="aes-128-gcm");
        UP_CHECK(settings.value("address").toString()=="example.org");
        UP_CHECK(settings.value("port").toInt()==443);
        UP_CHECK(settings.value("password").toString()=="pass:word");
    }
    UP_CHECK(!SubscriptionParser::parse("ss://rc4:a@example.org:80",&doc));
    UP_CHECK(!SubscriptionParser::parse("ss://aes-128-gcm:a@example.org:80/?plugin=x",&doc));
}
void rejectUnsafe(){
    using namespace up::subscriptions;
    SubscriptionDocument doc;
    UP_CHECK(!SubscriptionParser::parse(R"({"proxies":[{"server":"example.org","port":443,"type":"trojan","password":"test","skip-cert-verify":true}]})",&doc));
    UP_CHECK(!SubscriptionParser::parse(R"({"outbounds":[{"type":"direct"}]})",&doc));
    UP_CHECK(!SubscriptionParser::parse(QByteArray(4194305,'x'),&doc));
}
void acceptsLists(){
    const QByteArray first="trojan://abc@example.org:443#One";
    const QByteArray second="vless://uuid@example.org:443?security=tls#Two";
    const QByteArray plain=first+"\r\n"+second+"\n";
    for(const auto& input:{plain,plain.toBase64(),plain.toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals)}){
        up::subscriptions::SubscriptionDocument doc;
        UP_CHECK(up::subscriptions::SubscriptionParser::parse(input,&doc,nullptr));
        UP_CHECK(doc.routes.size() == 2);
        UP_CHECK(doc.routes.at(0).rawUriOrJson.toUtf8() == first);
        UP_CHECK(doc.routes.at(1).title == QStringLiteral("Two"));
    }
}

int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    jsonFeeds();
    shadowsocks();
    rejectUnsafe();
    acceptsLists();
    return EXIT_SUCCESS;
}
