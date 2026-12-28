#pragma once
#include <QJsonObject>
#include <QVariantMap>

namespace ItemMapper {
constexpr double TicksPerSecond = 1e7;

// Flattens a Jellyfin BaseItemDto into the fields the UI needs.
QVariantMap fromJson(const QJsonObject &o);
// "A".."Z", or "#" for anything else.
QString letterOf(const QString &sortName);
// Libraries that can hold videos; music, books, photos, etc. are hidden.
bool isVideoLibrary(const QString &collectionType);
}
