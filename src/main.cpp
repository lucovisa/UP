#include "app/ApplicationController.hpp"
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QFontDatabase>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QWindow>
#include <QUrl>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QSysInfo>
#include <QLocale>
#if !defined(Q_OS_ANDROID)
#include "app/ModLoader.hpp"
#include "app/FeedVault.hpp"
#include <QSaveFile>
#include <sys/stat.h>
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace {
#if !defined(Q_OS_ANDROID)
QString resolvePortableBaseDir(int argc, char* argv[])
{
    if (argc > 0 && argv[0] != nullptr) {
        const QFileInfo info(QString::fromLocal8Bit(argv[0]));
        QString canonical = info.canonicalFilePath();
        if (canonical.isEmpty()) {
            canonical = info.absoluteFilePath();
        }
        QDir dir(QFileInfo(canonical).absolutePath());
        if (dir.dirName() == QStringLiteral("bin")) {
            QDir dataDir = dir;
            if(!dataDir.cdUp())return dir.absolutePath();
            if(dataDir.dirName()=="app" && dataDir.exists("version.txt"))dataDir.cdUp();
            if (dataDir.dirName() == QStringLiteral("data") &&
                (dataDir.exists("app/plugins") || dataDir.exists("plugins") || dataDir.exists("lib"))) {
                dataDir.cdUp();
                return dataDir.absolutePath();
            }
            if (dir.exists(QStringLiteral("../plugins")) || dir.exists(QStringLiteral("../lib"))) {
                dir.cdUp();
            }
        }
        return dir.absolutePath();
    }
    return QDir::currentPath();
}

void retireLegacyIcon(const QString &baseDir)
{
    const auto path = QDir(baseDir).filePath("data/launcher-icon.png");
    const auto desktop = QDir(baseDir).filePath("UP.desktop");
    auto ownedFile = [](const QString &file) {
        struct stat sb{};
        return ::lstat(QFile::encodeName(file), &sb) == 0 && S_ISREG(sb.st_mode)
            && sb.st_nlink == 1 && sb.st_uid == geteuid() && !(sb.st_mode & 0022);
    };
    if (!ownedFile(desktop)) return;
    QFile entry(desktop);
    if (!entry.open(QIODevice::ReadOnly) || entry.size() > 32768) return;
    auto text = entry.readAll();
    entry.close();
    if (!text.startsWith("[Desktop Entry]\n") || !text.contains("\nName=UP\n")
        || text.count("\nIcon=") != 1) return;
    const auto start = text.indexOf("\nIcon=") + 6;
    const auto end = text.indexOf('\n', start);
    if (end < start) return;
    const auto icon = text.mid(start, end - start);
    if (icon.endsWith("/data/launcher-icon.png") || icon == "UP") {
        text.replace(start, end - start, "go-up-symbolic");
        QSaveFile out(desktop);
        if (!out.open(QIODevice::WriteOnly) || out.write(text) != text.size()
            || !out.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)
            || !out.commit()) return;
    } else if (icon != "go-up-symbolic") return;

    if (!ownedFile(path)) return;
    QFile previous(path);
    QFile embedded(":/up.png");
    if (previous.open(QIODevice::ReadOnly) && embedded.open(QIODevice::ReadOnly)
        && previous.size() == embedded.size() && previous.readAll() == embedded.readAll())
        previous.remove();
}

