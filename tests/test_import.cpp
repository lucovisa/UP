#include "app/ApplicationController.hpp"
#include "app/AndroidProxy.hpp"
#include "subscriptions/SubscriptionParser.hpp"
#include <QCoreApplication>
#include <QDebug>
#include <QImage>
#include <QTemporaryDir>
#include <cstdlib>
#include <QEventLoop>
#include <QTimer>
#include <QSslCertificate>
#include <QSslConfiguration>

#define CHECK_UP(v) do { if(!(v)){qCritical()<<"Import test failed at"<<__LINE__; std::exit(1);} } while(false)

static QString vpn(const QByteArray& json){
    auto compressed=qCompress(json);
    compressed[3]=0;
    return "vpn://"+QString::fromLatin1(compressed.toBase64(QByteArray::Base64UrlEncoding));
}

static void checkTransport(int port,const QString& cert){
    CHECK_UP(port>0 && port<=65535);
    const auto url=QString("https://127.0.0.1:%1").arg(port);
    auto fetch=[&](up::app::ApplicationController& client,const QString& path,const QString& expected){
        QEventLoop loop;
        const auto connection=QObject::connect(&client,&up::app::ApplicationController::changed,&loop,[&](){
            if(!client.busy())loop.quit();
        });
        QTimer::singleShot(4000,&loop,&QEventLoop::quit);
        client.fetchSubscription(url+path);
        if(client.busy())loop.exec();
        QObject::disconnect(connection);
        CHECK_UP(client.property("state").toString()==expected);
    };
    {
        up::app::ApplicationController untrusted;
        fetch(untrusted,"/unknown","networkError");
        CHECK_UP(untrusted.serversModel()->rowCount()==0);
    }
    const auto certificates=QSslCertificate::fromPath(cert);
    CHECK_UP(certificates.size()==1);
    auto tls=QSslConfiguration::defaultConfiguration();
    tls.setCaCertificates(certificates);
    QSslConfiguration::setDefaultConfiguration(tls);
    up::app::ApplicationController client;
    fetch(client,"/ok#local","idle");
    CHECK_UP(client.serversModel()->rowCount()==1);
    client.importProfiles("trojan://demo@example.org:443#Local",false);
    fetch(client,"/same","idle");
    fetch(client,"/cross","networkError");
    fetch(client,"/long","networkError");
    CHECK_UP(client.serversModel()->rowCount()==2);
}

