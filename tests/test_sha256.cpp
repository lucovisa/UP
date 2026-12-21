#include "core/Sha256Verifier.hpp"

#include <QTemporaryFile>
#include <QtTest>

class TestSha256 : public QObject {
    Q_OBJECT

private slots:
    void verifyMatchingFile() {
        QTemporaryFile file;
        QVERIFY(file.open());
        const QByteArray payload = QByteArrayLiteral("up-core-data");
        file.write(payload);
        file.flush();

        const QString expected = up::core::Sha256Verifier::hashData(payload);
        QString err;
        QVERIFY(up::core::Sha256Verifier::verifyFile(file.fileName(), expected, &err));
    }
};

QTEST_MAIN(TestSha256)
#include "test_sha256.moc"