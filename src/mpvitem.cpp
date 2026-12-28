#include "mpvitem.h"
#include "gpu.h"
#include <QGuiApplication>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QQuickWindow>
#include <mpv/client.h>
#include <mpv/render_gl.h>
#include <stdexcept>

// Signals raised from mpv's own threads.
class MpvNotifier : public QObject {
    Q_OBJECT
signals:
    void events();
    void frame();
    void rendererReady();
};

// Shared by the item (GUI thread) and its renderer (render thread); the last
// one to let go destroys the player. The renderer frees its context first.
struct MpvCore {
    mpv_handle *mpv = nullptr;
    MpvNotifier *notifier = new MpvNotifier;
    ~MpvCore()
    {
        if (mpv) {
            mpv_set_wakeup_callback(mpv, nullptr, nullptr);
            mpv_terminate_destroy(mpv);
        }
        notifier->deleteLater();
    }
};

namespace {

class MpvRenderer : public QQuickFramebufferObject::Renderer {
public:
    explicit MpvRenderer(std::shared_ptr<MpvCore> core) : m_core(std::move(core)) {}
    ~MpvRenderer() override
    {
        if (m_ctx)
            mpv_render_context_free(m_ctx);
    }

    QOpenGLFramebufferObject *createFramebufferObject(const QSize &size) override
    {
        if (!m_ctx)
            createContext();
        return new QOpenGLFramebufferObject(size);
    }

    void render() override
    {
        if (!m_ctx)
            return;
        QOpenGLFramebufferObject *fbo = framebufferObject();
        mpv_opengl_fbo target{int(fbo->handle()), fbo->width(), fbo->height(), 0};
        int flip = 0, block = 0;
        mpv_render_param params[] = {{MPV_RENDER_PARAM_OPENGL_FBO, &target},
                                     {MPV_RENDER_PARAM_FLIP_Y, &flip},
                                     {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME, &block},
                                     {MPV_RENDER_PARAM_INVALID, nullptr}};
        mpv_render_context_render(m_ctx, params);
    }

private:
    void createContext()
    {
        mpv_opengl_init_params gl{
            [](void *, const char *name) -> void * {
                return reinterpret_cast<void *>(QOpenGLContext::currentContext()->getProcAddress(name));
            }, nullptr};
        // mpv needs the display connection for zero-copy hardware decoding.
        mpv_render_param display{MPV_RENDER_PARAM_INVALID, nullptr};
#if QT_CONFIG(xcb)
        if (auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>())
            display = {MPV_RENDER_PARAM_X11_DISPLAY, x11->display()};
#endif
#if QT_CONFIG(wayland)
        if (auto *wl = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>())
            display = {MPV_RENDER_PARAM_WL_DISPLAY, wl->display()};
#endif
        mpv_render_param params[] = {{MPV_RENDER_PARAM_API_TYPE, const_cast<char *>(MPV_RENDER_API_TYPE_OPENGL)},
                                     {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl},
                                     display,
                                     {MPV_RENDER_PARAM_INVALID, nullptr}};
        if (const int e = mpv_render_context_create(&m_ctx, m_core->mpv, params); e < 0) {
            qCritical("Can't create the mpv renderer: %s", mpv_error_string(e));
            m_ctx = nullptr;
            return;
        }
        mpv_render_context_set_update_callback(m_ctx,
            [](void *n) { emit static_cast<MpvNotifier *>(n)->frame(); }, m_core->notifier);
        emit m_core->notifier->rendererReady();
    }

    std::shared_ptr<MpvCore> m_core;
    mpv_render_context *m_ctx = nullptr;
};

QVariant toVariant(const mpv_node &n)
{
    switch (n.format) {
    case MPV_FORMAT_STRING: return QString::fromUtf8(n.u.string);
    case MPV_FORMAT_FLAG: return bool(n.u.flag);
    case MPV_FORMAT_INT64: return qlonglong(n.u.int64);
    case MPV_FORMAT_DOUBLE: return n.u.double_;
    case MPV_FORMAT_NODE_ARRAY: {
        QVariantList l;
        for (int i = 0; i < n.u.list->num; ++i)
            l << toVariant(n.u.list->values[i]);
        return l;
    }
    case MPV_FORMAT_NODE_MAP: {
        QVariantMap m;
        for (int i = 0; i < n.u.list->num; ++i)
            m[QString::fromUtf8(n.u.list->keys[i])] = toVariant(n.u.list->values[i]);
        return m;
    }
    default: return {};
    }
}

QString trackTitle(const QVariantMap &t)
{
    const QString title = t["title"].toString();
    // Titles of external files come from the server and are already complete.
    if (t["external"].toBool() && !title.isEmpty())
        return title;
    const QString lang = t["lang"].toString();
    QString language = lang.isEmpty() ? QString() : QLocale::languageToString(QLocale::codeToLanguage(lang));
    if (language == "C" || language == "Unknown" || language == "Default")
        language = lang;
    QStringList parts;
    for (const QString &s : {language, title})
        if (!s.isEmpty() && !parts.contains(s))
            parts << s;
    if (parts.isEmpty())
        parts << MpvItem::tr("Track %1").arg(t["id"].toInt());
    parts << t["codec"].toString().toUpper();
    const int ch = t["demux-channel-count"].toInt();
    if (ch > 0)
        parts << (ch == 1 ? MpvItem::tr("Mono") : ch == 2 ? MpvItem::tr("Stereo") : MpvItem::tr("%1 channels").arg(ch));
    return parts.join(QStringLiteral(" · "));
}

} // namespace