int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    if(argc==4 && QString::fromLocal8Bit(argv[1])=="--local-https"){
        checkTransport(QString::fromLocal8Bit(argv[2]).toInt(),QString::fromLocal8Bit(argv[3]));
        return 0;
    }
    up::app::ApplicationController api;
    CHECK_UP(api.subscriptionHost("https://example.org:443/key?token=demo")=="example.org:443");
    CHECK_UP(api.subscriptionHost("https://pass@example.org/key").isEmpty());
    CHECK_UP(api.subscriptionHost("http://example.org").isEmpty());
    CHECK_UP(api.subscriptionHost("https://example.org:0/path").isEmpty());
    CHECK_UP(api.subscriptionHost("https://example.org/\nnext").isEmpty());
    CHECK_UP(api.sessionPassword().size()==32);
    CHECK_UP(api.sessionPassword()!=up::app::ApplicationController().sessionPassword());
    auto state=[&](){return api.property("state").toString();};
    auto count=[&](){return api.serversModel()->rowCount();};
    api.importProfiles(vpn(R"({"api_config":{"service_type":"amnezia-free","service_protocol":"awg"},"auth_data":{"api_key":"example"}})"),false);
    CHECK_UP(state()=="amneziaFree" && count()==0);
    api.importProfiles("vpn://AAAA_bad",false);
    CHECK_UP(state()=="invalidVpn" && count()==0);
    api.importProfiles(vpn(QByteArray(1048577,'a')),false);
    CHECK_UP(state()=="invalidVpn");
    api.importProfiles(vpn(R"({"containers":[{"container":"amnezia-xray","xray":{"last_config":{"config":{"outbounds":[{"protocol":"trojan","settings":{"address":"example.org","password":"test","port":443},"streamSettings":{"security":"tls"}}]}}}}]})"),false);
    CHECK_UP(count()==1 && state()=="idle");
    api.importProfiles("hy2://pass@example.org:443?sni=example.org#Test\n\nss://aes-128-gcm:secret@example.net:443",false);
    CHECK_UP(count()==3);
    api.importProfiles("hy2://pass@example.org:443?sni=example.org#Test",false);
    CHECK_UP(state()=="duplicate" && count()==3);
    api.importProfiles("hysteria2://secret@example.org:443?insecure=1",false);
    CHECK_UP(state()=="empty" && count()==3);
    api.importProfiles("trojan://demo@example.org:443?sni=invalid%0D%0Ahost",false);
    CHECK_UP(state()=="empty" && count()==3);
    api.importProfiles("ss://aes-128-gcm:secret%0A@example.net:443",false);
    CHECK_UP(state()=="empty" && count()==3);
    for(const auto& option:QStringList{"skip_cert_verify=yes","allow-Insecure=1","insecure=",
                                       "pinnedPeerCertificatePublicKeySha256=test","sni=host&SNI=other"}){
        api.importProfiles("trojan://demo@example.org:443?"+option,false);
        CHECK_UP(state()=="empty" && count()==3);
    }
    api.importProfiles(R"({"type":"trojan","server":"example.org","server_port":443,"password":"demo","tls":{"enabled":true,"allow_Insecure":"yes"}})",true);
    CHECK_UP(state()=="empty" && count()==3);
    api.importProfiles("https://example.org/token",false);
    CHECK_UP(state()=="empty" && count()==3);
    api.importProfiles("vless://test@example.org:443?security=tls",true);
    CHECK_UP(state()=="badJson" && count()==3);
    api.importProfiles(R"({"outbounds":[{"type":"direct"}],"inbounds":[{"listen":"0.0.0.0"}]})",true);
    CHECK_UP(state()=="empty" && count()==3);
    api.forget();
    CHECK_UP(count()==0);
    for(const QString protocol:QStringList{"ss","trojan","vmess","vless","hy2"}){
        QVariantMap fields{{"protocol",protocol},{"secret","test@example:pass"},{"port",443},
                           {"host","example.org"},{"cipher","aes-128-gcm"},{"name","Example"}};
        auto link=api.serverLink(fields);
        CHECK_UP(!link.isEmpty());
        api.importProfiles(link,false);
        CHECK_UP(state()=="idle" && count()==1);
        CHECK_UP(api.firstProfile().value("title").toString()=="Example");
        const auto config=up::app::androidConfig(link,10808);
        CHECK_UP(!config.isEmpty());
        const auto guarded=up::app::androidConfig(link,10808,api.sessionPassword());
        const auto in=QJsonDocument::fromJson(guarded).object()["inbounds"].toArray().first().toObject();
        CHECK_UP(in["settings"].toObject()["auth"].toString()=="password");
        CHECK_UP(in["settings"].toObject()["accounts"].toArray().first().toObject()["pass"].toString()==api.sessionPassword());
        CHECK_UP(!config.contains(api.sessionPassword().toLatin1()));
        api.forget();
        api.importProfiles(QString::fromUtf8(config),true);
        CHECK_UP(state()=="idle" && count()==1);
        api.forget();
    }
    api.importProfiles("hysteria2://test@demo.example:443",false);
    CHECK_UP(state()=="idle" && count()==1);
    api.forget();
    QTemporaryDir tmp;
    CHECK_UP(tmp.isValid());
    QImage blank(200,200,QImage::Format_RGB32);
    blank.fill(Qt::white);
    auto path=tmp.filePath("blank.png");
    CHECK_UP(blank.save(path));
    CHECK_UP(api.readQr(QUrl::fromLocalFile(path)).isEmpty());
    CHECK_UP(api.readQr(QUrl("https://example.org/qr.png")).isEmpty());
    if(argc==2){
        const auto decoded=api.readQr(QUrl::fromLocalFile(argv[1]));
        CHECK_UP(decoded=="trojan://demo@example.org:443#Test");
        api.importProfiles(decoded,false);
        CHECK_UP(count()==1);
    }
    qInfo()<<"Local imports and rejected profiles passed";
}
