#include "playbacksession.h"
#include "appsettings.h"
#include "itemmapper.h"
#include "jellyfinclient.h"
#include <QJsonArray>
#include <QJsonObject>

PlaybackSession::PlaybackSession(JellyfinClient *client, AppSettings *settings, QObject *parent)
    : QObject(parent), m_client(client), m_settings(settings) {}

QJsonObject PlaybackSession::deviceProfile()
{
    // mpv plays practically everything, so accept any container and codec.
    // The server only transcodes to respect the bitrate limit, or on request.
    QJsonArray subs;
    for (const char *format : {"srt", "subrip", "ass", "ssa", "vtt", "webvtt", "pgssub", "dvdsub", "dvbsub", "mov_text"})
        subs << QJsonObject{{"Format", format}, {"Method", "Embed"}};
    for (const char *format : {"srt", "subrip", "ass", "ssa", "vtt", "pgssub"})
        subs << QJsonObject{{"Format", format}, {"Method", "External"}};
    return {
        {"Name", "JFinTVBox"},
        {"DirectPlayProfiles", QJsonArray{QJsonObject{{"Type", "Video"}}}},
        {"TranscodingProfiles", QJsonArray{QJsonObject{
            {"Type", "Video"}, {"Context", "Streaming"}, {"Protocol", "hls"}, {"Container", "ts"},
            {"VideoCodec", "h264"}, {"AudioCodec", "aac,ac3,mp3"}, {"MaxAudioChannels", "6"}}}},
        {"SubtitleProfiles", subs},
    };
}

QVariantMap PlaybackSession::describeStreams(const QJsonObject &source, bool transcoding)
{
    // Jellyfin numbers external files together with the embedded streams, often
    // first, so an embedded stream's position in the file is its rank among the
    // embedded ones.
    const int defAudio = source["DefaultAudioStreamIndex"].toInt(-1);
    const int defSub = source["DefaultSubtitleStreamIndex"].toInt(-1);
    int fileIndex = 0, audioFf = -1, subFf = -1;
    QVariantList external, audio;
    for (const QJsonValue &v : source["MediaStreams"].toArray()) {
        const QJsonObject s = v.toObject();
        const int index = s["Index"].toInt();
        const QString type = s["Type"].toString();
        const bool ext = s["IsExternal"].toBool();
        if (type == "Audio") {
            audio << QVariantMap{{"id", index}, {"title", s["DisplayTitle"].toString()}, {"selected", index == defAudio}};
            if (index == defAudio && !ext)
                audioFf = fileIndex;
        } else if (type == "Subtitle") {
            if (index == defSub && !ext)
                subFf = fileIndex;
            // A transcoded stream carries no subtitles; the server extracts them.
            if ((ext || transcoding) && !s["DeliveryUrl"].toString().isEmpty())
                external << QVariantMap{{"url", s["DeliveryUrl"].toString()}, {"title", s["DisplayTitle"].toString()},
                                        {"language", s["Language"].toString()}, {"selected", index == defSub}};
        }
        if (!ext)
            ++fileIndex;
    }
    return {{"externalSubtitles", external}, {"serverAudio", audio},
            {"audio", transcoding ? -1 : audioFf}, {"subtitle", transcoding ? -1 : subFf}};
}

void PlaybackSession::open(const QVariantMap &item, double startSeconds)
{
    m_item = item;
    m_next.clear();
    m_canDelete = false;
    m_audioIndex = -1;
    m_forceTranscode = false;
    m_sourceId.clear();
    m_start = startSeconds < 0 ? item["resume"].toDouble() : startSeconds;
    emit itemChanged();
    emit nextItemChanged();
    emit canDeleteChanged();
    findNext();
    checkCanDelete();
    request();
}

void PlaybackSession::reopen(double seconds, int audioIndex, bool forceTranscode)
{
    stopped(seconds);
    m_start = seconds;
    m_audioIndex = audioIndex;
    m_forceTranscode = m_forceTranscode || forceTranscode;
    request();
}

void PlaybackSession::request()
{
    const QString id = m_item["id"].toString();
    const int limit = m_settings->maxBitrate();
    QJsonObject body{
        {"UserId", m_client->userId()},
        {"DeviceProfile", deviceProfile()},
        {"MaxStreamingBitrate", limit > 0 ? limit * 1000000 : 1000000000},
        {"StartTimeTicks", qint64(m_start * ItemMapper::TicksPerSecond)},
        {"AutoOpenLiveStream", true},
        {"EnableDirectPlay", !m_forceTranscode},
        {"EnableDirectStream", !m_forceTranscode},
    };
    if (m_audioIndex >= 0) {
        body["AudioStreamIndex"] = m_audioIndex;
        body["MediaSourceId"] = m_sourceId;
    }
    m_client->post("/Items/" + id + "/PlaybackInfo", QJsonDocument(body), this,
                   [this, gen = ++m_generation](const QJsonDocument &doc, const QString &err) {
        if (gen != m_generation)
            return;
        if (!err.isEmpty())
            emit failed(err);
        else
            handleInfo(doc.object());
    }, {{"userId", m_client->userId()}});
}

