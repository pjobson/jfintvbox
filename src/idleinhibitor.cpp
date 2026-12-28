#include "idleinhibitor.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

static const QString kPortal = QStringLiteral("org.freedesktop.portal.Desktop");
static const QString kSaver = QStringLiteral("org.freedesktop.ScreenSaver");

static void closePortal(const QString &handle)
{
    QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(
        kPortal, handle, QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Close")));
}

static void uninhibit(uint cookie)
{
    auto m = QDBusMessage::createMethodCall(kSaver, "/org/freedesktop/ScreenSaver", kSaver, "UnInhibit");
    m << cookie;
    QDBusConnection::sessionBus().asyncCall(m);
}

void IdleInhibitor::setActive(bool a)
{
    if (m_active == a)
        return;
    m_active = a;
    a ? inhibit() : release();
    emit activeChanged();
}

void IdleInhibitor::inhibit()
{
    auto m = QDBusMessage::createMethodCall(kPortal, "/org/freedesktop/portal/desktop",
                                            "org.freedesktop.portal.Inhibit", "Inhibit");
    m << QString() << uint(8) /* idle */ << QVariantMap{{"reason", tr("Playing a video")}};
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        const QDBusPendingReply<QDBusObjectPath> r = *w;
        if (r.isError()) {
            if (m_active)
                inhibitFallback();
        } else if (m_active && m_portalHandle.isEmpty()) {
            m_portalHandle = r.value().path();
        } else {
            closePortal(r.value().path());
        }
    });
}

void IdleInhibitor::inhibitFallback()
{
    auto m = QDBusMessage::createMethodCall(kSaver, "/org/freedesktop/ScreenSaver", kSaver, "Inhibit");
    m << QStringLiteral(APP_ID) << tr("Playing a video");
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        w->deleteLater();
        const QDBusPendingReply<uint> r = *w;
        if (r.isError())
            qWarning("Can't keep the screen on: %s", qPrintable(r.error().message()));
        else if (m_active && m_cookie == 0)
            m_cookie = r.value();
        else
            uninhibit(r.value());
    });
}

void IdleInhibitor::release()
{
    if (!m_portalHandle.isEmpty())
        closePortal(m_portalHandle);
    if (m_cookie)
        uninhibit(m_cookie);
    m_portalHandle.clear();
    m_cookie = 0;
}
