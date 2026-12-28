#pragma once
#include <QByteArray>
#include <QQuickAsyncImageProvider>
#include <QThreadPool>

// Loads artwork for image://art/ addresses, with a disk cache.
//
// Jellyfin creates thumbnails on demand, and while one is being written it
// answers further requests for it with an empty or cut-off file. So the same
// picture is never requested twice at once, a started download is never
// aborted, and only complete files are shown and cached.
class ArtProvider : public QQuickAsyncImageProvider {
public:
    explicit ArtProvider(const QString &cacheDir);
    ~ArtProvider() override;
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

private:
    QString m_dir;
    QThreadPool m_pool;
};
