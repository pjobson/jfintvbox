#include "itemmapper.h"
#include <QJsonArray>
#include <QStringList>

static QString imagePath(const QString &id, const char *type, const QString &tag)
{
    if (id.isEmpty() || tag.isEmpty())
        return {};
    return QStringLiteral("/Items/%1/Images/%2?tag=%3").arg(id, QLatin1String(type), tag);
}

QString ItemMapper::letterOf(const QString &sortName)
{
    if (sortName.isEmpty())
        return QStringLiteral("#");
    const QChar c = sortName.at(0).toUpper();
    return c >= u'A' && c <= u'Z' ? QString(c) : QStringLiteral("#");
}

bool ItemMapper::isVideoLibrary(const QString &t)
{
    static const QStringList hidden{"music", "books", "photos", "livetv", "playlists"};
    return !hidden.contains(t);
}

QVariantMap ItemMapper::fromJson(const QJsonObject &o)
{
    const QString id = o["Id"].toString();
    const QString type = o["Type"].toString();
    const QString name = o["Name"].toString();
    const QString series = o["SeriesName"].toString();
    const QJsonObject tags = o["ImageTags"].toObject();
    const QJsonObject user = o["UserData"].toObject();
    const bool episode = type == "Episode";

    const QString primary = imagePath(id, "Primary", tags["Primary"].toString());
    const QString thumb = imagePath(id, "Thumb", tags["Thumb"].toString());
    const QString backdrop = imagePath(id, "Backdrop/0", o["BackdropImageTags"].toArray().first().toString());
    const QString seriesPrimary = imagePath(o["SeriesId"].toString(), "Primary", o["SeriesPrimaryImageTag"].toString());
    const QString parentThumb = imagePath(o["ParentThumbItemId"].toString(), "Thumb", o["ParentThumbImageTag"].toString());

    auto firstOf = [](std::initializer_list<QString> l) {
        for (const QString &s : l)
            if (!s.isEmpty())
                return s;
        return QString();
    };
    const QString poster = episode ? firstOf({seriesPrimary, primary}) : firstOf({primary, seriesPrimary, thumb, backdrop});
    const QString wide = episode ? firstOf({primary, thumb, parentThumb, seriesPrimary})
        : type == "CollectionFolder" || type == "UserView" ? firstOf({primary, thumb, backdrop})
        : firstOf({thumb, backdrop, primary, seriesPrimary});

    QString code;
    if (episode && o.contains("IndexNumber")) {
        code = QStringLiteral("E%1").arg(o["IndexNumber"].toInt());
        if (o.contains("ParentIndexNumber"))
            code.prepend(QStringLiteral("S%1 ").arg(o["ParentIndexNumber"].toInt()));
    }
    QString year;
    if (o["ProductionYear"].toInt() > 0)
        year = QString::number(o["ProductionYear"].toInt());

    const double runtime = o["RunTimeTicks"].toDouble() / TicksPerSecond;
    const double resume = user["PlaybackPositionTicks"].toDouble() / TicksPerSecond;
    return {
        {"id", id}, {"type", type}, {"name", name},
        {"isFolder", o["IsFolder"].toBool()},
        {"collectionType", o["CollectionType"].toString()},
        {"seriesId", o["SeriesId"].toString()},
        {"seriesName", series},
        {"episodeCode", code}, {"year", year},
        {"letter", letterOf(o["SortName"].toString(name))},
        {"poster", poster}, {"wide", wide},
        {"runtime", runtime}, {"resume", resume},
        {"progress", runtime > 0 ? qBound(0.0, resume / runtime, 1.0) : 0.0},
        {"played", user["Played"].toBool()},
        {"unplayed", user["UnplayedItemCount"].toInt()},
    };
}
