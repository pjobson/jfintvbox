#include "jellyfinclient.h"
#include "appsettings.h"
#include "artfile.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QPointer>
#include <QSysInfo>
#include <QUdpSocket>
#include <algorithm>

JellyfinClient::JellyfinClient(AppSettings *settings, QObject *parent)
    : QObject(parent), m_settings(settings), m_deviceId(settings->deviceId())
{
    m_base = QUrl(settings->value("server/url"));
    m_serverName = settings->value("server/name");
    m_token = settings->value("server/token");
    m_userId = settings->value("server/userId");
    m_userName = settings->value("server/userName");
    if (m_base.isEmpty() || m_userId.isEmpty())
        m_token.clear();

    m_qcTimer.setInterval(3000);
    connect(&m_qcTimer, &QTimer::timeout, this, &JellyfinClient::pollQuickConnect);
}

QString JellyfinClient::authorization() const
{
    auto enc = [](const QString &s) { return QString::fromLatin1(QUrl::toPercentEncoding(s)); };
    QString h = QStringLiteral("MediaBrowser Client=\"JFinTVBox\", Device=\"%1\", DeviceId=\"%2\", Version=\"%3\"")
                    .arg(enc(QSysInfo::machineHostName()), m_deviceId, QStringLiteral(APP_VERSION));
    if (!m_token.isEmpty())
        h += QStringLiteral(", Token=\"%1\"").arg(m_token);
    return h;
}

QString JellyfinClient::mediaAuthorization() const
{
    return QStringLiteral("MediaBrowser Token=\"%1\"").arg(m_token);
}

QUrl JellyfinClient::url(const QString &pathAndQuery) const
{
    // The base may have a sub-path (reverse proxies), so append textually.
    return QUrl(m_base.toString(QUrl::StripTrailingSlash) + pathAndQuery);
}

QUrl JellyfinClient::imageUrl(const QString &path, int width, int height) const
{
    if (path.isEmpty() || width <= 0 || height <= 0)
        return {};
    return ArtFile::toProviderUrl(
        url(path + QStringLiteral("&fillWidth=%1&fillHeight=%2&quality=90").arg(width).arg(height)));
}

QNetworkRequest JellyfinClient::request(const QUrl &url) const
{
    QNetworkRequest r(url);
    r.setRawHeader("Authorization", authorization().toUtf8());
    r.setRawHeader("Accept", "application/json");
    r.setTransferTimeout(20000);
    return r;
}

static QString describe(QNetworkReply *reply)
{
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 503)
        return QObject::tr("The server is starting up. Try again in a moment.");
    if (status > 0)
        return QObject::tr("The server answered with an error (%1).").arg(status);
    if (reply->error() == QNetworkReply::OperationCanceledError)
        return QObject::tr("The server took too long to answer.");
    return QObject::tr("Can't reach the server: %1").arg(reply->errorString());
}

void JellyfinClient::handle(QNetworkReply *reply, QObject *context, Callback cb)
{
    const QString token = m_token;
    connect(reply, &QNetworkReply::finished, this, [=, this, ctx = QPointer<QObject>(context)] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401 && !token.isEmpty() && token == m_token) {
            clearSession();
            setError(tr("Your session has expired. Please sign in again."));
        }
        if (!ctx)
            return;
        if (reply->error() != QNetworkReply::NoError) {
            cb({}, describe(reply));
            return;
        }
        cb(QJsonDocument::fromJson(reply->readAll()), {});
    });
}

void JellyfinClient::get(const QString &path, const QueryItems &query, QObject *context, Callback cb)
{
    QUrl u = url(path);
    QUrlQuery q;
    for (const auto &[k, v] : query)
        q.addQueryItem(k, QString::fromLatin1(QUrl::toPercentEncoding(v)));
    if (!query.isEmpty())
        u.setQuery(q);
    handle(m_net.get(request(u)), context, std::move(cb));
}

