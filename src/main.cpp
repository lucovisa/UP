#include "app/ApplicationController.hpp"
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

namespace {
#if !defined(Q_OS_ANDROID)
QString resolvePortableBaseDir(int argc, char* argv[])
{
    const QByteArray appImageEnv = qgetenv("APPIMAGE");
    if (!appImageEnv.isEmpty()) {
        return QFileInfo(QString::fromLocal8Bit(appImageEnv)).absolutePath();
    }

    if (argc > 0 && argv[0] != nullptr) {
        const QFileInfo info(QString::fromLocal8Bit(argv[0]));
        QString canonical = info.canonicalFilePath();
        if (canonical.isEmpty()) {
            canonical = info.absoluteFilePath();
        }
        QDir dir(QFileInfo(canonical).absolutePath());
        if (dir.dirName() == QStringLiteral("bin") &&
            (dir.exists(QStringLiteral("../plugins")) || dir.exists(QStringLiteral("../lib")))) {
            dir.cdUp();
        }
        return dir.absolutePath();
    }
    return QDir::currentPath();
}

void setupPortableEnvironment(const QString& baseDir)
{
    const QFileInfo baseInfo(baseDir);
    if (!baseInfo.isWritable()) {
        return;
    }

    const QString dataRoot = QDir(baseDir).filePath(QStringLiteral("data"));
    const QString cacheDir = QDir(dataRoot).filePath(QStringLiteral("cache"));
    const QString configDir = QDir(dataRoot).filePath(QStringLiteral("config"));
    const QString storeDir = QDir(dataRoot).filePath(QStringLiteral("store"));
    const QString tmpDir = QDir(dataRoot).filePath(QStringLiteral("tmp"));

    QDir().mkpath(cacheDir);
    QDir().mkpath(configDir);
    QDir().mkpath(storeDir);
    QDir().mkpath(tmpDir);

    qputenv("XDG_CACHE_HOME", cacheDir.toLocal8Bit());
    qputenv("XDG_CONFIG_HOME", configDir.toLocal8Bit());
    qputenv("XDG_DATA_HOME", storeDir.toLocal8Bit());
    qputenv("TMPDIR", tmpDir.toLocal8Bit());
    qputenv("QML_DISK_CACHE_PATH", cacheDir.toLocal8Bit());

    const QString pluginsDir = QDir(baseDir).filePath(QStringLiteral("plugins"));
    if (QDir(pluginsDir).exists() && qEnvironmentVariableIsEmpty("QT_PLUGIN_PATH")) {
        qputenv("QT_PLUGIN_PATH", pluginsDir.toLocal8Bit());
    }

    const QString qmlDir = QDir(baseDir).filePath(QStringLiteral("qml"));
    if (QDir(qmlDir).exists()) {
        if (qEnvironmentVariableIsEmpty("QML_IMPORT_PATH")) {
            qputenv("QML_IMPORT_PATH", qmlDir.toLocal8Bit());
        }
        if (qEnvironmentVariableIsEmpty("QML2_IMPORT_PATH")) {
            qputenv("QML2_IMPORT_PATH", qmlDir.toLocal8Bit());
        }
    }
}
#endif
} // namespace

int main(int argc, char* argv[])
{
#if !defined(Q_OS_ANDROID)
    setupPortableEnvironment(resolvePortableBaseDir(argc, argv));
#endif

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("UP"));
    app.setOrganizationName(QStringLiteral("UP"));
    app.setWindowIcon(QIcon(QStringLiteral(":/up.png")));

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    up::app::ApplicationController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("upApp"), &controller);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

#if defined(Q_OS_ANDROID)
    engine.loadFromModule(QStringLiteral("UP"), QStringLiteral("MainAndroid"));
#else
    engine.loadFromModule(QStringLiteral("UP"), QStringLiteral("Main"));
#endif
    return app.exec();
}
