#include "ApplicationController.hpp"
#include <QBuffer>
#ifndef Q_OS_ANDROID
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <QClipboard>
#include <QGuiApplication>
#include <QUrlQuery>
#include "subscriptions/ProfilePolicy.hpp"
#include <QRegularExpression>
#include <QFileInfo>
#include <QImageReader>
#include <QUrl>
#include <QJsonObject>
#include <QJsonDocument>
#include <memory>
#include <cstring>
#include <quirc.h>

namespace up::app {
QString ApplicationController::readQr(const QUrl& file) const{
    if(busy() || isConnected() || checkingIp())return {};
    QString path;
    if(file.isLocalFile() && file.host().isEmpty()){
        path=file.toLocalFile();
        const QFileInfo info(path);
        if(!info.isFile() || info.isSymLink() || !info.isAbsolute())return {};
    }
#ifdef Q_OS_ANDROID
    else if(file.scheme()=="content")path=file.toString();
#endif
    else return {};
    constexpr int limit=8*1024*1024;
    QFile source(path);
    if(!source.open(QIODevice::ReadOnly))return {};
    auto bytes=source.read(limit+1);
    if(bytes.size()>limit || (!bytes.startsWith("\x89PNG\r\n\x1a\n") && !bytes.startsWith("\xff\xd8\xff")))return {};
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer,bytes.startsWith("\x89PNG")?"png":"jpeg");
    reader.setAutoDetectImageFormat(false);
    const auto size=reader.size();
    if(size.width()<21 || size.height()<21 || size.width()>4096 || size.height()>4096 ||
       size.width()*size.height()>12000000)return {};
    const auto image=reader.read().convertToFormat(QImage::Format_Grayscale8);
    if(image.isNull() || image.size()!=size)return {};
    std::unique_ptr<quirc,decltype(&quirc_destroy)> scanner(quirc_new(),&quirc_destroy);
    if(!scanner || quirc_resize(scanner.get(),image.width(),image.height())!=0)return {};
    auto *pixels=quirc_begin(scanner.get(),nullptr,nullptr);
    for(int y=0;y<image.height();++y)
        std::memcpy(pixels+y*image.width(),image.constScanLine(y),image.width());
    quirc_end(scanner.get());
    if(quirc_count(scanner.get())!=1)return {};
    quirc_code code{};
    quirc_data payload{};
    quirc_extract(scanner.get(),0,&code);
    if(quirc_decode(&code,&payload)!=QUIRC_SUCCESS){
        quirc_flip(&code);
        if(quirc_decode(&code,&payload)!=QUIRC_SUCCESS)return {};
    }
    const QByteArray text(reinterpret_cast<const char*>(payload.payload),payload.payload_len);
    if(!text.isValidUtf8() || text.contains('\0'))return {};
    return QString::fromUtf8(text).trimmed();
}