void JellyfinClient::post(const QString &path, const QJsonDocument &body, QObject *context, Callback cb, const QueryItems &query)
{
    QUrl u = url(path);
    QUrlQuery q;
    for (const auto &[k, v] : query)
        q.addQueryItem(k, QString::fromLatin1(QUrl::toPercentEncoding(v)));
    if (!query.isEmpty())
        u.setQuery(q);
    QNetworkRequest r = request(u);
    r.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    handle(m_net.post(r, body.isNull() ? QByteArray() : body.toJson(QJsonDocument::Compact)), context, std::move(cb));
}

void JellyfinClient::deleteItem(const QString &id)
{
    if (id.isEmpty())
        return;
    QNetworkReply *reply = m_net.deleteResource(request(url("/Items/" + id)));
    connect(reply, &QNetworkReply::finished, this, [this, reply, id] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // Here the server says 401 for a missing permission, too; it doesn't
        // mean that the session has expired.
        if (status == 401 || status == 403)
            emit deleteFailed(tr("You don't have permission to delete this video."));
        else if (reply->error() != QNetworkReply::NoError)
            emit deleteFailed(describe(reply));
        else
            emit itemDeleted(id);
    });
}

// --- Finding and choosing a server -----------------------------------------

// Real network interfaces; container and VM bridges have no servers to offer
// that aren't reachable some other way.
static QList<QNetworkAddressEntry> localNetworks()
{
    static const QStringList virtualNames{"docker", "br-", "veth", "virbr", "vmnet", "vboxnet"};
    QList<QNetworkAddressEntry> out;
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        const auto flags = i.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::CanBroadcast)
            || std::any_of(virtualNames.begin(), virtualNames.end(), [&](const QString &n) { return i.name().startsWith(n); }))
            continue;
        for (const QNetworkAddressEntry &e : i.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol)
                out << e;
    }
    return out;
}

QList<QHostAddress> JellyfinClient::neighbours(const QHostAddress &own, int prefixLength)
{
    // Never sweep addresses out on the internet.
    if (!own.isPrivateUse() || prefixLength > 30 || prefixLength < 0)
        return {};
    const quint32 ip = own.toIPv4Address();
    const quint32 mask = ~quint32(0) << (32 - qMax(24, prefixLength));
    QList<QHostAddress> out;
    for (quint32 a = (ip & mask) + 1; a < (ip | ~mask); ++a)
        if (a != ip)
            out << QHostAddress(a);
    return out;
}

void JellyfinClient::discoverServers()
{
    if (!m_udp) {
        m_udp = new QUdpSocket(this);
        m_udp->bind(QHostAddress::AnyIPv4, 0);
        connect(m_udp, &QUdpSocket::readyRead, this, &JellyfinClient::readBroadcastAnswers);
        m_broadcastTimer.setSingleShot(true);
        m_broadcastTimer.setInterval(1500);
        connect(&m_broadcastTimer, &QTimer::timeout, this, &JellyfinClient::continueScan);
    }
    ++m_scan;
    m_probes = 0;
    m_swept = false;
    m_scanning = true;
    m_scanQueue.clear();
    m_discovered.clear();
    emit discoveredChanged();

    const QByteArray msg = "Who is JellyfinServer?";
    m_udp->writeDatagram(msg, QHostAddress::Broadcast, 7359);
    for (const QNetworkAddressEntry &e : localNetworks())
        if (!e.broadcast().isNull())
            m_udp->writeDatagram(msg, e.broadcast(), 7359);
    // A server on this very machine.
    probe("http://127.0.0.1:8096");
    m_broadcastTimer.start();
}

void JellyfinClient::readBroadcastAnswers()
{
    while (m_udp->hasPendingDatagrams()) {
        QByteArray data(m_udp->pendingDatagramSize(), 0);
        QHostAddress sender;
        m_udp->readDatagram(data.data(), data.size(), &sender);
        const QString address = QJsonDocument::fromJson(data).object()["Address"].toString();
        // Servers in containers may announce an address nobody else can reach.
        if (m_scanning && !address.isEmpty())
            probe(address, "http://" + QHostAddress(sender.toIPv4Address()).toString() + ":8096");
    }
}

