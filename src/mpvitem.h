#pragma once
#include <QQuickFramebufferObject>
#include <QVariantList>
#include <memory>

struct MpvCore;
struct mpv_event_property;

// A video surface driven by libmpv.
class MpvItem : public QQuickFramebufferObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(double position READ position NOTIFY positionChanged)
    Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY bufferingChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    // Lists of {id, title, selected}.
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
public:
    explicit MpvItem(QQuickItem *parent = nullptr);
    ~MpvItem() override;
    Renderer *createRenderer() const override;

    double position() const { return m_position; }
    double duration() const { return m_duration; }
    bool paused() const { return m_paused; }
    bool buffering() const { return m_buffering; }
    bool loaded() const { return m_loaded; }
    QVariantList audioTracks() const { return m_audio; }
    QVariantList subtitleTracks() const { return m_subs; }
    void setPaused(bool p);

public slots:
    // options: hardwareDecoding, subtitles, subtitleSize
    void load(const QVariantMap &stream, const QVariantMap &options);
    void stop();
    void seek(double seconds);
    void setAudioTrack(int id);
    void setSubtitleTrack(int id); // 0 turns subtitles off

signals:
    void positionChanged();
    void durationChanged();
    void pausedChanged();
    void bufferingChanged();
    void loadedChanged();
    void tracksChanged();
    void finished();
    void failed(const QString &message);

private:
    void drainEvents();
    void propertyChanged(mpv_event_property *p);
    void fileLoaded();
    void setLoaded(bool l);
    void set(const char *name, const QVariant &value);
    void command(const QStringList &args);
    void loadPending();

    std::shared_ptr<MpvCore> m_core;
    QVariantMap m_stream, m_options, m_pending;
    QVariantList m_audio, m_subs;
    double m_position = 0, m_duration = 0;
    bool m_paused = false, m_buffering = false, m_loaded = false, m_rendererReady = false;
};
