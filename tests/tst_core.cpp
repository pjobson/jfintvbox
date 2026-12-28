#include "appsettings.h"
#include "artfile.h"
#include "itemmapper.h"
#include "itemsmodel.h"
#include "jellyfinclient.h"
#include "playbacksession.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

// A tiny Jellyfin stand-in with 120 items named after their row.
class FakeServer : public QTcpServer {
public:
    QStringList requests;
    int status = 200;
    FakeServer()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] {
                const QString line = QString::fromUtf8(s->readAll()).section("\r\n", 0, 0);
                const QUrl url("http://x" + line.section(' ', 1, 1));
                requests << url.path() + "?" + url.query();
                const QUrlQuery q(url);
                QJsonArray items;
                const int from = q.queryItemValue("startIndex").toInt();
                for (int i = from; i < qMin(120, from + q.queryItemValue("limit").toInt()); ++i)
                    items << QJsonObject{{"Id", QString::number(i)}, {"Name", QString("Item %1").arg(i)}, {"Type", "Movie"}};
                const int total = q.hasQueryItem("nameLessThan") ? 77 : 120;
                const QByteArray body = QJsonDocument(QJsonObject{{"Items", items}, {"TotalRecordCount", total}}).toJson();
                s->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Type: application/json\r\nContent-Length: "
                         + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                s->disconnectFromHost();
            });
        });
    }
    int count(const QString &needle) const { return requests.filter(needle).size(); }
};

class TestCore : public QObject {
    Q_OBJECT
    QTemporaryDir m_dir;
    int m_n = 0;
    QString signedIn(const FakeServer &server)
    {
        const QString path = m_dir.filePath(QString("s%1.ini").arg(++m_n));
        AppSettings s(path);
        s.set("server/url", QString("http://127.0.0.1:%1/sub").arg(server.serverPort()));
        s.set("server/userId", "u1");
        s.set("server/token", "secret");
        return path;
    }
private slots:
    void letters()
    {
        QCOMPARE(ItemMapper::letterOf("matrix"), "M");
        QCOMPARE(ItemMapper::letterOf("0000000012 monkeys"), "#");
        QCOMPARE(ItemMapper::letterOf("Émile"), "#");
        QCOMPARE(ItemMapper::letterOf(""), "#");
    }

    void episodeArtwork()
    {
        const QVariantMap m = ItemMapper::fromJson({{"Id", "e"}, {"Type", "Episode"}, {"Name", "Pilot"}, {"SeriesId", "s"},
            {"SeriesPrimaryImageTag", "st"}, {"ImageTags", QJsonObject{{"Primary", "et"}}}, {"IndexNumber", 3}, {"ParentIndexNumber", 1},
            {"RunTimeTicks", 6e9}, {"UserData", QJsonObject{{"PlaybackPositionTicks", 3e9}}}});
        QCOMPARE(m["wide"], "/Items/e/Images/Primary?tag=et");
        QCOMPARE(m["poster"], "/Items/s/Images/Primary?tag=st");
        QCOMPARE(m["episodeCode"], "S1 E3");
        QCOMPARE(m["resume"].toDouble(), 300.0);
        QCOMPARE(m["progress"].toDouble(), 0.5);
    }

    void serverAddresses()
    {
        auto urls = [](const char *s) {
            QStringList l;
            for (const QUrl &u : JellyfinClient::candidateUrls(s))
                l << u.toString();
            return l;
        };
        QCOMPARE(urls(" tv.example.org/ "), (QStringList{"https://tv.example.org", "http://tv.example.org:8096", "http://tv.example.org"}));
        QCOMPARE(urls("10.0.0.2:8096"), (QStringList{"http://10.0.0.2:8096", "https://10.0.0.2:8096"}));
        QCOMPARE(urls("https://a.b/jellyfin/"), QStringList{"https://a.b/jellyfin"});
        QCOMPARE(urls("file:///etc/passwd"), QStringList{});
        QCOMPARE(urls("  "), QStringList{});
    }

    void incompleteArtwork()
    {
        const QByteArray jpeg = QByteArray("\xff\xd8\xff\xe0") + QByteArray(500, 'x') + "\xff\xd9";
        QVERIFY(ArtFile::isComplete(jpeg));
        QVERIFY(!ArtFile::isComplete(jpeg.chopped(100)));
        QVERIFY(!ArtFile::isComplete({}));
        QVERIFY(!ArtFile::isComplete("<html>"));
        const QUrl url("http://h:8096/sub/Items/a/Images/Primary?tag=b&fillWidth=3");
        QCOMPARE(ArtFile::fromProviderId(ArtFile::toProviderUrl(url).path().mid(1)), url);
    }

