#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override;
    bool busy() const { return timer.isActive(); }
    Q_INVOKABLE void calculate(QString mode, QString input, QString angle, QString display);
signals:
    void busyChanged();
    void answer(QString text, bool error);
private:
    void finish(const QString &text, bool error);
    QProcess worker;
    QTimer timer;
};
