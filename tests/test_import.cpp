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
#include <QTcpServer>
#include <QUdpSocket>
#include <QNetworkDatagram>
#include <QSslCertificate>
#include <QSslConfiguration>

#include <QFile>
#include <QTemporaryDir>
#define CHECK_UP(v) do { if(!(v)){qCritical()<<"Import test failed at"<<__LINE__; std::exit(1);} } while(false)

static QString vpn(const QByteArray& json){
    auto compressed=qCompress(json);
    compressed[3]=0;
    return "vpn://"+QString::fromLatin1(compressed.toBase64(QByteArray::Base64UrlEncoding));
}

static void checkTransport(int port,const QString& cert){
    CHECK_UP(port>0 && port<=65535);
    const auto url=QString("https://127.0.0.1:%1").arg(port);
    auto fetch=[&](up::app::ApplicationController& client,const QString& path,const QString& expected,const QString& id="1"){
        QEventLoop loop;
        const auto connection=QObject::connect(&client,&up::app::ApplicationController::changed,&loop,[&](){
            if(!client.busy())loop.quit();
        });
        QTimer::singleShot(4000,&loop,&QEventLoop::quit);
        client.fetchGroup(url+path,id);
        if(client.busy())loop.exec();
        QObject::disconnect(connection);
        CHECK_UP(client.property("state").toString()==expected);
    };
    {
        up::app::ApplicationController untrusted;
        fetch(untrusted,"/unknown","feedTls");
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
    fetch(client,"/expired","feedDenied");
    fetch(client,"/limited","feedLimited");
    fetch(client,"/html","feedHtml");
    CHECK_UP(client.serversModel()->rowCount()==2);
    const auto feed=client.groupInfo("1");
    CHECK_UP(feed["title"]=="Test Feed" && feed["notice"]=="Safe text");
    CHECK_UP(feed["upload"].toInt()==100 && feed["download"].toInt()==300);
    CHECK_UP(feed["total"].toInt()==1000 && feed["suggestedHours"].toInt()==6);
    CHECK_UP(feed["expire"].toLongLong()==1804377600000LL);
    fetch(client,"/other","idle","2");
    CHECK_UP(client.nodeCount()==3);
    client.sortNames(true);
    client.search("demo");
    CHECK_UP(client.serversModel()->rowCount()==2);
    fetch(client,"/latency","idle","3");
    CHECK_UP(client.groupInfo("3")["count"].toInt()==10);
    QEventLoop probes;
    QSet<int> measured;
    auto c=QObject::connect(&client,&up::app::ApplicationController::measured,&probes,[&](int row,int ms){
        CHECK_UP(row>=2 && row<12 && ms>0);
        measured.insert(row);
        if(measured.size()==10)probes.quit();
    });
    QTimer::singleShot(4000,&probes,&QEventLoop::quit);
    client.probeGroup("3",2);
    if(measured.size()<10)probes.exec();
    CHECK_UP(measured.size()==10 && client.probingGroup().isEmpty());
    QObject::disconnect(c);
    CHECK_UP(client.removeGroup("3"));
    CHECK_UP(client.removeGroup("1") && client.nodeCount()==2);
    CHECK_UP(client.groupInfo("local")["count"].toInt()==1);
    CHECK_UP(client.removeNode(0) && client.nodeCount()==1);
    CHECK_UP(client.groupInfo("2")["count"].toInt()==0);
    CHECK_UP(client.removeGroup("2") && !client.removeNode(-1));
    CHECK_UP(client.groupInfo("local")["count"].toInt()==1);
}

int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    if(argc==4 && QString::fromLocal8Bit(argv[1])=="--local-https"){
        checkTransport(QString::fromLocal8Bit(argv[2]).toInt(),QString::fromLocal8Bit(argv[3]));
        return 0;
    }
    up::app::ApplicationController api;
    {
        up::app::ApplicationController extra;
        const QByteArray link="https://example.org/export?id=a";
        auto wrap=[](const QByteArray &uri){
            return "sub://"+QString::fromLatin1(uri.toBase64(QByteArray::Base64UrlEncoding|QByteArray::OmitTrailingEquals))+"#Test";
        };
        CHECK_UP(extra.subscriptionUrl(wrap(link))==QString::fromLatin1(link));
        CHECK_UP(extra.subscriptionUrl(wrap("http://example.org")).isEmpty());
        QTemporaryDir tmp;
        CHECK_UP(tmp.isValid());
        QFile file(tmp.filePath("profiles.jsonl"));
        const QUrl local=QUrl::fromLocalFile(file.fileName());
        CHECK_UP(file.open(QIODevice::WriteOnly));
        file.write("\xef\xbb\xbf");
        file.write(R"({"uri":"trojan://demo@example.org:443"}
{"add":"example.org","id":"demo","port":443,"tls":"tls","net":"tcp"}
)");
        file.close();
        const auto text=extra.readProfiles(local);
        CHECK_UP(text.startsWith("{"));
        extra.importProfiles(text,true);
        CHECK_UP(extra.nodeCount()==2);
        extra.forget();
        extra.importProfiles(text+"bad",true);
        CHECK_UP(extra.nodeCount()==0);
        CHECK_UP(extra.readProfiles(QUrl("https://example.org/list")).isEmpty());
#ifndef Q_OS_WIN
        CHECK_UP(file.link(tmp.filePath("link")));
        CHECK_UP(extra.readProfiles(QUrl::fromLocalFile(tmp.filePath("link"))).isEmpty());
#endif
        CHECK_UP(file.resize(4194305) && extra.readProfiles(local).isEmpty());
        CHECK_UP(file.open(QIODevice::WriteOnly|QIODevice::Truncate));
        file.write("\xff");
        file.close();
        CHECK_UP(extra.readProfiles(local).isEmpty());
        extra.importProfiles(R"({"version":1,"servers":[{"server":"example.org","server_port":8443,"method":"aes-256-gcm","password":"demo","remarks":"SIP008"}]})",true);
        CHECK_UP(extra.nodeCount()==1);
        extra.forget();
        const QString key=QString::fromLatin1(QByteArray(16,'x').toBase64());
        const QString method="ss://2022-blake3-aes-128-gcm:";
        extra.importProfiles(method+"bad@example.org:443",false);
        CHECK_UP(extra.nodeCount()==0);
        extra.importProfiles(method+key+"@example.org:443",false);
        CHECK_UP(extra.nodeCount()==1);
        extra.forget();
        for(const QString opt:QStringList{"verify=false","insecureSkipVerify=1","tls_verify=0"}){
            extra.importProfiles("trojan://demo@example.org:443?"+opt,false);
            CHECK_UP(extra.nodeCount()==0);
        }
        extra.importProfiles("trojan%3A%2F%2Fdemo%40example.org%3A443",false);
        CHECK_UP(extra.nodeCount()==1);
    }
    CHECK_UP(api.subscriptionHost("https://example.org:443/key?token=demo")=="example.org:443");
    CHECK_UP(api.subscriptionHost("https://pass@example.org/key").isEmpty());
    CHECK_UP(api.subscriptionHost("http://example.org").isEmpty());
    CHECK_UP(api.subscriptionHost("https://example.org:0/path").isEmpty());
    CHECK_UP(api.subscriptionHost("https://example.org/\nnext").isEmpty());
    for(const QString prefix:QStringList{"clash-verge://install-config?url=","v2rayn://install-config?url=","clash://install-config?url=","clashmeta://install-config?url=",
                   "hiddify://import/","happ://add/","v2rayng://install-config?url=","sing-box://import-remote-profile?url="}){
        CHECK_UP(api.subscriptionUrl(prefix+"https%3A%2F%2Fexample.org%2Fa%3Fv%3D1%26k%3D2")=="https://example.org/a?v=1&k=2");
        CHECK_UP(api.subscriptionUrl(prefix+"http%3A%2F%2Fexample.org%2Fa").isEmpty());
    }
    CHECK_UP(api.subscriptionUrl("happ://add/https://a.example/sub?p=1&v=2")=="https://a.example/sub?p=1&v=2");
    CHECK_UP(api.subscriptionUrl("clash://install-config?url=https://a.example&url=https://b.example").isEmpty());
    CHECK_UP(api.subscriptionUrl("happ://add/https://user:pass@example.org").isEmpty());
    api.importProfiles("trojan://abc@example.org:443?peer=server.example&network=websocket#First\r<hy2://abc@example.org#Second>\rshadowsocks://aes-128-gcm:secret@example.net:443#Third",false);
    CHECK_UP(api.nodeCount()==3 && api.firstTcp("local")==0);
    api.forget();
    api.importProfiles("vless://test@example.org:443?type=httpupgrade&security=TLS&serverName=example.org",false);
    CHECK_UP(api.nodeCount()==1);
    api.importProfiles("trojan://abc@example.org:443?peer=x&sni=y",false);
    CHECK_UP(api.nodeCount()==1);
    api.forget();
    QTcpServer listener;
    CHECK_UP(listener.listen(QHostAddress::LocalHost));
    api.importProfiles(QString("trojan://test@127.0.0.1:%1#Local").arg(listener.serverPort()),false);
    int delay=-1;
    QEventLoop loop;
    QObject::connect(&api,&up::app::ApplicationController::measured,&loop,[&](int row,int ms){
        if(row==0)delay=ms;
        loop.quit();
    });
    QTimer::singleShot(3000,&loop,&QEventLoop::quit);
    api.probe(0,2);
    if(delay==-1)loop.exec();
    CHECK_UP(delay>0);
    QObject::disconnect(&api,nullptr,&loop,nullptr);
    QUdpSocket responder;
    CHECK_UP(responder.bind(QHostAddress::LocalHost,0));
    QObject::connect(&responder,&QUdpSocket::readyRead,&loop,[&]{
        const auto packet=responder.receiveDatagram();
        const auto body=packet.data();
        CHECK_UP(body.size()==1200 && !body.contains("demo"));
        const auto reply=QByteArray::fromHex("c00000000008")+body.mid(15,8)+char(8)+body.mid(6,8)+QByteArray::fromHex("00000001");
        responder.writeDatagram(packet.makeReply(reply));
    });
    api.importProfiles(QString("hy2://demo@127.0.0.1:%1").arg(responder.localPort()),false);
    QSet<int> rows;
    auto result=QObject::connect(&api,&up::app::ApplicationController::measured,&loop,[&](int row,int ms){
        CHECK_UP(ms>0);
        rows.insert(row);
        if(rows.size()==2)loop.quit();
    });
    api.probeGroup("local",1);
    if(rows.size()!=2)loop.exec();
    CHECK_UP(rows.size()==2 && api.probingGroup().isEmpty());
    QObject::disconnect(result);
    api.probeGroup("local",2);
    api.probeGroup("local",2);
    CHECK_UP(api.probingGroup().isEmpty());
    api.forget();
    CHECK_UP(api.subscriptionUrl("<https://example.org/export>")=="https://example.org/export");
    CHECK_UP(api.subscriptionUrl("clashverge://install-config?url=https%3A%2F%2Fexample.org%2Fa")=="https://example.org/a");
    api.importProfiles("vmess://demo@example.org:443?security=tls&type=ws&path=%2Fx",false);
    CHECK_UP(api.nodeCount()==1);
    api.importProfiles("trojan://demo@example.org?network=WebSocket&server_name=test.example",false);
    CHECK_UP(api.nodeCount()==2);
    api.importProfiles(R"({"configs":[{"link":"trojan://a@example.org:443"},{"uri":"trojan://b@example.org:443"}]})",true);
    CHECK_UP(api.nodeCount()==4);
    api.importProfiles(R"({"outbounds":[{"protocol":"trojan","settings":{"servers":[{"address":"a.example.org","port":443,"password":"a"},{"address":"b.example.org","port":443,"password":"b"}]},"streamSettings":{"security":"tls"}}]})",true);
    CHECK_UP(api.nodeCount()==6);
    api.forget();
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
