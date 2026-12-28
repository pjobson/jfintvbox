#pragma once
#include <QObject>

// Keeps the screen on while a video plays.
class IdleInhibitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
public:
    using QObject::QObject;
    ~IdleInhibitor() override { setActive(false); }
    bool active() const { return m_active; }
    void setActive(bool a);
signals:
    void activeChanged();
private:
    void inhibit();
    void inhibitFallback();
    void release();
    QString m_portalHandle;
    uint m_cookie = 0;
    bool m_active = false;
};
