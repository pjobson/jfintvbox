#pragma once
#include <QHostAddress>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVariantList>
#include <functional>

class AppSettings;
class QUdpSocket;

using QueryItems = QList<QPair<QString, QString>>;

class JellyfinClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool authenticated READ authenticated NOTIFY sessionChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY sessionChanged)
    Q_PROPERTY(QString serverName READ serverName NOTIFY sessionChanged)
    Q_PROPERTY(QString userName READ userName NOTIFY sessionChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString quickConnectCode READ quickConnectCode NOTIFY quickConnectChanged)
    Q_PROPERTY(bool quickConnectAvailable READ quickConnectAvailable NOTIFY quickConnectChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY discoveredChanged)
    Q_PROPERTY(QVariantList discovered READ discovered NOTIFY discoveredChanged)
public:
    // error is empty on success.
    using Callback = std::function<void(const QJsonDocument &, const QString &error)>;

    explicit JellyfinClient(AppSettings *settings, QObject *parent = nullptr);

    bool authenticated() const { return !m_token.isEmpty(); }
    QString serverUrl() const { return m_base.toString(); }
    QString serverName() const { return m_serverName; }
    QString userName() const { return m_userName; }
    QString userId() const { return m_userId; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    QString quickConnectCode() const { return m_qcCode; }
    bool quickConnectAvailable() const { return m_qcAvailable; }
    QVariantList discovered() const { return m_discovered; }
    bool scanning() const { return m_scanning; }

    void get(const QString &path, const QueryItems &query, QObject *context, Callback cb);
    void post(const QString &path, const QJsonDocument &body, QObject *context, Callback cb, const QueryItems &query = {});
    QUrl url(const QString &pathAndQuery) const;
    QString authorization() const;
    // Authorization value for the media player: token only.
    QString mediaAuthorization() const;
    QString deviceId() const { return m_deviceId; }

    // The URLs to try for what the user typed, in order.
    static QList<QUrl> candidateUrls(const QString &typed);
    // The other hosts of an address's subnet, at most the surrounding /24.
    static QList<QHostAddress> neighbours(const QHostAddress &own, int prefixLength);

public slots:
    // Looks for servers on the local network: first by Jellyfin's broadcast,
    // then, if nobody answers, by trying port 8096 on every nearby address.
    void discoverServers();
    void connectToServer(const QString &address);
    void login(const QString &user, const QString &password);
    void startQuickConnect();
    void cancelQuickConnect();
    void logout();
    // Erases the item and its files from the server.
    void deleteItem(const QString &id);
    void clearError() { setError({}); }
    // path is a "poster"/"wide" value from an item; size is in device pixels.
    QUrl imageUrl(const QString &path, int width, int height) const;
    // Announces that an item's watched state changed on the server.
    void notifyItemChanged(const QString &id) { emit itemChanged(id); }

signals:
    void sessionChanged();
    void busyChanged();
    void errorChanged();
    void quickConnectChanged();
    void discoveredChanged();
    void serverReady();
    // The scan is over and "discovered" is complete.
    void scanFinished();
    void itemChanged(const QString &id);
    void itemDeleted(const QString &id);
    void deleteFailed(const QString &message);

private:
    QNetworkRequest request(const QUrl &url) const;
    void handle(QNetworkReply *reply, QObject *context, Callback cb);
    void tryNext(QList<QUrl> candidates, const QString &lastError);
    void pollQuickConnect();
    void readBroadcastAnswers();
    void probe(const QString &address, const QString &fallback = {});
    void continueScan();
    void finishLogin(const QJsonDocument &doc, const QString &err);
    void clearSession();
    void setBusy(bool b);
    void setError(const QString &e);

    AppSettings *m_settings;
    QNetworkAccessManager m_net;
    QUdpSocket *m_udp = nullptr;
    QTimer m_qcTimer;
    QUrl m_base;
    QString m_serverName, m_token, m_userId, m_userName, m_deviceId, m_error;
    QString m_qcCode, m_qcSecret;
    QVariantList m_discovered;
    QStringList m_scanQueue;
    QTimer m_broadcastTimer;
    int m_scan = 0; // discards answers to an earlier scan
    int m_probes = 0;
    bool m_scanning = false;
    bool m_swept = false;
    int m_connectAttempt = 0;
    bool m_qcAvailable = false;
    bool m_busy = false;
};
