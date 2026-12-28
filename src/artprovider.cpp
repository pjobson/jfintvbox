#include "artprovider.h"
#include "artfile.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QImage>
#include <QMutex>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>
#include <QSet>
#include <QThread>
#include <QWaitCondition>
#include <atomic>
#include <memory>

namespace {

struct State {
    std::atomic<bool> cancelled = false;
};

// Lets one download per address run at a time.
class AddressLock {
public:
    explicit AddressLock(const QString &key) : m_key(key)
    {
        QMutexLocker l(&s_mutex);
        while (s_busy.contains(key))
            s_free.wait(&s_mutex);
        s_busy.insert(key);
    }
    ~AddressLock()
    {
        QMutexLocker l(&s_mutex);
        s_busy.remove(m_key);
        s_free.wakeAll();
    }
private:
    QString m_key;
    static inline QMutex s_mutex;
    static inline QWaitCondition s_free;
    static inline QSet<QString> s_busy;
};

QByteArray download(const QUrl &url, bool *retry)
{
    static thread_local std::unique_ptr<QNetworkAccessManager> net;
    if (!net)
        net = std::make_unique<QNetworkAccessManager>();
    QNetworkRequest request(url);
    request.setTransferTimeout(20000);
    std::unique_ptr<QNetworkReply> reply(net->get(request));
    QEventLoop loop;
    QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (!reply->isFinished())
        loop.exec();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    *retry = status != 404 && status != 401 && status != 403;
    const QByteArray data = reply->readAll();
    return reply->error() == QNetworkReply::NoError && ArtFile::isComplete(data) ? data : QByteArray();
}

QImage load(const QUrl &url, const QString &dir, const State &state)
{
    const QString name = QString::fromLatin1(QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha1).toHex());
    const AddressLock lock(name);
    const QString path = dir + '/' + name;

    QFile cached(path);
    if (cached.open(QIODevice::ReadWrite | QIODevice::ExistingOnly)) {
        const QImage image = QImage::fromData(cached.readAll());
        if (!image.isNull()) {
            cached.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
            return image;
        }
        cached.remove();
    }
    for (int attempt = 0; attempt < 4 && !state.cancelled; ++attempt) {
        if (attempt > 0)
            QThread::msleep(250 << attempt);
        bool retry = false;
        const QByteArray data = download(url, &retry);
        const QImage image = QImage::fromData(data);
        if (!image.isNull()) {
            QSaveFile file(path);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(data);
                file.commit();
            }
            return image;
        }
        if (!retry)
            break;
    }
    return {};
}

class ArtResponse : public QQuickImageResponse {
public:
    ArtResponse(const QUrl &url, const QString &dir, QThreadPool *pool) : m_state(std::make_shared<State>())
    {
        // The engine keeps this object until finished() has been emitted,
        // also when the image is no longer wanted.
        pool->start([this, url, dir, state = m_state] {
            if (!state->cancelled)
                m_image = load(url, dir, *state);
            emit finished();
        });
    }
    QQuickTextureFactory *textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_image); }
    QString errorString() const override { return m_image.isNull() ? QStringLiteral("no complete image received") : QString(); }
    void cancel() override { m_state->cancelled = true; }
private:
    std::shared_ptr<State> m_state;
    QImage m_image;
};

} // namespace

ArtProvider::ArtProvider(const QString &cacheDir) : m_dir(cacheDir)
{
    QDir().mkpath(m_dir);
    m_pool.setMaxThreadCount(6);
    m_pool.setExpiryTimeout(-1); // the threads keep their server connections
    m_pool.start([dir = m_dir] { ArtFile::prune(dir, 200 * 1024 * 1024); });
}

ArtProvider::~ArtProvider()
{
    m_pool.clear();
    m_pool.waitForDone(1000);
}

QQuickImageResponse *ArtProvider::requestImageResponse(const QString &id, const QSize &)
{
    return new ArtResponse(ArtFile::fromProviderId(id), m_dir, &m_pool);
}
