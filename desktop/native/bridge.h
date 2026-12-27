#pragma once
#include <QtCore>
#include <functional>

// One child owns the controller and reads requests in order. Never queue a
// preview behind another frame. State changes may arrive while painting it.
class Bridge : public QObject {
    QProcess worker;
    QByteArray bytes;
    using Reply = std::function<void(const QJsonObject &, const QByteArray &)>;
    QQueue<Reply> pending;
    bool stopped = false;

    void fail(const QString &message) {
        if (stopped) return;
        stopped = true;
        pending.clear();
        failed(message);
    }

    void read() {
        bytes += worker.readAllStandardOutput();
        while (bytes.size() >= 8) {
            const auto jsonLength = qFromBigEndian<quint32>(bytes.constData());
            const auto imageLength = qFromBigEndian<quint32>(bytes.constData() + 4);
            if (jsonLength > 1024*1024 || imageLength > 40*1024*1024 || pending.isEmpty()) {
                fail("Invalid reply from the controller.");
                return;
            }
            const auto length = 8 + jsonLength + imageLength;
            if (bytes.size() < length) return;
            auto document = QJsonDocument::fromJson(bytes.mid(8, jsonLength));
            if (!document.isObject()) {
                fail("Invalid controller data.");
                return;
            }
            auto data = bytes.mid(8 + jsonLength, imageLength);
            bytes.remove(0, length);
            const auto reply = pending.dequeue();
            reply(document.object(), data);
        }
    }

public:
    static constexpr int previewOffset=54; // top-down 32-bit BMP
    std::function<void(QString)> failed;

    Bridge() {
        worker.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        connect(&worker, &QProcess::readyReadStandardOutput, this, &Bridge::read);
        connect(&worker, &QProcess::errorOccurred, this, [this] {
            fail("Controller error. " + worker.errorString());
        });
        connect(&worker, &QProcess::finished, this, [this] {
            fail("Controller closed. Please restart asciispace.");
        });
    }

    void start(const QString &node, const QString &script) {
        worker.start(node, {script});
    }

    bool idle() const { return pending.isEmpty(); }

    void send(const QJsonObject &request, Reply reply) {
        if (stopped) return;
        pending.enqueue(std::move(reply));
        if (worker.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n') < 0)
            fail("Cannot reach the controller.");
    }

    ~Bridge() override {
        stopped = true;
        disconnect(&worker, nullptr, this, nullptr);
        worker.closeWriteChannel();
        if (worker.state() != QProcess::NotRunning && !worker.waitForFinished(1500)) {
            worker.kill();
            worker.waitForFinished(1000);
        }
    }
};
