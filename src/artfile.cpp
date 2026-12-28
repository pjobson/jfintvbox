#include "artfile.h"
#include <QDir>
#include <QtEndian>

bool ArtFile::isComplete(const QByteArray &d)
{
    if (d.startsWith("\xff\xd8")) {
        // Some encoders pad the end; the marker is what counts.
        return d.right(64).contains("\xff\xd9");
    }
    if (d.startsWith("\x89PNG"))
        return d.right(12).contains("IEND");
    if (d.startsWith("RIFF") && d.size() >= 12)
        return d.size() >= qint64(qFromLittleEndian<quint32>(d.constData() + 4)) + 8;
    if (d.startsWith("GIF8"))
        return d.endsWith(';');
    return false;
}

QUrl ArtFile::toProviderUrl(const QUrl &url)
{
    return QUrl("image://art/" + QString::fromLatin1(url.toEncoded().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals)));
}

QUrl ArtFile::fromProviderId(const QString &id)
{
    return QUrl::fromEncoded(QByteArray::fromBase64(id.toLatin1(), QByteArray::Base64UrlEncoding));
}

void ArtFile::prune(const QString &dir, qint64 maxBytes)
{
    qint64 total = 0;
    for (const QFileInfo &f : QDir(dir).entryInfoList(QDir::Files, QDir::Time)) { // newest first
        total += f.size();
        if (total > maxBytes)
            QFile::remove(f.filePath());
    }
}