// Adds the server to the list if there really is one at the address.
void JellyfinClient::probe(const QString &address, const QString &fallback)
{
    ++m_probes;
    QNetworkRequest r(QUrl(address + "/System/Info/Public"));
    r.setTransferTimeout(2500);
    QNetworkReply *reply = m_net.get(r);
    connect(reply, &QNetworkReply::finished, this, [=, this, scan = m_scan] {
        reply->deleteLater();
        if (scan != m_scan)
            return;
        --m_probes;
        const QJsonObject o = reply->error() == QNetworkReply::NoError
            ? QJsonDocument::fromJson(reply->readAll()).object() : QJsonObject();
        const QString id = o["Id"].toString();
        if (!id.isEmpty() && o["ProductName"].toString().contains("Jellyfin")) {
            if (std::none_of(m_discovered.begin(), m_discovered.end(), [&](const QVariant &v) { return v.toMap()["id"] == id; })) {
                m_discovered << QVariantMap{{"id", id}, {"name", o["ServerName"].toString()}, {"address", address}};
                emit discoveredChanged();
            }
        } else if (!fallback.isEmpty() && fallback != address) {
            probe(fallback);
        }
        continueScan();
    });
}

void JellyfinClient::continueScan()
{
    if (!m_scanning)
        return;
    while (!m_scanQueue.isEmpty() && m_probes < 256)
        probe("http://" + m_scanQueue.takeFirst() + ":8096");
    if (m_probes > 0 || m_broadcastTimer.isActive())
        return;
    if (m_discovered.isEmpty() && !m_swept) {
        m_swept = true;
        for (const QNetworkAddressEntry &e : localNetworks())
            for (const QHostAddress &a : neighbours(e.ip(), e.prefixLength()))
                if (!m_scanQueue.contains(a.toString()))
                    m_scanQueue << a.toString();
        if (!m_scanQueue.isEmpty()) {
            continueScan();
            return;
        }
    }
    m_scanning = false;
    emit discoveredChanged();
    emit scanFinished();
}

QList<QUrl> JellyfinClient::candidateUrls(const QString &typed)
{
    QString s = typed.trimmed();
    while (s.endsWith(u'/'))
        s.chop(1);
    if (s.isEmpty())
        return {};
    auto valid = [](const QUrl &u) { return u.isValid() && !u.host().isEmpty(); };
    QList<QUrl> out;
    if (s.contains(QLatin1String("://"))) {
        const QUrl u(s);
        if (valid(u) && (u.scheme() == "http" || u.scheme() == "https"))
            out << u;
        return out;
    }
    const QUrl https("https://" + s), http("http://" + s);
    if (!valid(https))
        return {};
    if (https.port() != -1)
        return {http, https};
    QUrl local = http;
    local.setPort(8096);
    return {https, local, http};
}

void JellyfinClient::connectToServer(const QString &address)
{
    cancelQuickConnect();
    setError({});
    ++m_connectAttempt;
    const QList<QUrl> c = candidateUrls(address);
    if (c.isEmpty()) {
        setBusy(false);
        setError(tr("That doesn't look like a server address."));
        return;
    }
    setBusy(true);
    tryNext(c, {});
}

void JellyfinClient::tryNext(QList<QUrl> candidates, const QString &lastError)
{
    if (candidates.isEmpty()) {
        setBusy(false);
        setError(lastError);
        return;
    }
    const int attempt = m_connectAttempt;
    const QString typedBase = candidates.takeFirst().toString(QUrl::StripTrailingSlash);
    const QString suffix = QStringLiteral("/System/Info/Public");
    QNetworkRequest r(QUrl(typedBase + suffix));
    r.setTransferTimeout(6000);
    QNetworkReply *reply = m_net.get(r);
    connect(reply, &QNetworkReply::finished, this, [=, this] {
        reply->deleteLater();
        if (attempt != m_connectAttempt)
            return;
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        if (reply->error() != QNetworkReply::NoError || !o.contains("Version")) {
            tryNext(candidates, reply->error() != QNetworkReply::NoError
                                    ? describe(reply) : tr("That address isn't a Jellyfin server."));
            return;
        }
        // Follow redirects (e.g. http -> https) so later POSTs go straight there.
        QString finalUrl = reply->url().toString(QUrl::RemoveQuery);
        m_base = QUrl(finalUrl.endsWith(suffix) ? finalUrl.chopped(suffix.size()) : typedBase);
        m_serverName = o["ServerName"].toString();
        m_settings->set("server/url", m_base.toString());
        m_settings->set("server/name", m_serverName);
        emit sessionChanged();
        // The body is a bare JSON boolean, which QJsonDocument can't hold.
        QNetworkReply *qc = m_net.get(request(url("/QuickConnect/Enabled")));
        connect(qc, &QNetworkReply::finished, this, [this, qc, attempt] {
            qc->deleteLater();
            if (attempt != m_connectAttempt)
                return;
            m_qcAvailable = qc->error() == QNetworkReply::NoError && qc->readAll().trimmed() == "true";
            emit quickConnectChanged();
            setBusy(false);
            emit serverReady();
        });
    });
}

