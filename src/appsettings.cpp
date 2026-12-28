#include "appsettings.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUuid>

static QString settingsPath(const QString &path)
{
    const QString p = path.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/settings.ini"
        : path;
    QDir().mkpath(QFileInfo(p).absolutePath());
    // Create the file private from the start, before any token is written.
    if (!QFile::exists(p)) {
        QFile f(p);
        if (f.open(QIODevice::NewOnly, QFile::ReadOwner | QFile::WriteOwner))
            f.close();
    }
    QFile::setPermissions(p, QFile::ReadOwner | QFile::WriteOwner);
    return p;
}

AppSettings::AppSettings(const QString &path, QObject *parent)
    : QObject(parent), m_s(settingsPath(path), QSettings::IniFormat) {}

void AppSettings::set(const char *key, const QVariant &v)
{
    if (m_s.value(QLatin1String(key)) == v)
        return;
    m_s.setValue(QLatin1String(key), v);
    m_s.sync();
    QFile::setPermissions(m_s.fileName(), QFile::ReadOwner | QFile::WriteOwner);
    emit changed();
}

static QByteArray sortKey(const QString &id) { return "sorting/" + id.toLatin1(); }

QVariantMap AppSettings::folderSort(const QString &id) const
{
    // Saved as, for example, "DateCreated Descending".
    const QStringList saved = id.isEmpty() ? QStringList() : value(sortKey(id)).split(' ');
    if (saved.size() != 2)
        return {{"sortBy", sortBy()}, {"descending", sortDescending()}};
    return {{"sortBy", saved[0]}, {"descending", saved[1] == "Descending"}};
}

void AppSettings::setFolderSort(const QString &id, const QString &sortBy, bool descending)
{
    set(sortKey(id), sortBy + (descending ? " Descending" : " Ascending"));
}

QString AppSettings::deviceId()
{
    QString id = value("device/id");
    if (id.isEmpty()) {
        id = QUuid::createUuid().toString(QUuid::Id128);
        set("device/id", id);
    }
    return id;
}
