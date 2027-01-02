#include "../src/app/ModLoader.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSaveFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QThread>
#include <sys/stat.h>
#include <unistd.h>

using up::app::ModLoader;

static void check(bool ok, const char *reason)
{
    if (!ok) qFatal("%s", reason);
}

static void save(const QString &path, const QByteArray &bytes)
{
    QSaveFile f(path);
    check(f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit(), "save fixture");
}

template<class Predicate>
static void waitFor(Predicate predicate, const char *reason)
{
    QElapsedTimer time;
    time.start();
    while (!predicate() && time.elapsed() < 4000) {
        QCoreApplication::processEvents();
        QThread::msleep(10);
    }
    check(predicate(), reason);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir tmp;
    check(tmp.isValid(), "temporary folder");
    const auto root = tmp.filePath("mods");
    const auto conf = tmp.filePath("UP.conf");
    const auto dir = root + "/ocean";
    const auto path = dir + "/mod.json";
    QFile example(app.arguments().value(1));
    check(example.open(QIODevice::ReadOnly), "read Ocean example");
    const auto ocean = example.readAll();
    QSettings(conf, QSettings::IniFormat).setValue("Appearance/theme", "auto");
    {
        ModLoader loader(root, conf);
        check(QDir(root).exists() && loader.values().isEmpty(), "empty startup");
        check(QDir().mkdir(dir), "create mod");
        save(path, ocean);
        waitFor([&] { return loader.values().value("titleSize") == 26; }, "install README example");
        check(loader.values().value("accentDark") == "#25819A", "theme");
        auto edited = ocean;
        save(path, edited.replace("\"titleSize\": 26", "\"titleSize\": 30"));
        waitFor([&] { return loader.values().value("titleSize") == 30; }, "atomic save");
        QFile f(path);
        check(f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(ocean) == ocean.size(), "write");
        f.close();
        waitFor([&] { return loader.values().value("titleSize") == 26; }, "edit in place");
        check(QFile::remove(path), "remove manifest");
        waitFor([&] { return loader.values().isEmpty(); }, "restore defaults");
        save(path, ocean);
        waitFor([&] { return !loader.values().isEmpty(); }, "restore manifest");
        loader.setEnabled("ocean", false);
        check(loader.values().isEmpty(), "disable");
    }
    ModLoader mods(root, conf);
    check(mods.values().isEmpty() && mods.entries().size() == 1, "preserve disabled state");
    mods.setEnabled("ocean", true);
    check(QSettings(conf, QSettings::IniFormat).value("Appearance/theme") == "auto", "preserve settings");
    check(mods.values().value("serverSize") == 16, "restore after restart");
    check(mods.warning().isEmpty(), "healthy folder");
    check(QDir(root).mkdir("Invalid Folder"), "bad folder");
    mods.refresh();
    check(mods.entries().first().toMap().value("error") == "modId", "reject bad folder names");
    check(QDir(root).rmdir("Invalid Folder"), "remove bad folder");
    const auto other = root + "/z";
    check(QDir().mkdir(other), "second mod");
    const auto file = other + "/mod.json";
    auto overlay = QByteArray(R"({"schema":1,"name":"Overlay","priority":10,"ui":{"titleSize":24},"labels":{"en":{"servers":"New"}}})");
    save(file, overlay);
    mods.refresh();
    const auto labels = mods.values().value("labels").toMap().value("en").toMap();
    check(labels.value("servers") == "New" && labels.value("search") == "Find a server", "merge labels");
    check(mods.values().value("titleSize") == 24, "sort by folder");
    save(file, overlay.replace(":10,", ":2,"));
    mods.refresh();
    check(mods.values().value("titleSize") == 26, "sort by priority");

    const auto rejected = [&] {
        mods.refresh();
        check(!mods.entries().first().toMap().value("error").toString().isEmpty(), "reject bad mod");
        check(mods.values().value("titleSize") == 26 && mods.entries().size() == 2, "isolate invalid mod");
    };
    for (const auto &payload : QList<QByteArray>{
            "{", QByteArray(65537, ' '),
            R"({"schema":2,"name":"x","ui":{"titleSize":22}})",
            R"({"schema":1,"name":"x","ui":{"titleSize":22.5}})",
            R"({"schema":1,"name":"x","ui":{"titleSize":22,"flagSize":100}})",
            R"({"schema":1,"name":"x","ui":{"accentDark":"file:///tmp"}})",
            R"({"schema":1,"name":"x","ui":{"titleSize":22},"script":"file.qml"})",
            R"({"schema":1,"name":"x","labels":{"en":{"password":"x"}}})",
            R"({"schema":1,"name":"x","labels":{"en":{"servers":"<a>"}}})"}) {
        save(file, payload);
        rejected();
    }
    check(QFile::remove(file) && QFile::link(path, file), "symlink");
    rejected();
    check(QFile::remove(file) && ::link(QFile::encodeName(path), QFile::encodeName(file)) == 0, "hardlink");
    mods.refresh();
    check(mods.values().isEmpty(), "reject both hardlinks");
    check(QFile::remove(file) && !::mkfifo(QFile::encodeName(file), 0600), "fifo");
    rejected();
    check(QDir(other).removeRecursively(), "remove second mod");
    for (int i = 0; i < 64; ++i) check(QDir(root).mkdir(QString::number(i)), "create folders");
    mods.refresh();
    check(mods.warning() == "modLimit" && mods.values().isEmpty(), "folder limit");
    check(QDir(root).removeRecursively() && QFile::link(tmp.path(), root), "root symlink");
    mods.refresh();
    check(mods.warning() == "modRoot" && mods.values().isEmpty(), "reject root symlink");
    qInfo("Mod tests passed");
}
