#pragma once
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QTimer>
#include <functional>

// A single operation visits servers in configuration order. Domain validation
// can reject a successful HTTP response and continue the same operation.
class DanmakuRequestScheduler final : public QObject {
    Q_OBJECT
public:
    explicit DanmakuRequestScheduler(int timeoutMs, QObject* parent = nullptr);
    ~DanmakuRequestScheduler() override;
    void start(QStringList servers, std::function<void()> attempt);
    void retry(const QString& reason);
    void cancel();
    void request(const QString& path, const QString& query, std::function<void(QByteArray)> completed);
signals:
    void attempting(const QString& server, qsizetype index, qsizetype count);
    void progressChanged(int percent);
    void exhausted(const QString& error);
private:
    QNetworkAccessManager network_;
    QPointer<QNetworkReply> reply_;
    QTimer deadline_;
    int timeoutMs_;
    quint64 generation_{};
    QStringList servers_, attemptErrors_;
    qsizetype attemptIndex_{-1};
    std::function<void()> attempt_;
};
