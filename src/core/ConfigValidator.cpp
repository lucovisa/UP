#include "core/ConfigValidator.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QTemporaryFile>

namespace up::core {

bool ConfigValidator::validateConfigFile(CoreKind core,
                                         const QString& coreBinaryPath,
                                         const QString& configPath,
                                         QString* errorOut,
                                         int timeoutMs) {
    if (!QFileInfo::exists(coreBinaryPath)) {
        if (errorOut) *errorOut = QStringLiteral("Бинарник ядра не найден");
        return false;
    }

    QStringList args;
    if (core == CoreKind::Xray) {
        args << QStringLiteral("run")
             << QStringLiteral("-test")
             << QStringLiteral("-config")
             << configPath;
    } else {
        args << QStringLiteral("check")
             << QStringLiteral("-c")
             << configPath;
    }

    QProcess process;
    process.setProgram(coreBinaryPath);
    process.setArguments(args);
    process.start();

    if (!process.waitForStarted(3000)) {
        if (errorOut) *errorOut = QStringLiteral("Не удалось запустить проверку ядра");
        return false;
    }

    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        if (errorOut) *errorOut = QStringLiteral("Превышено время проверки конфигурации");
        return false;
    }

    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (errorOut) {
            const QString stderrText = QString::fromUtf8(process.readAllStandardError()).trimmed();
            const QString stdoutText = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
            *errorOut = !stderrText.isEmpty() ? stderrText : stdoutText;
        }
        return false;
    }

    return true;
}

bool ConfigValidator::writeValidatedAtomic(CoreKind core,
                                           const QString& coreBinaryPath,
                                           const QString& targetConfigPath,
                                           const QByteArray& jsonPayload,
                                           QString* errorOut) {
    const QFileInfo targetInfo(targetConfigPath);
    QDir dir = targetInfo.dir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) *errorOut = QStringLiteral("Не удалось создать каталог конфигурации");
        return false;
    }

    // Проверка во временном файле чтобы не трогать рабочий конфиг при ошибке
    QTemporaryFile tempFile(dir.filePath(QStringLiteral(".up-config-XXXXXX.json")));
    tempFile.setAutoRemove(true);
    if (!tempFile.open()) {
        if (errorOut) *errorOut = tempFile.errorString();
        return false;
    }

    if (tempFile.write(jsonPayload) != jsonPayload.size() || !tempFile.flush()) {
        if (errorOut) *errorOut = tempFile.errorString();
        return false;
    }

    const QString tempPath = tempFile.fileName();
    tempFile.close();

    if (!validateConfigFile(core, coreBinaryPath, tempPath, errorOut)) {
        return false;
    }

    // Атомарная замена рабочего файла после успешной валидации
    QSaveFile saveFile(targetConfigPath);
    saveFile.setDirectWriteFallback(false);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        if (errorOut) *errorOut = saveFile.errorString();
        return false;
    }

    if (saveFile.write(jsonPayload) != jsonPayload.size()) {
        saveFile.cancelWriting();
        if (errorOut) *errorOut = saveFile.errorString();
        return false;
    }

    if (!saveFile.commit()) {
        if (errorOut) *errorOut = saveFile.errorString();
        return false;
    }

    return true;
}

}