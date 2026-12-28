#pragma once
#include <QObject>
#include <QPointF>
#include <QTimer>

// Normalises the remote: Backspace and the Back keys act as Escape, OK keys as
// Return. Also tracks whether the pointer is in use, so that a cursor resting
// on the screen neither shows nor steals focus while the arrow keys are used.
class InputFilter : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool pointerActive READ pointerActive NOTIFY pointerActiveChanged)
public:
    explicit InputFilter(QObject *parent = nullptr);
    bool pointerActive() const { return m_active; }
    bool eventFilter(QObject *watched, QEvent *event) override;
signals:
    void pointerActiveChanged();
    void activity();
private:
    void setActive(bool a);
    QTimer m_idle;
    QPointF m_last{-1, -1};
    bool m_active = false;
};