QString ApplicationController::readProfiles(const QUrl &file) const{
    if(busy() || isConnected() || checkingIp())return {};
    constexpr int limit=4194304;
    QFile source;
    if(file.isLocalFile() && file.host().isEmpty()){
        const QString path=file.toLocalFile();
        const QFileInfo info(path);
        if(!info.isAbsolute() || info.isSymLink() || !info.isFile() || info.size()>limit ||
           path.contains(QChar(u'\0')))return {};
#ifndef Q_OS_ANDROID
        const int fd=::open(QFile::encodeName(path),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
        if(fd<0)return {};
        if(!source.open(fd,QIODevice::ReadOnly,QFileDevice::AutoCloseHandle)){
            ::close(fd);
            return {};
        }
        struct stat st{};
        if(::fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<=0 || st.st_size>limit)return {};
#else
        source.setFileName(path);
        if(!source.open(QIODevice::ReadOnly))return {};
#endif
    }
#ifdef Q_OS_ANDROID
    else if(file.scheme()=="content"){
        source.setFileName(file.toString());
        if(!source.open(QIODevice::ReadOnly))return {};
    }
#endif
    else return {};
    auto bytes=source.read(limit+1);
    if(bytes.size()>limit || source.error()!=QFile::NoError || !bytes.isValidUtf8() || bytes.contains('\0'))return {};
    if(bytes.startsWith("\xef\xbb\xbf"))bytes.remove(0,3);
    return QString::fromUtf8(bytes).trimmed();
}

QString ApplicationController::pasteProfile() const{
    auto *clipboard=QGuiApplication::clipboard();
    const auto value=clipboard?clipboard->text().trimmed():QString();
    if(value.size()>4194304 || value.contains(QChar(u'\0')))return {};
    return value;
}

QString ApplicationController::subscriptionUrl(const QString& text) const{
    auto input=text.trimmed();
    if(input.startsWith('<') && input.endsWith('>'))input=input.mid(1,input.size()-2).trimmed();
    if(input.size()>16384 || input.contains(QRegularExpression(R"([\x00-\x1f\x7f])")))return {};
    const auto decode=[](const QString& value){return QUrl::fromPercentEncoding(value.toUtf8());};
    static const QRegularExpression prefix(R"(^(?:happ://add|hiddify://import|v2rayn[g]?://install-config|clash(?:meta|verge|-verge)?://install-config|sing-box://import-remote-profile)/(?![?]))",QRegularExpression::CaseInsensitiveOption);
    if(input.startsWith("sub://",Qt::CaseInsensitive)){
        auto value=input.mid(6).section('#',0,0).section('?',0,0).toLatin1();
        value=QByteArray::fromPercentEncoding(value).replace('-','+').replace('_','/');
        const auto bytes=QByteArray::fromBase64(value,QByteArray::AbortOnBase64DecodingErrors);
        if(!bytes.isValidUtf8())return {};
        input=QString::fromUtf8(bytes);
    }else if(prefix.match(input).hasMatch()){
        input=input.mid(input.indexOf('/',input.indexOf("://")+3)+1);
        if(!input.startsWith("https://",Qt::CaseInsensitive))input=decode(input);
    }else if(!input.startsWith("https://",Qt::CaseInsensitive)){
        const QUrl wrapper(input,QUrl::StrictMode);
        if(!wrapper.isValid() || !wrapper.userInfo().isEmpty() || wrapper.port()!=-1 ||
           (!wrapper.path().isEmpty() && wrapper.path()!="/"))return {};
        const auto key=wrapper.scheme()+"://"+wrapper.host();
        if(!QStringList{"clash://install-config","clashmeta://install-config","clashverge://install-config","sing-box://import-remote-profile",
                        "v2rayn://install-config","v2rayng://install-config","clash-verge://install-config","hiddify://import","happ://add"}.contains(key))return {};
        const auto values=QUrlQuery(wrapper).allQueryItemValues("url",QUrl::FullyDecoded);
        if(values.size()!=1)return {};
        input=values.first();
    }
    if(input.contains(QRegularExpression(R"([\x00-\x1f\x7f])")))return {};
    const QUrl url(input,QUrl::StrictMode);
    if(!url.isValid() || url.scheme()!="https" || url.host().isEmpty() || url.port()==0 ||
       url.authority(QUrl::FullyEncoded).contains('@') || input.contains('\\') ||
       input.contains(QRegularExpression("%(00|0d|0a)",QRegularExpression::CaseInsensitiveOption)))return {};
    return url.adjusted(QUrl::RemoveFragment).toString(QUrl::FullyEncoded);
}

QString ApplicationController::subscriptionHost(const QString& text) const{
    return QUrl(subscriptionUrl(text)).authority(QUrl::FullyEncoded|QUrl::RemoveUserInfo);
}

QString ApplicationController::serverLink(const QVariantMap& fields) const{
    const auto val=[&](const QString& name){return fields.value(name).toString().trimmed();};
    const auto protocol=val("protocol");
    const auto secret=fields.value("secret").toString();
    const auto port=val("port").toInt();
    QUrl address;
    address.setHost(val("host"));
    address.setPort(port);
    if(secret.isEmpty() || port<1 || port>65535 || address.host().isEmpty() ||
       secret.size()>4096 || secret.contains('\n') || secret.contains('\r') || secret.contains(QChar(u'\0')))return {};
    const auto encode=[](const QString& text){return QString::fromLatin1(QUrl::toPercentEncoding(text));};
    const auto endpoint=address.authority(QUrl::FullyEncoded);
    const auto sni=val("sni");
    const auto tag=val("name").isEmpty()?QString():"#"+encode(val("name"));
    if(protocol=="ss"){
        const auto cipher=val("cipher");
        if(!subscriptions::validShadowsocks(cipher,secret))return {};
        return "ss://"+cipher+":"+encode(secret)+"@"+endpoint+tag;
    }
    if(protocol=="vmess"){
        const QJsonObject data{{"add",address.host()},{"port",port},{"id",secret},{"net","tcp"},
                               {"tls","tls"},{"sni",sni},{"ps",val("name")}};
        return "vmess://"+QString::fromLatin1(QJsonDocument(data).toJson(QJsonDocument::Compact).toBase64());
    }
    if(!QStringList{"vless","trojan","hy2"}.contains(protocol))return {};
    auto uri=protocol+"://"+encode(secret)+"@"+endpoint;
    if(protocol!="hy2")uri+="?security=tls&type=tcp";
    if(!sni.isEmpty())uri+=(protocol=="hy2"?"?sni=":"&sni=")+encode(sni);
    return uri+tag;
}
}