// --- Signing in ------------------------------------------------------------

void JellyfinClient::login(const QString &user, const QString &password)
{
    cancelQuickConnect();
    setError({});
    setBusy(true);
    const QJsonObject body{{"Username", user}, {"Pw", password}};
    QNetworkRequest r = request(url("/Users/AuthenticateByName"));
    r.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    QNetworkReply *reply = m_net.post(r, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401)
            finishLogin({}, tr("Wrong username or password."));
        else if (reply->error() != QNetworkReply::NoError)
            finishLogin({}, describe(reply));
        else
            finishLogin(QJsonDocument::fromJson(reply->readAll()), {});
    });
}

void JellyfinClient::startQuickConnect()
{
    cancelQuickConnect();
    setError({});
    post("/QuickConnect/Initiate", {}, this, [this](const QJsonDocument &d, const QString &err) {
        if (!err.isEmpty()) {
            setError(err);
            return;
        }
        m_qcCode = d["Code"].toString();
        m_qcSecret = d["Secret"].toString();
        emit quickConnectChanged();
        m_qcTimer.start();
    });
}

void JellyfinClient::cancelQuickConnect()
{
    m_qcTimer.stop();
    m_qcSecret.clear();
    if (!m_qcCode.isEmpty()) {
        m_qcCode.clear();
        emit quickConnectChanged();
    }
}

void JellyfinClient::pollQuickConnect()
{
    const QString secret = m_qcSecret;
    get("/QuickConnect/Connect", {{"secret", secret}}, this, [this, secret](const QJsonDocument &d, const QString &err) {
        if (secret.isEmpty() || secret != m_qcSecret)
            return;
        if (!err.isEmpty()) {
            // Codes expire after a while: get a fresh one.
            startQuickConnect();
            return;
        }
        if (!d["Authenticated"].toBool())
            return;
        cancelQuickConnect();
        setBusy(true);
        post("/Users/AuthenticateWithQuickConnect", QJsonDocument(QJsonObject{{"Secret", secret}}), this,
             [this](const QJsonDocument &doc, const QString &e) { finishLogin(doc, e); });
    });
}

void JellyfinClient::finishLogin(const QJsonDocument &doc, const QString &err)
{
    setBusy(false);
    const QString token = doc["AccessToken"].toString();
    if (!err.isEmpty() || token.isEmpty()) {
        setError(err.isEmpty() ? tr("Sign in failed.") : err);
        return;
    }
    m_token = token;
    m_userId = doc["User"]["Id"].toString();
    m_userName = doc["User"]["Name"].toString();
    m_settings->set("server/token", m_token);
    m_settings->set("server/userId", m_userId);
    m_settings->set("server/userName", m_userName);
    emit sessionChanged();
}

void JellyfinClient::logout()
{
    if (authenticated())
        post("/Sessions/Logout", {}, this, [](const QJsonDocument &, const QString &) {});
    clearSession();
    setError({});
}

void JellyfinClient::clearSession()
{
    m_token.clear();
    m_userId.clear();
    m_settings->set("server/token", QString());
    m_settings->set("server/userId", QString());
    emit sessionChanged();
}

void JellyfinClient::setBusy(bool b)
{
    if (m_busy != b) {
        m_busy = b;
        emit busyChanged();
    }
}

void JellyfinClient::setError(const QString &e)
{
    if (m_error != e) {
        m_error = e;
        emit errorChanged();
    }
}
