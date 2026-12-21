#include "app/ApplicationController.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("UP"));
    app.setOrganizationName(QStringLiteral("UPProxy"));

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    up::app::ApplicationController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("upApp"), &controller);

    const QUrl mainUrl(QStringLiteral("qrc:/UP/src/ui/qml/Main.qml"));
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.load(mainUrl);
    return app.exec();
}