MpvItem::MpvItem(QQuickItem *parent) : QQuickFramebufferObject(parent), m_core(std::make_shared<MpvCore>())
{
    setMirrorVertically(false);
    mpv_handle *mpv = m_core->mpv = mpv_create();
    if (!mpv)
        qFatal("Can't create an mpv instance");

    const std::pair<const char *, const char *> options[] = {
        {"vo", "libmpv"}, {"config", "no"}, {"idle", "yes"},
        {"load-scripts", "no"}, {"input-default-bindings", "no"}, {"input-vo-keyboard", "no"},
        {"sub-auto", "no"}, {"audio-file-auto", "no"}, {"audio-client-name", "JFin TV Box"},
        // Without a sound device, play silently instead of failing.
        {"audio-fallback-to-null", "yes"},
        {"cache", "yes"}, {"demuxer-max-bytes", "150MiB"}, {"demuxer-max-back-bytes", "50MiB"},
        {"network-timeout", "30"}, {"user-agent", "JFinTVBox/" APP_VERSION},
        // Never let a media file or playlist point the player at local files.
        {"load-unsafe-playlists", "no"},
    };
    for (const auto &[name, value] : options)
        if (const int e = mpv_set_option_string(mpv, name, value); e < 0)
            qWarning("mpv option %s: %s", name, mpv_error_string(e));
    // The CPU has enough to do with decoding; use the cheapest scaling.
    if (!hasGpu())
        mpv_set_option_string(mpv, "profile", "fast");
    if (qEnvironmentVariableIsSet("JFINTVBOX_MPV_LOG")) {
        mpv_set_option_string(mpv, "terminal", "yes");
        mpv_set_option_string(mpv, "msg-level", qgetenv("JFINTVBOX_MPV_LOG").constData());
    }
    if (const int e = mpv_initialize(mpv); e < 0)
        qFatal("Can't start mpv: %s", mpv_error_string(e));

    mpv_observe_property(mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(mpv, 0, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 0, "paused-for-cache", MPV_FORMAT_FLAG);
    mpv_observe_property(mpv, 0, "track-list", MPV_FORMAT_NODE);

    connect(m_core->notifier, &MpvNotifier::events, this, &MpvItem::drainEvents, Qt::QueuedConnection);
    connect(m_core->notifier, &MpvNotifier::frame, this, &QQuickItem::update, Qt::QueuedConnection);
    connect(m_core->notifier, &MpvNotifier::rendererReady, this, [this] {
        m_rendererReady = true;
        loadPending();
    }, Qt::QueuedConnection);
    mpv_set_wakeup_callback(mpv, [](void *n) { emit static_cast<MpvNotifier *>(n)->events(); }, m_core->notifier);
}

MpvItem::~MpvItem()
{
    disconnect(m_core->notifier, nullptr, this, nullptr);
    command({"stop"});
}

QQuickFramebufferObject::Renderer *MpvItem::createRenderer() const { return new MpvRenderer(m_core); }

void MpvItem::command(const QStringList &args)
{
    QList<QByteArray> bytes;
    for (const QString &a : args)
        bytes << a.toUtf8();
    QList<const char *> ptrs;
    for (const QByteArray &b : std::as_const(bytes))
        ptrs << b.constData();
    ptrs << nullptr;
    mpv_command_async(m_core->mpv, 0, ptrs.data());
}

void MpvItem::set(const char *name, const QVariant &value)
{
    const QString s = value.typeId() == QMetaType::Bool ? (value.toBool() ? "yes" : "no") : value.toString();
    if (const int e = mpv_set_property_string(m_core->mpv, name, s.toUtf8().constData()); e < 0)
        qWarning("mpv property %s: %s", name, mpv_error_string(e));
}

void MpvItem::load(const QVariantMap &stream, const QVariantMap &options)
{
    setLoaded(false);
    m_position = stream["start"].toDouble();
    emit positionChanged();
    m_options = options;
    m_pending = stream;
    loadPending();
}

void MpvItem::loadPending()
{
    // Without a render context mpv would give up on the video track.
    if (!m_rendererReady || m_pending.isEmpty())
        return;
    m_stream = std::exchange(m_pending, {});
    set("http-header-fields", "Authorization: " + m_stream["authorization"].toString());
    // Named one by one because "auto" also tries the obsolete VDPAU.
    set("hwdec", hasGpu() && m_options["hardwareDecoding"].toBool() ? "nvdec,vaapi,nvdec-copy,vaapi-copy" : "no");
    set("sub-scale", m_options["subtitleSize"].toDouble() / 100);
    set("start", m_stream["start"].toDouble());
    set("aid", "auto");
    set("sid", "no");
    set("pause", false);
    command({"loadfile", m_stream["url"].toString(), "replace"});
}

void MpvItem::fileLoaded()
{
    // Select what the server picked according to the user's preferences.
    const bool wantSubs = m_options["subtitles"].toBool();
    mpv_node node;
    if (mpv_get_property(m_core->mpv, "track-list", MPV_FORMAT_NODE, &node) >= 0) {
        const QVariantList tracks = toVariant(node).toList();
        mpv_free_node_contents(&node);
        for (const QVariant &v : tracks) {
            const QVariantMap t = v.toMap();
            const int ff = t.value("ff-index", -1).toInt();
            if (t["type"] == "audio" && ff == m_stream["audio"].toInt())
                set("aid", t["id"]);
            else if (t["type"] == "sub" && wantSubs && ff == m_stream["subtitle"].toInt())
                set("sid", t["id"]);
        }
    }
    for (const QVariant &v : m_stream["externalSubtitles"].toList()) {
        const QVariantMap s = v.toMap();
        command({"sub-add", s["url"].toString(), wantSubs && s["selected"].toBool() ? "select" : "auto",
                 s["title"].toString(), s["language"].toString()});
    }
    setLoaded(true);
}

void MpvItem::drainEvents()
{
    while (true) {
        mpv_event *e = mpv_wait_event(m_core->mpv, 0);
        if (e->event_id == MPV_EVENT_NONE)
            return;
        if (e->event_id == MPV_EVENT_PROPERTY_CHANGE) {
            propertyChanged(static_cast<mpv_event_property *>(e->data));
        } else if (e->event_id == MPV_EVENT_FILE_LOADED) {
            fileLoaded();
        } else if (e->event_id == MPV_EVENT_END_FILE) {
            const auto *end = static_cast<mpv_event_end_file *>(e->data);
            if (end->reason == MPV_END_FILE_REASON_EOF) {
                setLoaded(false);
                emit finished();
            } else if (end->reason == MPV_END_FILE_REASON_ERROR) {
                const QString message = QString::fromUtf8(mpv_error_string(end->error));
                setLoaded(false);
                emit failed(message);
            }
        }
    }
}

void MpvItem::propertyChanged(mpv_event_property *p)
{
    const QByteArrayView name(p->name);
    if (name == "track-list" && p->format == MPV_FORMAT_NODE) {
        m_audio.clear();
        m_subs.clear();
        for (const QVariant &v : toVariant(*static_cast<mpv_node *>(p->data)).toList()) {
            const QVariantMap t = v.toMap();
            const QVariantMap track{{"id", t["id"]}, {"title", trackTitle(t)}, {"selected", t["selected"]}};
            if (t["type"] == "audio")
                m_audio << track;
            else if (t["type"] == "sub")
                m_subs << track;
        }
        emit tracksChanged();
    } else if (p->format == MPV_FORMAT_DOUBLE) {
        const double v = *static_cast<double *>(p->data);
        if (name == "time-pos") {
            // Ignore the tail of the previous file while another one loads.
            if (m_loaded) {
                m_position = v;
                emit positionChanged();
            }
        } else {
            m_duration = v;
            emit durationChanged();
        }
    } else if (p->format == MPV_FORMAT_FLAG) {
        const bool v = *static_cast<int *>(p->data);
        if (name == "pause") {
            m_paused = v;
            emit pausedChanged();
        } else {
            m_buffering = v;
            emit bufferingChanged();
        }
    }
}

void MpvItem::setLoaded(bool l)
{
    if (m_loaded != l) {
        m_loaded = l;
        emit loadedChanged();
    }
}

void MpvItem::stop()
{
    m_pending.clear();
    setLoaded(false);
    command({"stop"});
}

void MpvItem::setPaused(bool p) { set("pause", p); }
void MpvItem::setAudioTrack(int id) { set("aid", id); }
void MpvItem::setSubtitleTrack(int id) { set("sid", id > 0 ? QVariant(id) : QVariant("no")); }

void MpvItem::seek(double seconds)
{
    if (!m_loaded)
        return;
    m_position = seconds;
    emit positionChanged();
    command({"seek", QString::number(seconds, 'f', 2), "absolute"});
}

#include "mpvitem.moc"
