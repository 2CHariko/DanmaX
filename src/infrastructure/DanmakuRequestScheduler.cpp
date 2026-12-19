#include "infrastructure/DanmakuRequestScheduler.h"
#include <QNetworkRequest>
#include <algorithm>
#include <memory>
#include <utility>

namespace {
constexpr qint64 responseLimit = 64LL * 1024 * 1024;
QString friendlyNetworkError(const QNetworkReply* reply) {
    if (!reply) return QStringLiteral("网络请求失败，请检查网络连接后重试");
    qWarning().noquote() << QStringLiteral("在线弹幕网络请求失败（%1）：%2").arg(int(reply->error())).arg(reply->errorString());
    switch (reply->error()) {
    case QNetworkReply::TimeoutError:
    case QNetworkReply::OperationCanceledError:
        return QStringLiteral("网络请求超时，请重试");
    case QNetworkReply::ConnectionRefusedError:
        return QStringLiteral("服务器拒绝连接，请稍后重试或切换其他服务器");
    case QNetworkReply::RemoteHostClosedError:
        return QStringLiteral("服务器意外断开连接，请稍后重试");
    case QNetworkReply::HostNotFoundError:
        return QStringLiteral("无法解析服务器地址，请检查网络或服务器配置");
    case QNetworkReply::SslHandshakeFailedError:
        return QStringLiteral("安全连接（TLS）握手失败，请检查服务器证书或系统时间");
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::UnknownNetworkError:
        return QStringLiteral("网络连接中断或不可用，请检查网络后重试");
    default:
        return QStringLiteral("网络请求失败，请检查网络连接或切换其他服务器");
    }
}
} // namespace

DanmakuRequestScheduler::DanmakuRequestScheduler(int timeoutMs, QObject* parent)
    : QObject(parent), timeoutMs_(timeoutMs) {
    deadline_.setSingleShot(true);
    connect(&deadline_, &QTimer::timeout, this, [this] {
        if (!reply_) return;
        auto* reply = reply_.data();
        reply_ = nullptr;
        disconnect(reply, nullptr, this, nullptr);
        reply->abort(); reply->deleteLater();
        retry(QStringLiteral("请求超时，请重试"));
    });
}
DanmakuRequestScheduler::~DanmakuRequestScheduler() { cancel(); }
void DanmakuRequestScheduler::cancel() {
    ++generation_;
    attempt_ = {}; attemptErrors_.clear(); attemptIndex_ = -1;
    deadline_.stop();
    if (reply_) {
        auto* reply = reply_.data(); reply_ = nullptr;
        disconnect(reply, nullptr, this, nullptr);
        reply->abort(); reply->deleteLater();
    }
}
void DanmakuRequestScheduler::start(QStringList servers, std::function<void()> attempt) {
    cancel();
    servers_ = std::move(servers);
    attempt_ = std::move(attempt);
    retry({});
}
void DanmakuRequestScheduler::retry(const QString& reason) {
    if (!attempt_ || reply_) return;
    if (!reason.isEmpty()) attemptErrors_.append(servers_.at(attemptIndex_) + QStringLiteral("：") + reason);
    if (++attemptIndex_ >= servers_.size()) {
        attempt_ = {};
        const auto message = attemptErrors_.isEmpty() ? QStringLiteral("请先在设置中配置在线弹幕服务器")
                                                      : attemptErrors_.join('\n');
        emit exhausted(message);
        return;
    }
    const auto generation = generation_;
    const auto server = servers_.at(attemptIndex_);
    emit attempting(server, attemptIndex_ + 1, servers_.size());
    if (generation != generation_ || !attempt_) return;
    const auto attempt = attempt_;
    attempt();
}
void DanmakuRequestScheduler::request(const QString& path, const QString& query,
                                     std::function<void(QByteArray)> completed) {
    if (!attempt_ || reply_) return;
    QUrl url(servers_.at(attemptIndex_) + path);
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, "DanmaX/0.2");
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    request.setTransferTimeout(timeoutMs_);
    auto* reply = network_.get(request);
    reply_ = reply;
    reply->setReadBufferSize(256 * 1024);
    const auto generation = generation_;
    auto bytes = std::make_shared<QByteArray>();
    auto exceeded = std::make_shared<bool>(false);
    const auto consume = [reply, bytes, exceeded] {
        const auto chunk = reply->readAll();
        if (bytes->size() + chunk.size() > responseLimit ||
            reply->header(QNetworkRequest::ContentLengthHeader).toLongLong() > responseLimit) {
            *exceeded = true; reply->abort();
        } else bytes->append(chunk);
    };
    connect(reply, &QIODevice::readyRead, this, consume);
    connect(reply, &QNetworkReply::downloadProgress, this, [this, generation](qint64 received, qint64 total) {
        if (generation != generation_) return;
        emit progressChanged(total > 0 ? static_cast<int>(std::min<qint64>(100, 100 * received / total)) : -1);
    });
    connect(reply, &QNetworkReply::finished, this,
        [this, reply, generation, bytes, exceeded, consume, completed = std::move(completed)]() mutable {
            if (generation != generation_) { reply->deleteLater(); return; }
            deadline_.stop(); consume(); reply_ = nullptr;
            const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            QString error;
            if (*exceeded) error = QStringLiteral("响应超过 64 MiB 限制");
            else if (status == 401 || status == 403)
                error = QStringLiteral("服务需要认证；当前版本未提供账号登录，请选择允许匿名访问的兼容服务");
            else if (status != 200 && status != 0) error = QStringLiteral("服务返回 HTTP %1，请重试").arg(status);
            else if (reply->error() != QNetworkReply::NoError) error = friendlyNetworkError(reply);
            else if (status != 200) error = QStringLiteral("服务未返回有效响应，请重试");
            reply->deleteLater();
            if (!error.isEmpty()) { retry(error); return; }
            completed(std::move(*bytes));
        });
    deadline_.start(timeoutMs_);
}
