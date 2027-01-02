#include "FeedVault.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <fcntl.h>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>

namespace up::app {
namespace {
constexpr int saltSize=16,nonceSize=12,tagSize=16,maxBytes=2*1024*1024;
const QByteArray magic="UPFEED01";
using Cipher=std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)>;

void wipe(QByteArray &value){
    if(!value.isEmpty())OPENSSL_cleanse(value.data(),value.size());
    value.clear();
}

QByteArray randomBytes(int size){
    QByteArray out(size,Qt::Uninitialized);
    if(RAND_bytes(reinterpret_cast<unsigned char*>(out.data()),size)!=1)return {};
    return out;
}

QByteArray derive(const QString &password,const QByteArray &salt){
    if(password.size()<12 || password.size()>1024 || salt.size()!=saltSize)return {};
    QByteArray secret=password.toUtf8(),out(32,Qt::Uninitialized);
    const int ok=EVP_PBE_scrypt(secret.constData(),secret.size(),
        reinterpret_cast<const unsigned char*>(salt.constData()),salt.size(),
        65536,8,1,96ULL*1024*1024,reinterpret_cast<unsigned char*>(out.data()),out.size());
    wipe(secret);
    if(ok!=1)wipe(out);
    return out;
}

bool valid(const QByteArray &plain){
    if(plain.isEmpty() || plain.size()>maxBytes)return false;
    const auto doc=QJsonDocument::fromJson(plain);
    return doc.isArray() && doc.array().size()<=64;
}

QByteArray crypt(bool encrypt,const QByteArray &key,const QByteArray &header,const QByteArray &payload){
    const auto prefix=magic.size()+saltSize;
    if(key.size()!=32 || header.size()!=prefix+nonceSize || !header.startsWith(magic))return {};
    const auto size=payload.size()-(encrypt?0:tagSize);
    if(size<2 || size>maxBytes)return {};
    Cipher ctx(EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
    auto bytes=[](const QByteArray &b){return reinterpret_cast<const unsigned char*>(b.constData());};
    int used=0,tail=0;
    if(!ctx || EVP_CipherInit_ex(ctx.get(),EVP_aes_256_gcm(),nullptr,bytes(key),bytes(header)+prefix,encrypt)!=1 ||
       EVP_CipherUpdate(ctx.get(),nullptr,&used,bytes(header),int(header.size()))!=1)return {};
    if(!encrypt && EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_GCM_SET_TAG,tagSize,
                                      const_cast<char*>(payload.constData()+size))!=1)return {};
    QByteArray out(size+tagSize,Qt::Uninitialized);
    auto *dest=reinterpret_cast<unsigned char*>(out.data());
    if(EVP_CipherUpdate(ctx.get(),dest,&used,bytes(payload),int(size))!=1 ||
       EVP_CipherFinal_ex(ctx.get(),dest+used,&tail)!=1 || used+tail!=size ||
       (encrypt && EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_GCM_GET_TAG,tagSize,dest+size)!=1)){
        wipe(out);
        return {};
    }
    out.resize(size+(encrypt?tagSize:0));
    return out;
}
}

FeedVault::FeedVault(const QString &path,QObject *parent):QObject(parent),file(path){}
FeedVault::~FeedVault(){wipe(key);}

bool FeedVault::present() const{
    const QFileInfo info(file);
    return info.exists() || info.isSymLink();
}

QByteArray FeedVault::readFile() const{
    const int fd=::open(QFile::encodeName(file),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return {};
    QFile input;
    if(!input.open(fd,QIODevice::ReadOnly,QFileDevice::AutoCloseHandle)){
        ::close(fd);
        return {};
    }
    struct stat st{};
    if(::fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_uid!=::geteuid() || st.st_nlink!=1 ||
       (st.st_mode&0077) || st.st_size>maxBytes+64)return {};
    auto bytes=input.read(maxBytes+65);
    return bytes.size()==st.st_size?bytes:QByteArray();
}

bool FeedVault::writeFile(const QString &json){
    auto plain=json.toUtf8();
    if(!valid(plain)){wipe(plain);return false;}
    const auto header=magic+salt+randomBytes(nonceSize);
    const auto data=crypt(true,key,header,plain);
    wipe(plain);
    if(data.isEmpty())return false;
    QLockFile guard(file+".lock");
    if(!guard.tryLock(0))return false;
    if(previous.isEmpty()?present():readFile()!=previous)return false;
    QSaveFile out(file);
    out.setDirectWriteFallback(false);
    const auto next=header+data;
    if(!out.open(QIODevice::WriteOnly) || !out.setPermissions(QFile::ReadOwner|QFile::WriteOwner) ||
       out.write(next)!=next.size() || !out.commit())return false;
    previous=next;
    return true;
}

bool FeedVault::create(const QString &password,const QString &json){
    if(ready() || present())return false;
    salt=randomBytes(saltSize);
    key=derive(password,salt);
    if(!ready() || !writeFile(json)){lock();return false;}
    emit changed();
    return true;
}

QString FeedVault::unlock(const QString &password){
    if(ready())return {};
    const auto data=readFile();
    const auto offset=magic.size()+saltSize+nonceSize;
    if(!data.startsWith(magic) || data.size()<offset+tagSize+2)return {};
    salt=data.mid(magic.size(),saltSize);
    key=derive(password,salt);
    auto plain=crypt(false,key,data.left(offset),data.mid(offset));
    if(!valid(plain)){wipe(plain);lock();return {};}
    previous=data;
    const auto json=QString::fromUtf8(plain);
    wipe(plain);
    emit changed();
    return json;
}

bool FeedVault::save(const QString &json){
    return ready() && writeFile(json);
}

void FeedVault::lock(){
    wipe(key);
    salt.clear();
    previous.clear();
    emit changed();
}
}
