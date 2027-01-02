#include "../src/app/FeedVault.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <sys/stat.h>

static void check(bool ok,const char *label){
    if(!ok)qFatal("%s",label);
}

int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    QTemporaryDir dir;
    check(dir.isValid(),"temporary folder");
    const auto path=dir.filePath("subscriptions.upv");
    const auto pass=QStringLiteral("test passphrase 01");
    const auto payload=QStringLiteral(R"([{"url":"https://example.org/secret123","name":"Name"}])");
    using up::app::FeedVault;
    FeedVault first(path),second(path);
    check(!first.create("short",payload) && !first.present(),"short password");
    check(first.create(pass,payload) && first.ready(),"create");
    check(!second.create(pass,"[]"),"no overwrite");
    struct stat st{};
    check(!stat(QFile::encodeName(path),&st) && (st.st_mode&0777)==0600,"private permissions");
    QFile file(path);
    check(file.open(QIODevice::ReadOnly),"read");
    auto data=file.readAll();
    file.close();
    check(!data.contains("secret123") && !data.contains(pass.toUtf8()),"no plaintext");
    check(second.unlock(pass+"1").isEmpty() && !second.ready(),"wrong password");
    check(second.unlock(pass)==payload,"round trip");
    check(first.save(payload),"fresh nonce");
    check(file.open(QIODevice::ReadOnly) && file.readAll()!=data,"fresh ciphertext");
    file.close();
    check(!second.save("[]"),"stale writer");
    first.lock();
    check(!first.ready() && !first.save(payload),"locked");
    check(first.unlock(pass)==payload,"reopen");
    first.lock();
    data[data.size()-1]^=1;
    check(file.open(QIODevice::WriteOnly) && file.write(data)==data.size(),"modify tag");
    file.close();
    check(first.unlock(pass).isEmpty() && !first.ready(),"reject invalid tag");
    const auto alias=dir.filePath("alias.upv");
    check(QFile::link(path,alias),"create link");
    FeedVault linked(alias);
    check(linked.present() && !linked.create(pass,payload) && linked.unlock(pass).isEmpty(),"reject linked file");
    qInfo("Vault tests passed");
}
