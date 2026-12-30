#include "backend.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>

Backend::Backend(QObject *parent) : QObject(parent) {
    timer.setSingleShot(true);
    connect(&timer, &QTimer::timeout, this, [this] {
        worker.kill();
        emit busyChanged();
        emit answer("Calculation timed out. Memory reset.", true);
    });
    connect(&worker, &QProcess::errorOccurred, this, [this] {
        finish(worker.errorString(), true);
    });
    connect(&worker, &QProcess::readyReadStandardOutput, this, [this] {
        if (!worker.canReadLine()) return;
        const auto reply = QJsonDocument::fromJson(worker.readLine()).object();
        const bool error = !reply.contains("result");
        finish(reply[error ? "error" : "result"].toString(), error);
    });
}

Backend::~Backend() {
    worker.kill();
    worker.waitForFinished(1000);
}

void Backend::finish(const QString &text, bool error) {
    if (!busy()) return;
    timer.stop();
    emit busyChanged();
    emit answer(text, error);
}

void Backend::calculate(QString mode, QString input, QString angle, QString display) {
    if (busy()) return;
    timer.start(5000);
    emit busyChanged();
    if (worker.state() == QProcess::NotRunning) {
        const auto dir = QCoreApplication::applicationDirPath();
        const auto engine = dir.endsWith("/build") ? dir + "/../engine.cjs" : dir + "/../lib/bakercalc/engine.cjs";
        worker.start("/usr/bin/node", {"--max-old-space-size=192", engine});
    }
    const QJsonObject request{{"mode", mode}, {"input", input}, {"angle", angle}, {"display", display}};
    worker.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
}