bool setupPortableEnvironment(const QString& baseDir)
{
    const QFileInfo baseInfo(baseDir);
    if (!baseInfo.exists() || !baseInfo.isDir() || !baseInfo.isWritable()) {
        qCritical() << "UP portable directory is not writable:" << baseDir;
        return false;
    }

    const QString dataRoot = QDir(baseDir).filePath(QStringLiteral("data"));
    const QString cacheDir = QDir(baseDir).filePath(QStringLiteral("cache"));
    const QString configDir = QDir(dataRoot).filePath(QStringLiteral("config"));
    const QString storeDir = QDir(dataRoot).filePath(QStringLiteral("store"));
    const QString stateDir = QDir(dataRoot).filePath(QStringLiteral("state"));
    const QString tmpDir = QDir(dataRoot).filePath(QStringLiteral("tmp"));

    const auto prefDir=QDir(configDir).filePath("UP");
    const auto homeDir=QDir(dataRoot).filePath("home");
    const QStringList requiredDirs{dataRoot, cacheDir, configDir, prefDir, storeDir, stateDir, tmpDir,homeDir};
    for (const QString& path : requiredDirs) {
        if (QFileInfo(path).isSymLink() || !QDir().mkpath(path) || !QFileInfo(path).isWritable() ||
            QFileInfo(path).ownerId()!=geteuid()) {
            qCritical() << "Cannot create writable portable directory:" << path;
            return false;
        }
    }

    for(const auto& name:{"UP.conf","UP.ini"}){
        const auto path=QDir(prefDir).filePath(name);
        struct stat st{};
        if(::lstat(QFile::encodeName(path).constData(),&st)==0){
            if(!S_ISREG(st.st_mode) || st.st_nlink!=1 || st.st_uid!=geteuid())return false;
            if(!QFile::setPermissions(path,QFileDevice::ReadOwner|QFileDevice::WriteOwner))return false;
        }
    }
    if(!qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("XAUTHORITY"))
        qputenv("XAUTHORITY",QFile::encodeName(QDir::home().filePath(".Xauthority")));
    qputenv("HOME",homeDir.toLocal8Bit());
    qputenv("XDG_CACHE_HOME", cacheDir.toLocal8Bit());
    qputenv("XDG_CONFIG_HOME", configDir.toLocal8Bit());
    qputenv("XDG_DATA_HOME", storeDir.toLocal8Bit());
    qputenv("XDG_STATE_HOME", stateDir.toLocal8Bit());
    qputenv("TMPDIR", tmpDir.toLocal8Bit());
    qputenv("QML_DISK_CACHE_PATH", cacheDir.toLocal8Bit());

    const QString runtimeDir = QDir(baseDir).filePath(QStringLiteral("data"));
    const QString pluginsDir = QDir(runtimeDir).filePath(QStringLiteral("plugins"));
    if (QDir(pluginsDir).exists() && qEnvironmentVariableIsEmpty("QT_PLUGIN_PATH")) {
        qputenv("QT_PLUGIN_PATH", pluginsDir.toLocal8Bit());
    }

    const QString qmlDir = QDir(runtimeDir).filePath(QStringLiteral("qml"));
    if (QDir(qmlDir).exists()) {
        if (qEnvironmentVariableIsEmpty("QML_IMPORT_PATH")) {
            qputenv("QML_IMPORT_PATH", qmlDir.toLocal8Bit());
        }
        if (qEnvironmentVariableIsEmpty("QML2_IMPORT_PATH")) {
            qputenv("QML2_IMPORT_PATH", qmlDir.toLocal8Bit());
        }
    }
    return true;
}
#endif
} // namespace

