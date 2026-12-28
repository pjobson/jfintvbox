#include "inputfilter.h"
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWindow>

InputFilter::InputFilter(QObject *parent) : QObject(parent)
{
    m_idle.setSingleShot(true);
    m_idle.setInterval(4000);
    connect(&m_idle, &QTimer::timeout, this, [this] { setActive(false); });
    QGuiApplication::setOverrideCursor(Qt::BlankCursor);
}

void InputFilter::setActive(bool a)
{
    if (a)
        m_idle.start();
    if (m_active == a)
        return;
    m_active = a;
    if (a)
        QGuiApplication::restoreOverrideCursor();
    else
        QGuiApplication::setOverrideCursor(Qt::BlankCursor);
    emit pointerActiveChanged();
}

static int mapped(int key)
{
    switch (key) {
    case Qt::Key_Backspace: case Qt::Key_Back: case Qt::Key_Cancel: case Qt::Key_Exit:
        return Qt::Key_Escape;
    case Qt::Key_Enter: case Qt::Key_Select: case Qt::Key_Yes:
        return Qt::Key_Return;
    default:
        return key;
    }
}

bool InputFilter::eventFilter(QObject *watched, QEvent *event)
{
    // Look at events entering a window only, not at their way through the items.
    if (!watched->isWindowType())
        return false;
    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::KeyRelease: {
        auto *k = static_cast<QKeyEvent *>(event);
        if (k->type() == QEvent::KeyPress) {
            setActive(false);
            emit activity();
        }
        const int key = mapped(k->key());
        // Holding OK or Back must not trigger it over and over.
        if (k->isAutoRepeat() && (key == Qt::Key_Return || key == Qt::Key_Escape))
            return true;
        if (key == k->key())
            return false;
        QKeyEvent replacement(k->type(), key, Qt::NoModifier, QString(), false);
        QCoreApplication::sendEvent(watched, &replacement);
        return true;
    }
    case QEvent::MouseMove: {
        const QPointF p = static_cast<QMouseEvent *>(event)->globalPosition();
        if (m_last.x() < 0)
            m_last = p; // the position the pointer already had at startup
        // An air mouse is never perfectly still in the hand.
        if ((p - m_last).manhattanLength() < (m_active ? 1 : 6))
            return false;
        m_last = p;
        setActive(true);
        emit activity();
        return false;
    }
    case QEvent::MouseButtonPress:
    case QEvent::Wheel:
        setActive(true);
        emit activity();
        return false;
    default:
        return false;
    }
}
