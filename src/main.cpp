#include "app/ApplicationController.hpp"
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QDebug>
#include <QPalette>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QLocale>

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
        if (dir.dirName() == QStringLiteral("bin")) {
            QDir dataDir = dir;
            if (dataDir.cdUp() && dataDir.dirName() == QStringLiteral("data") &&
                (dataDir.exists(QStringLiteral("plugins")) || dataDir.exists(QStringLiteral("lib")))) {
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

    const QStringList requiredDirs{cacheDir, configDir, storeDir, stateDir, tmpDir};
    for (const QString& path : requiredDirs) {
        if (!QDir().mkpath(path) || !QFileInfo(path).isWritable()) {
            qCritical() << "Cannot create writable portable directory:" << path;
            return false;
        }
    }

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
    if (!setupPortableEnvironment(resolvePortableBaseDir(argc, argv))) {
        return 2;
    }
#endif

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("UP"));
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
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir);
    QSettings preferences;
    if (!preferences.contains(QStringLiteral("Appearance/theme")))
        preferences.setValue(QStringLiteral("Appearance/theme"), QStringLiteral("auto"));
    if (!preferences.contains(QStringLiteral("Appearance/language")))
        preferences.setValue(QStringLiteral("Appearance/language"), QStringLiteral("auto"));
    if (preferences.value(QStringLiteral("Appearance/theme")).toString() == QStringLiteral("system"))
        preferences.setValue(QStringLiteral("Appearance/theme"), QStringLiteral("auto"));
    if (preferences.value(QStringLiteral("Appearance/language")).toString() == QStringLiteral("system"))
        preferences.setValue(QStringLiteral("Appearance/language"), QStringLiteral("auto"));
    preferences.sync();
    // Prefer the platform's explicit color-scheme hint. If the desktop does not
    // expose one, keep the product's safe default: dark, never accidental light.
    const Qt::ColorScheme systemScheme = app.styleHints()->colorScheme();
    const bool systemPrefersDark = systemScheme != Qt::ColorScheme::Light;
    const QString systemLanguageName = QLocale::system().name();
    app.setWindowIcon(QIcon(QStringLiteral(":/up.png")));

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    up::app::ApplicationController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("upApp"), &controller);
    engine.rootContext()->setContextProperty(QStringLiteral("systemPrefersDark"), systemPrefersDark);
    engine.rootContext()->setContextProperty(QStringLiteral("systemLanguageName"), systemLanguageName);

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
