#include "ModLoader.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QStringDecoder>
#include <algorithm>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace up::app {
namespace {

constexpr int maxMods = 64;
constexpr int maxBytes = 65536;

struct Folder {
    int fd;
    ~Folder() { if (fd >= 0) ::close(fd); }
    bool usable() const {
        struct stat sb{};
        return fd >= 0 && !::fstat(fd, &sb) && S_ISDIR(sb.st_mode)
            && sb.st_uid == ::geteuid() && !(sb.st_mode & S_IWOTH);
    }
};

struct Mod {
    QString id;
    QString name;
    QString version;
    QString error;
    int priority = 0;
    QJsonObject ui;
    QJsonObject labels;
};

bool safeText(const QJsonValue &value, int limit)
{
    static const QRegularExpression unsafe(R"([\p{Cc}\p{Cf}\p{Zl}\p{Zp}<>])");
    const auto text = value.toString();
    return !text.trimmed().isEmpty() && text.size() <= limit && !text.contains(unsafe);
}

bool integer(const QJsonValue &v, int low, int high)
{
    int n = v.toInt(low - 1);
    return n >= low && n <= high;
}

bool parse(Mod &mod, const QByteArray &bytes)
{
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    const QString decoded = decoder(bytes);
    if (decoder.hasError()) return false;
    const auto obj = QJsonDocument::fromJson(decoded.toUtf8()).object();
    const QStringList keys{"schema", "name", "version", "priority", "ui", "labels"};
    for (auto it = obj.begin(); it != obj.end(); ++it)
        if (!keys.contains(it.key())) return false;
    if (obj.value("schema").toInt() != 1 || !safeText(obj.value("name"), 60)) return false;
    if (obj.contains("version") && !safeText(obj.value("version"), 24)) return false;
    if (obj.contains("priority") && !integer(obj.value("priority"), 0, 100)) return false;
    if (obj.contains("ui") && !obj.value("ui").isObject()) return false;
    if (obj.contains("labels") && !obj.value("labels").isObject()) return false;
    const auto ui = obj.value("ui").toObject();
    const auto labels = obj.value("labels").toObject();
    if (ui.isEmpty() && labels.isEmpty()) return false;

    static const QRegularExpression color(R"(\A#[0-9A-Fa-f]{6}\z)");
    for (auto it = ui.begin(); it != ui.end(); ++it) {
        const auto key = it.key();
        const auto v = it.value();
        if (key == "accentDark" || key == "accentLight") {
            if (!color.match(v.toString()).hasMatch()) return false;
        } else if (key == "titleSize") {
            if (!integer(v, 18, 32)) return false;
        } else if (key == "serverSize") {
            if (!integer(v, 12, 19)) return false;
        } else if (key == "rowHeight") {
            if (!integer(v, 54, 88)) return false;
        } else if (key == "flagSize") {
            if (!integer(v, 16, 32)) return false;
        } else return false;
    }

    static const QRegularExpression locale(R"(\A[a-z]{2,3}([_-][a-z0-9]{1,12}){0,3}\z)");
    const QStringList allowed{"servers", "search", "nothing", "localProfiles"};
    for (auto it = labels.begin(); it != labels.end(); ++it) {
        const auto words = it.value().toObject();
        if (!locale.match(it.key()).hasMatch() || words.isEmpty()) return false;
        for (auto w = words.begin(); w != words.end(); ++w)
            if (!allowed.contains(w.key()) || !safeText(w.value(), 80)) return false;
    }

    mod.name = obj.value("name").toString().trimmed();
    mod.version = obj.value("version").toString().trimmed();
    mod.priority = obj.value("priority").toInt();
    mod.ui = ui;
    mod.labels = labels;
    return true;
}

constexpr int dirFlags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;

void loadMod(int root, Mod &mod, const QString &path, QStringList &watch)
{
    mod.error = "modFile";
    Folder dir{::openat(root, QFile::encodeName(mod.id), dirFlags)};
    if (!dir.usable()) return;
    watch.append(path);
    struct stat st{};
    if (::fstatat(dir.fd, "mod.json", &st, AT_SYMLINK_NOFOLLOW) || !S_ISREG(st.st_mode)) return;
    const int fd = ::openat(dir.fd, "mod.json", O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return;
    QFile file;
    if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd);
        return;
    }
    if (::fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != ::geteuid()
        || st.st_nlink != 1 || (st.st_mode & S_IWOTH)) return;
    watch.append(path + "/mod.json");
    if (st.st_size > maxBytes) return;
    const auto bytes = file.read(maxBytes + 1);
    if (file.error() || bytes.size() > maxBytes) return;
    mod.error = parse(mod, bytes) ? QString{} : QStringLiteral("modInvalid");
}

}