    void subnetSweep()
    {
        const auto a = JellyfinClient::neighbours(QHostAddress("192.168.1.20"), 24);
        QCOMPARE(a.size(), 253);
        QCOMPARE(a.first().toString(), "192.168.1.1");
        QCOMPARE(a.last().toString(), "192.168.1.254");
        QVERIFY(!a.contains(QHostAddress("192.168.1.20")));
        QCOMPARE(JellyfinClient::neighbours(QHostAddress("10.1.2.3"), 8).size(), 253); // only the nearest /24
        QCOMPARE(JellyfinClient::neighbours(QHostAddress("192.168.1.20"), 28).size(), 13);
        QVERIFY(JellyfinClient::neighbours(QHostAddress("8.8.8.8"), 24).isEmpty());
    }

    void settingsArePrivate()
    {
        const QString path = m_dir.filePath("private.ini");
        AppSettings s(path);
        s.set("server/token", "t");
        QVERIFY(!(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther)));
    }

    void folderSorting()
    {
        const QString path = m_dir.filePath("sorting.ini");
        const QVariantMap added{{"sortBy", "DateCreated"}, {"descending", true}};
        const QVariantMap title{{"sortBy", "SortName"}, {"descending", false}};
        {
            AppSettings s(path);
            QCOMPARE(s.folderSort("a"), title);
            s.setFolderSort("a", "DateCreated", true);
            s.setFolderSort("b", "SortName", false);
            QCOMPARE(s.folderSort("c"), title);
        }
        AppSettings s(path); // as after a restart
        s.setSortBy("PlayCount");
        QCOMPARE(s.folderSort("a"), added);
        QCOMPARE(s.folderSort("b"), title); // chosen, though it was the default
        QCOMPARE(s.folderSort("c")["sortBy"], "PlayCount");
    }

    // External subtitles come first in Jellyfin's numbering.
    void streamIndexes()
    {
        auto stream = [](int i, const char *type, bool ext) {
            return QJsonObject{{"Index", i}, {"Type", type}, {"IsExternal", ext}, {"DeliveryUrl", ext ? "/x" : ""}};
        };
        const QJsonObject source{{"DefaultAudioStreamIndex", 3}, {"DefaultSubtitleStreamIndex", 4},
            {"MediaStreams", QJsonArray{stream(0, "Subtitle", true), stream(1, "Video", false), stream(2, "Audio", false),
                                        stream(3, "Audio", false), stream(4, "Subtitle", false)}}};
        const QVariantMap m = PlaybackSession::describeStreams(source, false);
        QCOMPARE(m["audio"].toInt(), 2);
        QCOMPARE(m["subtitle"].toInt(), 3);
        QCOMPARE(m["externalSubtitles"].toList().size(), 1);
    }

    void paging()
    {
        FakeServer server;
        AppSettings settings(signedIn(server));
        JellyfinClient client(&settings);
        ItemsModel model;
        model.setProperty("client", QVariant::fromValue(&client));
        model.loadFolder({{"id", "f"}, {"type", "CollectionFolder"}});
        QTRY_VERIFY(model.ready() && !model.loading());
        QCOMPARE(model.count(), 120);
        QCOMPARE(model.get(49)["id"], "49");
        QVERIFY(model.get(50).isEmpty());
        QCOMPARE(server.requests.size(), 1);
        QVERIFY(server.requests[0].startsWith("/sub/Items?"));

        model.ensure(110);
        model.ensure(119);
        model.ensure(3);
        QTRY_COMPARE(model.get(119)["id"], "119");
        QCOMPARE(server.requests.size(), 2);
        QCOMPARE(server.count("startIndex=100&limit=50"), 1);

        QSignalSpy found(&model, &ItemsModel::letterFound);
        model.findLetter("M");
        QTRY_COMPARE(found.size(), 1);
        QCOMPARE(found[0][0].toInt(), 77);
    }

    void sorting()
    {
        FakeServer server;
        AppSettings settings(signedIn(server));
        QCOMPARE(settings.sortBy(), "SortName");
        QVERIFY(!settings.sortDescending());
        JellyfinClient client(&settings);
        ItemsModel model;
        model.setProperty("client", QVariant::fromValue(&client));
        const QVariantMap folder{{"id", "f"}, {"type", "CollectionFolder"}};
        model.loadFolder(folder);
        QTRY_VERIFY(model.ready());
        model.ensure(60);
        QTRY_VERIFY(!model.get(60).isEmpty());

        // Every row is fetched again in the new order.
        model.loadFolder(folder, "PlayCount", true);
        QCOMPARE(model.count(), 0);
        QVERIFY(!model.ready());
        QTRY_VERIFY(model.ready());
        QCOMPARE(model.count(), 120);
        QVERIFY(model.get(60).isEmpty());
        const QUrlQuery sent(server.requests.last().section('?', 1));
        QCOMPARE(sent.queryItemValue("sortBy", QUrl::FullyDecoded), "PlayCount,SortName");
        QCOMPARE(sent.queryItemValue("sortOrder", QUrl::FullyDecoded), "Descending,Ascending");

        model.loadFolder(folder, "SortName", true);
        QTRY_VERIFY(model.ready());
        QSignalSpy found(&model, &ItemsModel::letterFound);
        model.findLetter("M");
        QTRY_COMPARE(found.size(), 1);
        QCOMPARE(server.count("nameLessThan=N"), 1);
        QCOMPARE(found[0][0].toInt(), 120 - 77);
        model.findLetter("#");
        QTRY_COMPARE(found.size(), 2);
        QCOMPARE(server.count("nameLessThan=A"), 1);
        model.findLetter("Z");
        QTRY_COMPARE(found.size(), 3);
        QCOMPARE(server.count("nameLessThan=ZZZZZZZZ"), 1);
    }

    void searching()
    {
        FakeServer server;
        AppSettings settings(signedIn(server));
        JellyfinClient client(&settings);
        ItemsModel model;
        model.setProperty("client", QVariant::fromValue(&client));
        model.search("a");
        model.search("b&c=d+e %"); // replaces the search on its way
        QTRY_VERIFY(!model.loading());
        QCOMPARE(model.count(), 120);
        const QUrlQuery sent(server.requests.last().section('?', 1));
        QCOMPARE(sent.queryItemValue("searchTerm", QUrl::FullyDecoded), "b&c=d+e %");
        model.ensure(60);
        QTRY_COMPARE(model.get(60)["id"], "60");
        const auto before = server.requests.size();
        model.search("");
        QCOMPARE(model.count(), 0);
        QVERIFY(!model.loading());
        model.reload();
        QTest::qWait(50);
        QCOMPARE(server.requests.size(), before);
    }

    void removing()
    {
        FakeServer server;
        AppSettings settings(signedIn(server));
        JellyfinClient client(&settings);
        ItemsModel model;
        model.setProperty("client", QVariant::fromValue(&client));
        model.loadFolder({{"id", "f"}, {"type", "CollectionFolder"}});
        QTRY_VERIFY(model.ready() && !model.loading());
        model.removeItem("no such item");
        QCOMPARE(model.count(), 120);
        model.removeItem("10");
        QCOMPARE(model.count(), 119);
        QCOMPARE(model.get(10)["id"], "11");
        // Row 49 came from the page after, so the first page is loaded again.
        QTRY_VERIFY(!model.get(49).isEmpty());
        QCOMPARE(server.count("startIndex=0"), 2);
        QCOMPARE(server.requests.size(), 2);
    }

    // The server answers 401 when the user may not delete an item.
    void refusedDelete()
    {
        FakeServer server;
        server.status = 401;
        AppSettings settings(signedIn(server));
        JellyfinClient client(&settings);
        QSignalSpy failed(&client, &JellyfinClient::deleteFailed), deleted(&client, &JellyfinClient::itemDeleted);
        client.deleteItem("x");
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(deleted.size(), 0);
        QVERIFY(client.authenticated());
    }

    void expiredSession()
    {
        FakeServer server;
        server.status = 401;
        AppSettings settings(signedIn(server));
        JellyfinClient client(&settings);
        QVERIFY(client.authenticated());
        ItemsModel model;
        model.setProperty("client", QVariant::fromValue(&client));
        model.loadLibraries();
        QTRY_VERIFY(!client.authenticated());
        QVERIFY(!client.error().isEmpty());
        QCOMPARE(settings.value("server/token"), "");
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "tst_core.moc"