int main(int argc, char* argv[])
{
#if !defined(Q_OS_ANDROID)
    ::umask(0077);
    const struct rlimit zero{0,0};
    ::setrlimit(RLIMIT_CORE,&zero);
    qunsetenv("SSLKEYLOGFILE");
    qunsetenv("QT_SSL_KEYLOG");
    if (!setupPortableEnvironment(resolvePortableBaseDir(argc, argv))) {
        return 2;
    }
#endif

    QGuiApplication app(argc, argv);
    if(QFile::exists(":/NotoColorEmoji.ttf"))QFontDatabase::addApplicationFont(":/NotoColorEmoji.ttf");
    app.setApplicationName(QStringLiteral("UP"));
    QFile versionFile(":/version.txt");
    if(!versionFile.open(QIODevice::ReadOnly))return 4;
    app.setApplicationVersion(QString::fromUtf8(versionFile.readAll()).trimmed());
    app.setOrganizationName(QStringLiteral("UP"));
    app.setApplicationDisplayName(QStringLiteral("UP"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
#if !defined(Q_OS_ANDROID)
    const QString settingsDir = QDir(resolvePortableBaseDir(argc, argv)).filePath(QStringLiteral("data/config"));
#else
    const QString settingsDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
#endif
    if (!QDir().mkpath(settingsDir)) {
        qCritical() << "Cannot create settings directory:" << settingsDir;
        return 2;
    }
    const QString file = QDir(settingsDir).filePath("UP/UP.conf");
    QSettings preferences(file, QSettings::IniFormat);
    QSettings old(QDir(settingsDir).filePath("UP/UP.ini"), QSettings::IniFormat);
    for(const auto& key : {"Appearance/theme","Appearance/language"}){
        auto value = preferences.value(key,old.value(key,"auto")).toString();
        preferences.setValue(key,value=="system" ? QStringLiteral("auto") : value);
    }
    // Fill missing keys before Qt loads a partial settings group
    const QVariantMap appearanceDefaults{{"subscriptionUrl",""},{"subscriptionName",""},{"savedFeeds",""},
                                         {"conceal",false}};
    for(auto it=appearanceDefaults.cbegin();it!=appearanceDefaults.cend();++it){
        const auto key="Appearance/"+it.key();
        if(!preferences.contains(key))preferences.setValue(key,it.value());
    }
#ifndef Q_OS_ANDROID
    if (preferences.value("Appearance/launcherIcon", false).toBool())
        retireLegacyIcon(resolvePortableBaseDir(argc, argv));
#endif
    preferences.remove("Appearance/launcherIcon");
    preferences.sync();
    if(preferences.status()!=QSettings::NoError) return 2;
    QVariantMap catalogs;
    const auto load = [&](const QDir& dir){
        for(const auto& name:dir.entryList({"*.json"}, QDir::Files|QDir::NoSymLinks)){
            QFile input(dir.filePath(name));
            if(input.size()>262144 || !input.open(QIODevice::ReadOnly)) continue;
            const auto code=QFileInfo(name).completeBaseName().toLower();
            auto dict=catalogs.value(code).toMap();
            auto obj=QJsonDocument::fromJson(input.readAll()).object();
            for(auto i=obj.begin();i!=obj.end();++i)
                if(i.value().isString()) dict.insert(i.key(),i.value().toString());
            if(!dict.isEmpty() && code!="auto") catalogs.insert(code,dict);
        }
    };
    load(QDir(":/languages"));
#ifndef Q_OS_ANDROID
    load(QDir(resolvePortableBaseDir(argc,argv)+"/data/languages"));
    app.setDesktopFileName("UP");
#endif
    QIcon logo(":/up.png");
    if(logo.pixmap(32).isNull()) return 3;
    app.setWindowIcon(logo);
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    up::app::ApplicationController controller;

#ifndef Q_OS_ANDROID
    up::app::FeedVault vault(QDir(settingsDir).filePath("UP/subscriptions.upv"));
    up::app::ModLoader mods(QDir(resolvePortableBaseDir(argc, argv)).filePath("data/mods"), file);
#endif
    QQmlApplicationEngine engine;
#ifndef Q_OS_ANDROID
    engine.rootContext()->setContextProperty("upMods", &mods);
    engine.rootContext()->setContextProperty("upVault", &vault);
#endif
    engine.rootContext()->setContextProperty(QStringLiteral("upApp"), &controller);
    engine.rootContext()->setContextProperty("configFile",QUrl::fromLocalFile(file));
    QFile license(":/LICENSES/Xray-core-MPL-2.0.txt");
    if(!license.open(QIODevice::ReadOnly)) return 4;
    QFile qrLicense(":/third_party/quirc/LICENSE");
    if(!qrLicense.open(QIODevice::ReadOnly))return 4;
    engine.rootContext()->setContextProperty("upLicense",QString::fromUtf8(license.readAll())+
        "\n\nquirc 1.2   /   https://github.com/dlbeer/quirc\n"+QString::fromUtf8(qrLicense.readAll()));
#ifdef Q_OS_ANDROID
    const auto systemName=QStringLiteral("Android");
#else
    const auto systemName=QStringLiteral("Linux");
#endif
    const auto os=QSysInfo::prettyProductName();
    const auto device=os.contains(systemName,Qt::CaseInsensitive)?os:systemName+"  "+os;
    engine.rootContext()->setContextProperty("upDevice",device);
    engine.rootContext()->setContextProperty("upKernel",QSysInfo::kernelType()+" "+QSysInfo::kernelVersion());
    engine.rootContext()->setContextProperty("upArch",QSysInfo::currentCpuArchitecture());
    engine.rootContext()->setContextProperty("translations",catalogs);
    engine.rootContext()->setContextProperty("systemLanguageName",QLocale::system().name());
    engine.rootContext()->setContextProperty("platformHints",app.styleHints());
    QFile emojiLicense(":/emoji-license.txt");
    if(emojiLicense.open(QFile::ReadOnly)){
        const auto notices=engine.rootContext()->contextProperty("upLicense").toString();
        engine.rootContext()->setContextProperty("upLicense",notices+"\n\nNoto Color Emoji\n"+QString::fromUtf8(emojiLicense.readAll()));
    }
    QObject::connect(&engine,&QQmlApplicationEngine::objectCreated,&app,[logo](QObject* obj,const QUrl&){
        if(auto *window=qobject_cast<QWindow*>(obj)) window->setIcon(logo);
    });

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

#if defined(Q_OS_ANDROID)
    engine.load(QUrl("qrc:/src/ui/qml/MainAndroid.qml"));
#else
    engine.load(QUrl("qrc:/src/ui/qml/Main.qml"));
#endif
#if !defined(Q_OS_ANDROID)
    if(!engine.rootObjects().isEmpty()){
        const auto marker=QDir(resolvePortableBaseDir(argc,argv)).filePath("data/state/up-trial/starting");
        QFile trial(marker);
        if(trial.open(QIODevice::ReadOnly) && trial.read(129)==app.applicationVersion().toUtf8())
            trial.remove();
    }
#endif
    return app.exec();
}
