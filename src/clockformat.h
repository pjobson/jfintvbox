#pragma once
#include <QDBusVariant>
#include <QObject>

// The time format chosen in the desktop's settings (12 or 24 hours). Where the
// desktop doesn't tell, the language's usual format applies.
class ClockFormat : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString format READ format NOTIFY changed)
public:
    explicit ClockFormat(QObject *parent = nullptr);
    QString format() const { return m_format; }
signals:
    void changed();
private slots:
    void settingChanged(const QString &group, const QString &key, const QDBusVariant &value);
private:
    void apply(const QVariant &value);
    QString m_format;
};
