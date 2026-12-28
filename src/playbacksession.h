#pragma once
#include <QObject>
#include <QVariantMap>

class AppSettings;
class JellyfinClient;
class QJsonObject;

// The server side of playing one video: asks how to play it, reports progress
// and finds the next episode. It doesn't know about mpv.
class PlaybackSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap item READ item NOTIFY itemChanged)
    Q_PROPERTY(QVariantMap nextItem READ nextItem NOTIFY nextItemChanged)
    // Whether the user may delete the current item from the server.
    Q_PROPERTY(bool canDelete READ canDelete NOTIFY canDeleteChanged)
    Q_PROPERTY(bool transcoding READ transcoding NOTIFY ready)
    // While transcoding the stream holds one audio track only, so the choice
    // comes from the server: a list of {id, title, selected}.
    Q_PROPERTY(QVariantList serverAudio READ serverAudio NOTIFY ready)
public:
    PlaybackSession(JellyfinClient *client, AppSettings *settings, QObject *parent = nullptr);

    QVariantMap item() const { return m_item; }
    QVariantMap nextItem() const { return m_next; }
    bool canDelete() const { return m_canDelete; }
    bool transcoding() const { return m_transcoding; }
    QVariantList serverAudio() const { return m_audio; }

    static QJsonObject deviceProfile();
    // Fills in url-independent stream facts from a MediaSourceInfo.
    static QVariantMap describeStreams(const QJsonObject &source, bool transcoding);

public slots:
    // startSeconds < 0 resumes where the user left off.
    void open(const QVariantMap &item, double startSeconds);
    // Reopens the current item, for a new audio track or after a direct play failure.
    void reopen(double seconds, int audioIndex, bool forceTranscode);
    void started(double seconds);
    void progress(double seconds, bool paused);
    void stopped(double seconds);

signals:
    void itemChanged();
    void nextItemChanged();
    void canDeleteChanged();
    // stream: url, start, authorization, externalSubtitles, audio, subtitle
    void ready(const QVariantMap &stream);
    void failed(const QString &message);
    // Every report has been delivered.
    void idle();

private:
    void request();
    void handleInfo(const QJsonObject &info);
    void findNext();
    void checkCanDelete();
    void report(const QString &path, double seconds, bool paused);

    JellyfinClient *m_client;
    AppSettings *m_settings;
    QVariantMap m_item, m_next;
    QVariantList m_audio;
    QString m_sourceId, m_playSessionId;
    double m_start = 0;
    int m_audioIndex = -1;
    int m_generation = 0;
    int m_reports = 0;
    bool m_forceTranscode = false;
    bool m_transcoding = false;
    bool m_canDelete = false;
    bool m_active = false; // the server has been told that playback started
};