ModLoader::ModLoader(QString root, QString settings, QObject *parent)
    : QObject(parent), m_root(std::move(root)), m_settings(std::move(settings))
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &ModLoader::refresh);
    const auto schedule = [this] { m_timer.start(); };
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, schedule);
    connect(&m_watch, &QFileSystemWatcher::fileChanged, this, schedule);
    refresh();
}

void ModLoader::refresh()
{
    m_timer.stop();
    m_warning.clear();
    QDir dir(m_root);
    if (!dir.exists()) QDir().mkdir(m_root);
    Folder root{::open(QFile::encodeName(m_root), dirFlags)};
    QList<Mod> mods;
    QStringList watch;
    if (!root.usable()) {
        m_warning = "modRoot";
    } else {
        watch.append(m_root);
        static const QRegularExpression validId(R"(\A[a-z0-9][a-z0-9_-]{0,47}\z)");
        QDirIterator it(m_root, QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        while (it.hasNext()) {
            it.next();
            if (mods.size() >= maxMods) {
                m_warning = "modLimit";
                mods.clear();
                watch = {m_root};
                break;
            }
            Mod mod;
            mod.id = it.fileName();
            if (!validId.match(mod.id).hasMatch()) mod.error = "modId";
            else loadMod(root.fd, mod, it.filePath(), watch);
            mods.append(mod);
        }
    }

    auto previous = m_watch.files() + m_watch.directories();
    for (const auto &path : previous)
        if (!watch.contains(path)) m_watch.removePath(path);
    for (const auto &path : watch)
        if (!previous.contains(path) && !m_watch.addPath(path) && m_warning.isEmpty())
            m_warning = "modWatch";

    std::sort(mods.begin(), mods.end(), [](const Mod &a, const Mod &b) {
        return a.priority == b.priority ? a.id < b.id : a.priority < b.priority;
    });
    QSettings settings(m_settings, QSettings::IniFormat);
    const auto disabled = settings.value("Mods/disabled").toStringList();
    m_entries.clear();
    m_values.clear();
    QVariantMap labels;
    for (const auto &mod : mods) {
        const bool enabled = mod.error.isEmpty() && !disabled.contains(mod.id);
        m_entries.append(QVariantMap{{"id", mod.id}, {"name", mod.name}, {"version", mod.version},
                                     {"enabled", enabled}, {"error", mod.error}});
        if (!enabled) continue;
        m_values.insert(mod.ui.toVariantMap());
        for (auto it = mod.labels.begin(); it != mod.labels.end(); ++it) {
            auto words = labels.value(it.key()).toMap();
            words.insert(it.value().toObject().toVariantMap());
            labels.insert(it.key(), words);
        }
    }
    if (!labels.isEmpty()) m_values.insert("labels", labels);
    emit changed();
}

void ModLoader::setEnabled(const QString &id, bool enabled)
{
    const auto entries = m_entries;
    for (const auto &entry : entries) {
        const auto fields = entry.toMap();
        if (fields.value("id") != id || !fields.value("error").toString().isEmpty()) continue;
        QSettings settings(m_settings, QSettings::IniFormat);
        auto disabled = settings.value("Mods/disabled").toStringList();
        disabled.removeAll(id);
        if (!enabled) disabled.append(id);
        if (disabled.isEmpty()) settings.remove("Mods/disabled");
        else settings.setValue("Mods/disabled", disabled);
        settings.sync();
        if (settings.status() != QSettings::NoError) {
            m_warning = "modSave";
            emit changed();
        } else refresh();
        return;
    }
}

}
