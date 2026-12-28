#include "clockformat.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QLocale>

static const QString kService = QStringLiteral("org.freedesktop.portal.Desktop");
static const QString kPath = QStringLiteral("/org/freedesktop/portal/desktop");
static const QString kInterface = QStringLiteral("org.freedesktop.portal.Settings");
static const QString kGroup = QStringLiteral("org.gnome.desktop.interface"); // Cinnamon and others fill it in, too
static const QString kKey = QStringLiteral("clock-format");

ClockFormat::ClockFormat(QObject *parent)
    : QObject(parent), m_format(QLocale().timeFormat(QLocale::ShortFormat))
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(kService, kPath, kInterface, "SettingChanged", this, SLOT(settingChanged(QString,QString,QDBusVariant)));
    auto m = QDBusMessage::createMethodCall(kService, kPath, kInterface, "Read");
    m << kGroup << kKey;
    auto *w = new QDBusPendingCallWatcher(bus.asyncCall(m), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        const QDBusPendingReply<QDBusVariant> r = *w;
        if (!r.isError())
            apply(r.value().variant());
    });
}

void ClockFormat::settingChanged(const QString &group, const QString &key, const QDBusVariant &value)
{
    if (group == kGroup && key == kKey)
        apply(value.variant());
}

void ClockFormat::apply(const QVariant &value)
{
    QVariant v = value;
    while (v.canConvert<QDBusVariant>()) // Read() wraps its answer twice
        v = v.value<QDBusVariant>().variant();
    const QString s = v.toString();
    const QString format = s == "24h" ? QStringLiteral("HH:mm") : s == "12h" ? QStringLiteral("h:mm AP") : m_format;
    if (format != m_format) {
        m_format = format;
        emit changed();
    }
}