void PlaybackSession::handleInfo(const QJsonObject &info)
{
    const QJsonObject source = info["MediaSources"].toArray().first().toObject();
    if (source.isEmpty()) {
        emit failed(tr("The server has no playable version of this video."));
        return;
    }
    m_sourceId = source["Id"].toString();
    m_playSessionId = info["PlaySessionId"].toString();
    const QString transcodingUrl = source["TranscodingUrl"].toString();
    m_transcoding = !transcodingUrl.isEmpty() && (m_forceTranscode || !source["SupportsDirectPlay"].toBool());

    QString path = transcodingUrl;
    if (!m_transcoding) {
        QUrlQuery q;
        q.addQueryItem("static", "true");
        q.addQueryItem("mediaSourceId", m_sourceId);
        q.addQueryItem("deviceId", m_client->deviceId());
        q.addQueryItem("playSessionId", m_playSessionId);
        path = "/Videos/" + m_item["id"].toString() + "/stream?" + q.toString(QUrl::FullyEncoded);
    }
    QVariantMap stream = describeStreams(source, m_transcoding);
    m_audio = m_transcoding ? stream.take("serverAudio").toList() : QVariantList();
    QVariantList subs = stream["externalSubtitles"].toList();
    for (QVariant &s : subs) {
        QVariantMap m = s.toMap();
        if (m["url"].toString().startsWith(u'/'))
            m["url"] = m_client->url(m["url"].toString()).toString(QUrl::FullyEncoded);
        s = m;
    }
    stream["externalSubtitles"] = subs;
    stream["url"] = m_client->url(path).toString(QUrl::FullyEncoded);
    stream["start"] = m_start;
    stream["authorization"] = m_client->mediaAuthorization();
    emit ready(stream);
}

void PlaybackSession::findNext()
{
    const QString id = m_item["id"].toString(), series = m_item["seriesId"].toString();
    if (m_item["type"] != "Episode" || series.isEmpty())
        return;
    m_client->get("/Shows/" + series + "/Episodes",
                  {{"userId", m_client->userId()}, {"startItemId", id}, {"limit", "2"}, {"isMissing", "false"}}, this,
                  [this, id](const QJsonDocument &doc, const QString &) {
        const QJsonArray a = doc["Items"].toArray();
        if (m_item["id"] != id || a.size() < 2 || a[0]["Id"].toString() != id)
            return;
        m_next = ItemMapper::fromJson(a[1].toObject());
        emit nextItemChanged();
    });
}

void PlaybackSession::checkCanDelete()
{
    const QString id = m_item["id"].toString();
    m_client->get("/Items/" + id, {{"userId", m_client->userId()}}, this, [this, id](const QJsonDocument &doc, const QString &) {
        if (m_item["id"] != id)
            return;
        m_canDelete = doc["CanDelete"].toBool();
        emit canDeleteChanged();
    });
}

void PlaybackSession::started(double seconds)
{
    m_active = true;
    report("/Sessions/Playing", seconds, false);
}

void PlaybackSession::progress(double seconds, bool paused)
{
    if (m_active)
        report("/Sessions/Playing/Progress", seconds, paused);
}

void PlaybackSession::stopped(double seconds)
{
    ++m_generation; // drop a PlaybackInfo answer still on its way
    if (!m_active) {
        if (m_reports == 0)
            emit idle();
        return;
    }
    m_active = false;
    report("/Sessions/Playing/Stopped", seconds, false);
}

void PlaybackSession::report(const QString &path, double seconds, bool paused)
{
    const bool stop = path.endsWith("Stopped");
    const QString id = m_item["id"].toString();
    QJsonObject body{
        {"ItemId", id},
        {"MediaSourceId", m_sourceId},
        {"PlaySessionId", m_playSessionId},
        {"PositionTicks", qint64(qMax(0.0, seconds) * ItemMapper::TicksPerSecond)},
    };
    if (!stop) {
        body["CanSeek"] = true;
        body["IsPaused"] = paused;
        body["PlayMethod"] = m_transcoding ? "Transcode" : "DirectPlay";
    }
    ++m_reports;
    m_client->post(path, QJsonDocument(body), this, [this, stop, id](const QJsonDocument &, const QString &) {
        --m_reports;
        if (stop)
            m_client->notifyItemChanged(id);
        if (m_reports == 0 && !m_active)
            emit idle();
    });
}
