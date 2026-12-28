#pragma once
#include <QObject>
#include <QSettings>
#include <QVariantMap>

// Persistent settings. The file also holds the access token, so it is kept
// readable by the owner only.
class AppSettings : public QObject {
    Q_OBJECT
    // Maximum streaming bitrate in Mbit/s; 0 means "original quality".
    Q_PROPERTY(int maxBitrate READ maxBitrate WRITE setMaxBitrate NOTIFY changed)
    Q_PROPERTY(bool hardwareDecoding READ hardwareDecoding WRITE setHardwareDecoding NOTIFY changed)
    Q_PROPERTY(bool autoplayNext READ autoplayNext WRITE setAutoplayNext NOTIFY changed)
    Q_PROPERTY(bool subtitlesEnabled READ subtitlesEnabled WRITE setSubtitlesEnabled NOTIFY changed)
    // Percentage of the default subtitle size.
    Q_PROPERTY(int subtitleSize READ subtitleSize WRITE setSubtitleSize NOTIFY changed)
    Q_PROPERTY(bool fullscreen READ fullscreen WRITE setFullscreen NOTIFY changed)
    // How folders are sorted until the user sorts them; sortBy is one of
    // Jellyfin's names.
    Q_PROPERTY(QString sortBy READ sortBy WRITE setSortBy NOTIFY changed)
    Q_PROPERTY(bool sortDescending READ sortDescending WRITE setSortDescending NOTIFY changed)
public:
    explicit AppSettings(const QString &path = {}, QObject *parent = nullptr);

    int maxBitrate() const { return get("playback/maxBitrate", 0).toInt(); }
    bool hardwareDecoding() const { return get("playback/hardwareDecoding", true).toBool(); }
    bool autoplayNext() const { return get("playback/autoplayNext", true).toBool(); }
    bool subtitlesEnabled() const { return get("playback/subtitlesEnabled", true).toBool(); }
    int subtitleSize() const { return get("playback/subtitleSize", 100).toInt(); }
    bool fullscreen() const { return get("window/fullscreen", true).toBool(); }
    QString sortBy() const { return get("browsing/sortBy", "SortName").toString(); }
    bool sortDescending() const { return get("browsing/sortDescending", false).toBool(); }
    void setMaxBitrate(int v) { set("playback/maxBitrate", v); }
    void setHardwareDecoding(bool v) { set("playback/hardwareDecoding", v); }
    void setAutoplayNext(bool v) { set("playback/autoplayNext", v); }
    void setSubtitlesEnabled(bool v) { set("playback/subtitlesEnabled", v); }
    void setSubtitleSize(int v) { set("playback/subtitleSize", v); }
    void setFullscreen(bool v) { set("window/fullscreen", v); }
    void setSortBy(const QString &v) { set("browsing/sortBy", v); }
    void setSortDescending(bool v) { set("browsing/sortDescending", v); }

    // The sorting the user chose for one folder, or else the default.
    Q_INVOKABLE QVariantMap folderSort(const QString &id) const;
    Q_INVOKABLE void setFolderSort(const QString &id, const QString &sortBy, bool descending);

    QString deviceId();
    QString value(const char *key) const { return get(key, QString()).toString(); }
    void set(const char *key, const QVariant &v);
signals:
    void changed();
private:
    QVariant get(const char *key, const QVariant &def) const { return m_s.value(QLatin1String(key), def); }
    QSettings m_s;
};
