#pragma once
#include <QByteArray>
#include <QString>
#include <QUrl>

namespace ArtFile {
// Whether an image file has arrived in full (JPEG, PNG, WebP and GIF).
bool isComplete(const QByteArray &data);
// Conversion between a web address and the id in image://art/<id>.
QUrl toProviderUrl(const QUrl &url);
QUrl fromProviderId(const QString &id);
// Deletes the least recently used files until the rest fit.
void prune(const QString &dir, qint64 maxBytes);
}
