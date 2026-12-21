#include "subscriptions/SchemaV3Document.hpp"

#include <QtTest>

class TestSchemaV3 : public QObject {
    Q_OBJECT

private slots:
    void parsesRawConfigsWithoutHardcodingProtocols() {
        const QByteArray payload = R"({
            "schema": 3,
            "title": "Test",
            "routes": [{"id": "r1", "name": "Node 1", "label": "JSON"}],
            "xray_config": {"log": {"loglevel": "warning"}},
            "singbox_config": {"log": {"level": "warn"}}
        })";

        up::subscriptions::SubscriptionDocument doc;
        QString err;
        QVERIFY(up::subscriptions::SchemaV3Document::parseJson(payload, &doc, &err));
        QCOMPARE(doc.schemaVersion, 3);
        QCOMPARE(doc.routes.size(), 1);
        QVERIFY(!doc.rawXrayConfig.isEmpty());
        QVERIFY(!doc.rawSingBoxConfig.isEmpty());
    }
};

QTEST_MAIN(TestSchemaV3)
#include "test_schema_v3.moc"