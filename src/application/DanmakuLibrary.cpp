#include "application/DanmakuLibrary.h"
#include "infrastructure/MediaTitle.h"
#include <QRegularExpression>
#include <cmath>
#include "infrastructure/ChineseConverter.h"
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRunnable>
#include <QUrlQuery>
#include <cmath>
#include <utility>

namespace {
constexpr qint64 responseLimit = 64LL * 1024 * 1024;
QString identifier(const QJsonValue& value) {
    if (value.isString()) {
        bool ok{}; const auto id = value.toString().toLongLong(&ok);
        return ok && id > 0 ? QString::number(id) : QString();
    }
    const auto id = value.toInteger(-1);
    return id > 0 ? QString::number(id) : QString();
}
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

DanmakuLibrary::DanmakuLibrary(QString cacheRoot, QObject* parent, int timeoutMs, bool scanOnStart)
    : QObject(parent), directory_(QDir(cacheRoot).filePath("danmaku")), network_(this), timeoutMs_(timeoutMs) {
    worker_.setMaxThreadCount(1);
    scanner_.setMaxThreadCount(1);
    deadline_.setSingleShot(true);
    connect(&deadline_, &QTimer::timeout, this, [this] {
        if (!reply_) return;
        auto* reply = reply_.data();
        reply_ = nullptr;
        disconnect(reply, nullptr, this, nullptr);
        reply->abort(); reply->deleteLater();
        nextAttempt(QStringLiteral("请求超时，请重试"));
    });
    if (scanOnStart) refreshCache();
}
DanmakuLibrary::~DanmakuLibrary() {
    invalidate();
    ++scanGeneration_;
    scannerStop_.request_stop(); scanner_.clear();
    worker_.waitForDone(); scanner_.waitForDone();
    pendingScan_.reset();
}
void DanmakuLibrary::invalidate() {
    ++generation_;
    attempt_ = {}; attemptErrors_.clear(); attemptIndex_ = -1;
    deadline_.stop();
    if (reply_) {
        auto* reply = reply_.data(); reply_ = nullptr;
        disconnect(reply, nullptr, this, nullptr);
        reply->abort(); reply->deleteLater();
    }
    workerStop_.request_stop(); worker_.clear();
    pending_.reset(); ready_.reset();
    busy_ = false; progress_ = -1;
}
void DanmakuLibrary::cancel() {
    const bool wasBusy = busy_;
    invalidate();
    if (wasBusy) { status_ = QStringLiteral("已取消"); statusHint_ = false; }
    emit changed();
}
void DanmakuLibrary::begin(const QString& status, bool sourceLoad, Operation operation) {
    emit operationStarted();
    invalidate();
    operation_ = operation;
    busy_ = true; status_ = status; statusHint_ = false; error_.clear();
    if (sourceLoad) emit sourceLoadStarted();
    emit changed();
}
void DanmakuLibrary::fail(const QString& error) {
    busy_ = false; progress_ = -1; error_ = error; status_ = QStringLiteral("操作失败"); statusHint_ = false;
    emit operationFailed(error);
    emit changed();
}
void DanmakuLibrary::setServers(const QStringList& addresses) {
    QStringList servers;
    for (const auto& address : addresses) {
        auto normalized = normalizeDanmakuServer(address);
        while (normalized.endsWith('/')) normalized.chop(1);
        if (normalized.isEmpty() || servers.contains(normalized)) return;
        servers.append(normalized);
    }
    if (servers_ == servers) return;
    invalidate(); servers_ = servers; server_.clear();
    animeId_.clear(); episodeId_.clear(); animes_.clear(); episodes_.clear(); error_.clear();
    statusHint_ = !servers_.isEmpty();
    status_ = servers_.isEmpty() ? QStringLiteral("请先在设置中配置在线弹幕服务器") : QStringLiteral("请输入番剧名称");
    emit changed(); emit cacheChanged();
}
void DanmakuLibrary::startAttempts(std::function<void()> attempt) {
    attempt_ = std::move(attempt); attemptIndex_ = -1; attemptErrors_.clear();
    operationStatus_ = status_;
    nextAttempt();
}
void DanmakuLibrary::nextAttempt(const QString& reason) {
    if (!attempt_ || !busy_) return;
    if (!reason.isEmpty()) attemptErrors_.append(server_ + QStringLiteral("：") + reason);
    if (++attemptIndex_ >= servers_.size()) {
        attempt_ = {};
        fail(attemptErrors_.isEmpty() ? QStringLiteral("请先在设置中配置在线弹幕服务器")
                                     : attemptErrors_.join('\n'));
        return;
    }
    server_ = servers_[attemptIndex_]; progress_ = -1;
    statusHint_ = false;
    status_ = operationStatus_ + QStringLiteral("（%1/%2）\n%3").arg(attemptIndex_ + 1).arg(servers_.size()).arg(server_);
    const auto generation = generation_;
    emit changed();
    if (generation != generation_ || !busy_ || !attempt_) return;
    // Copy before invoking: a synchronous failure may release the stored callback.
    const auto attempt = attempt_;
    attempt();
}
void DanmakuLibrary::request(const QString& path, const QString& query,
                            std::function<void(QByteArray)> completed) {
    if (server_.isEmpty()) { fail(QStringLiteral("请先在设置中配置在线弹幕服务器")); return; }
    QUrl url(server_ + path);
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
        progress_ = total > 0 ? static_cast<int>(std::min<qint64>(100, 100 * received / total)) : -1;
        emit changed();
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
            if (!error.isEmpty()) { nextAttempt(error); return; }
            completed(std::move(*bytes));
        });
    deadline_.start(timeoutMs_);
}
void DanmakuLibrary::work(std::function<Work(std::stop_token)> action, std::function<void(Work)> completed) {
    workerStop_.request_stop(); worker_.clear(); workerStop_ = std::stop_source{};
    const auto generation = generation_;
    pending_ = std::make_shared<Work>();
    worker_.start(QRunnable::create([this, generation, pending = pending_, action = std::move(action),
                            stop = workerStop_.get_token(), completed = std::move(completed)]() mutable {
        *pending = action(stop);
        if (stop.stop_requested()) return;
        QMetaObject::invokeMethod(this, [this, generation, weak = std::weak_ptr<Work>(pending),
                                         completed = std::move(completed)]() mutable {
            if (generation != generation_) return;
            const auto result = weak.lock();
            if (!result) return;
            pending_.reset();
            completed(std::move(*result));
        }, Qt::QueuedConnection);
    }));
}
void DanmakuLibrary::searchAnime(const QString& keyword) {
    if (searchKeyword_ != keyword.trimmed()) {
        searchKeyword_ = keyword.trimmed();
        emit searchKeywordChanged();
    }
    requestedEpisodeTitle_.clear(); requestedEpisodeNumber_ = 0;
    begin(QStringLiteral("正在搜索番剧…"), false, Operation::Search);
    animeId_.clear(); episodeId_.clear(); animes_.clear(); episodes_.clear(); emit changed(); emit cacheChanged();
    const auto trimmed = keyword.trimmed();
    if (trimmed.isEmpty()) { fail(QStringLiteral("请输入番剧名称")); return; }
    if (trimmed.size() > 512) { fail(QStringLiteral("搜索关键词过长")); return; }

    // 弹弹play 兼容服务的番剧库以简体中文为主；将关键词自动归一化为简体，可确保繁体搜索词精准命中
    const auto queryKeyword = danmax::toSimplified(trimmed);
    QUrlQuery query; query.addQueryItem("keyword", queryKeyword);
    startAttempts([this, query] { request("/api/v2/search/anime", query.query(QUrl::FullyEncoded), [this](QByteArray bytes) {
        work([bytes = std::move(bytes)](std::stop_token stop) {
            Work output;
            const auto doc = QJsonDocument::fromJson(bytes);
            const auto object = doc.object();
            if (!doc.isObject() || !object.value("animes").isArray() ||
                (object.contains("success") && !object.value("success").toBool(true))) {
                output.error = QStringLiteral("搜索响应格式错误或服务返回失败"); return output;
            }
            for (const auto& value : object.value("animes").toArray()) {
                if (stop.stop_requested()) return Work{};
                const auto anime = value.toObject();
                const auto id = identifier(anime.value("animeId"));
                const auto title = anime.value("animeTitle").toString().trimmed();
                if (!id.isEmpty() && !title.isEmpty()) {
                    QVariantMap item{{"id", id}, {"title", title}};
                    if (anime.contains("imageUrl")) item["imageUrl"] = anime.value("imageUrl").toString();
                    if (anime.contains("rating")) item["rating"] = anime.value("rating").toDouble();
                    if (anime.contains("episodeCount")) item["episodeCount"] = anime.value("episodeCount").toInt();
                    if (anime.contains("startDate")) item["startDate"] = anime.value("startDate").toString();
                    if (anime.contains("typeDescription")) item["typeDescription"] = anime.value("typeDescription").toString();
                    output.list.append(item);
                }
            }
            return output;
        }, [this](Work output) {
            if (!output.error.isEmpty()) { nextAttempt(output.error); return; }
            if (output.list.isEmpty()) { nextAttempt(QStringLiteral("没有可用结果")); return; }
            attempt_ = {};
            animes_ = std::move(output.list); busy_ = false;
            status_ = QStringLiteral("请选择番剧"); statusHint_ = true; progress_ = -1;
            emit changed();
            if (!requestedEpisode().isEmpty()) {
                QString match;
                int count = 0;
                for (const auto& value : animes_) {
                    const auto item = value.toMap();
                    if (canonicalAnimeTitle(item.value("title").toString()) == canonicalAnimeTitle(searchKeyword_)) {
                        match = item.value("id").toString(); ++count;
                    }
                }
                if (count == 1) selectAnime(match);
                else if (count == 0 && animes_.size() == 1)
                    selectAnimeChecked(animes_.first().toMap().value("id").toString(), true);
            }
        });
    }); });
}
QString DanmakuLibrary::requestedEpisode() const {
    if (requestedEpisodeNumber_ > 0)
        return QStringLiteral("待匹配第 %1 话：%2").arg(requestedEpisodeNumber_).arg(requestedEpisodeTitle_);
    return requestedEpisodeTitle_;
}
void DanmakuLibrary::searchAnimeForEpisode(const QString& keyword, const QString& episodeTitle, double episodeNumber) {
    searchAnime(keyword);
    requestedEpisodeTitle_ = episodeTitle.trimmed().left(512);
    requestedEpisodeNumber_ = std::isfinite(episodeNumber) && episodeNumber > 0 ? episodeNumber : 0;
    emit changed();
}
void DanmakuLibrary::loadKnownAnime(const QVariantMap& metadata, double episodeNumber) {
    searchKeyword_ = metadata.value("animeTitle").toString();
    requestedEpisodeTitle_.clear(); requestedEpisodeNumber_ = episodeNumber;
    animes_ = {QVariantMap{{"id", metadata.value("animeId")}, {"title", searchKeyword_}}};
    emit searchKeywordChanged();
    selectAnime(metadata.value("animeId").toString());
}
void DanmakuLibrary::loadKnownEpisode(const QVariantMap& metadata) {
    searchKeyword_ = metadata.value("animeTitle").toString();
    animeId_ = metadata.value("animeId").toString(); episodeId_ = metadata.value("episodeId").toString();
    requestedEpisodeTitle_.clear(); requestedEpisodeNumber_ = 0;
    animes_ = {QVariantMap{{"id", animeId_}, {"title", searchKeyword_}}};
    episodes_ = {QVariantMap{{"id", episodeId_}, {"title", metadata.value("episodeTitle")}, {"number", metadata.value("episodeNumber")}}};
    emit searchKeywordChanged();
    downloadEpisode();
}
void DanmakuLibrary::matchRequestedEpisode() {
    if (requestedEpisode().isEmpty()) return;
    QString match;
    int count = 0;
    for (const auto& value : episodes_) {
        const auto item = value.toMap();
        const auto title = item.value("title").toString().trimmed();
        double number = danmakuEpisodeNumber(title, item.value("number").toDouble());
        const bool exactTitle = !requestedEpisodeTitle_.isEmpty() && danmax::toSimplified(title) == danmax::toSimplified(requestedEpisodeTitle_);
        const bool matches = requestedEpisodeNumber_ > 0 && number > 0
            ? std::abs(number - requestedEpisodeNumber_) < 0.0001 : exactTitle;
        if (matches) { match = item.value("id").toString(); ++count; }
    }
    if (count == 1) { selectEpisode(match); downloadEpisode(); }
    else { status_ = QStringLiteral("未能唯一匹配所选集数，请手动选择剧集"); statusHint_ = false; emit changed(); }
}
void DanmakuLibrary::selectAnime(const QString& id) {
    selectAnimeChecked(id, false);
}
void DanmakuLibrary::selectAnimeChecked(const QString& id, bool verifyTitle) {
    bool found{};
    for (const auto& entry : animes_) if (entry.toMap().value("id").toString() == id) found = true;
    if (!found) return;
    begin(QStringLiteral("正在读取剧集…"), false, Operation::Episodes); animeId_ = id; episodeId_.clear(); episodes_.clear();
    emit changed(); emit cacheChanged();
    startAttempts([this, id, verifyTitle] { request("/api/v2/bangumi/" + id, {}, [this, verifyTitle](QByteArray bytes) {
        work([bytes = std::move(bytes)](std::stop_token stop) {
            Work output;
            const auto doc = QJsonDocument::fromJson(bytes); const auto object = doc.object();
            const auto bangumi = object.value("bangumi").toObject();
            for (const auto& value : bangumi.value("titles").toArray()) {
                const auto alias = value.toObject().value("title").toString();
                if (!alias.isEmpty() && alias.size() <= 512 && output.aliases.size() < 64) output.aliases.append(alias);
            }
            output.aliases.append(bangumi.value("animeTitle").toString());
            auto values = object.value("bangumi").toObject().value("episodes");
            if (!values.isArray()) values = object.value("episodes");
            if (!doc.isObject() || !values.isArray() ||
                (object.contains("success") && !object.value("success").toBool(true))) {
                output.error = QStringLiteral("剧集响应格式错误或服务返回失败"); return output;
            }
            for (const auto& value : values.toArray()) {
                if (stop.stop_requested()) return Work{};
                const auto episode = value.toObject(); const auto id = identifier(episode.value("episodeId"));
                if (id.isEmpty()) continue;
                auto title = episode.value("episodeTitle").toString().trimmed();
                if (title.isEmpty()) title = QStringLiteral("剧集 %1").arg(id);
                output.list.append(QVariantMap{{"id", id}, {"title", title}, {"number", episode.value("episodeNumber").toVariant()}});
            }
            return output;
        }, [this, verifyTitle](Work output) {
            if (!output.error.isEmpty()) { nextAttempt(output.error); return; }
            if (output.list.isEmpty()) { nextAttempt(QStringLiteral("没有可用结果")); return; }
            attempt_ = {};
            episodes_ = std::move(output.list); busy_ = false;
            status_ = QStringLiteral("请选择剧集"); statusHint_ = true; progress_ = -1;
            emit changed();
            if (verifyTitle) {
                const auto query = canonicalAnimeTitle(searchKeyword_);
                bool verified = false;
                for (const auto& alias : output.aliases) {
                    const auto name = canonicalAnimeTitle(alias);
                    if (name == query) { verified = true; break; }
                    // Only the standalone Japanese particle o/wo; do not fuzzy-match other words or seasons.
                    if (query.size() >= 16 &&
                        QRegularExpression(QStringLiteral("^[a-z0-9]+$")).match(name).hasMatch() &&
                        QRegularExpression(QStringLiteral("^[a-z0-9]+$")).match(query).hasMatch()) {
                        const auto romanized = [](QString title) {
                            return canonicalAnimeTitle(title.toCaseFolded().replace(
                                QRegularExpression(QStringLiteral("\\bo\\b")), QStringLiteral("wo")));
                        };
                        if (romanized(alias) == romanized(searchKeyword_)) verified = true;
                    }
                }
                if (!verified) { status_ = QStringLiteral("搜索结果的别名未能核实，请手动确认番剧和剧集"); statusHint_ = false; emit changed(); return; }
            }
            matchRequestedEpisode();
        });
    }); });
}
void DanmakuLibrary::setSearchKeyword(const QString& keyword) {
    searchKeyword_ = keyword.left(512); emit searchKeywordChanged();
}
void DanmakuLibrary::clearSelection() {
    cancel(); animeId_.clear(); episodeId_.clear(); animes_.clear(); episodes_.clear(); error_.clear();
    requestedEpisodeTitle_.clear(); requestedEpisodeNumber_ = 0; emit changed();
}
void DanmakuLibrary::selectEpisode(const QString& id) {
    for (const auto& entry : episodes_) {
        if (entry.toMap().value("id").toString() != id) continue;
        cancel(); episodeId_ = id; error_.clear(); status_ = QStringLiteral("可载入所选剧集的弹幕"); statusHint_ = false;
        requestedEpisodeTitle_.clear(); requestedEpisodeNumber_ = 0;
        emit changed(); emit cacheChanged(); return;
    }
}
QVariantMap DanmakuLibrary::episodeMetadata() const {
    QVariantMap metadata{{"server", server_}, {"animeId", animeId_}, {"episodeId", episodeId_},
                         {"downloadedAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)}};
    for (const auto& entry : animes_) if (entry.toMap().value("id").toString() == animeId_) {
        metadata["animeTitle"] = entry.toMap().value("title");
        metadata["imageUrl"] = entry.toMap().value("imageUrl");
    }
    for (const auto& entry : episodes_) if (entry.toMap().value("id").toString() == episodeId_) {
        metadata["episodeTitle"] = entry.toMap().value("title");
        metadata["episodeNumber"] = danmakuEpisodeNumber(entry.toMap().value("title").toString(), entry.toMap().value("number").toDouble());
    }
    return metadata;
}
bool DanmakuLibrary::selectedCached() const {
    if (episodeId_.isEmpty()) return false;
    for (const auto& server : servers_) {
        const auto key = danmakuCacheKey(server, episodeId_.toLongLong());
        for (const auto& entry : entries_)
            if (entry.toMap().value("key") == key && entry.toMap().value("valid").toBool()) return true;
    }
    return false;
}
void DanmakuLibrary::downloadEpisode(bool refresh) {
    if (animeId_.isEmpty() || episodeId_.isEmpty() || servers_.isEmpty()) { fail(QStringLiteral("请先选择番剧与剧集")); return; }
    begin(refresh ? QStringLiteral("正在重新下载…") : QStringLiteral("正在检查缓存…"), true);
    const auto fetch = [this] { startAttempts([this] { fetchEpisode(episodeMetadata()); }); };
    if (refresh) { fetch(); return; }
    work([directory = directory_, servers = servers_, episode = episodeId_](std::stop_token stop) {
        Work output;
        for (const auto& server : servers) {
            if (stop.stop_requested()) return Work{};
            auto result = std::make_shared<OnlineDanmakuResult>(
                readCachedDanmaku(directory, danmakuCacheKey(server, episode.toLongLong()), stop));
            if (result->error.isEmpty() && !result->cancelled) { output.result = std::move(result); break; }
        }
        return output;
    }, [this, fetch](Work output) {
        if (output.result) acceptResult(std::move(output.result));
        else fetch();
    });
}
void DanmakuLibrary::fetchEpisode(QVariantMap metadata) {
    request("/api/v2/comment/" + metadata.value("episodeId").toString(), "withRelated=true&chConvert=0",
        [this, metadata](QByteArray bytes) {
            work([bytes = std::move(bytes), metadata, directory = directory_](std::stop_token stop) {
                Work output; output.result = std::make_shared<OnlineDanmakuResult>(parseOnlineDanmaku(bytes, stop));
                if (!output.result->error.isEmpty() || output.result->cancelled) return output;
                output.result->metadata = metadata;
                output.result->metadata["downloadedAt"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
                output.result->warning = saveCachedDanmaku(directory, *output.result, stop);
                output.result->cancelled = stop.stop_requested();
                return output;
            }, [this](Work output) {
                if (!output.result || output.result->cancelled) return;
                if (!output.result->error.isEmpty()) { nextAttempt(output.result->error); return; }
                attempt_ = {};
                acceptResult(std::move(output.result)); refreshCache();
            });
        });
}
void DanmakuLibrary::acceptResult(std::shared_ptr<OnlineDanmakuResult> result) {
    if (!result || result->cancelled) return;
    if (!result->error.isEmpty() || result->items.empty()) { fail(result->error.isEmpty() ? QStringLiteral("没有可播放的弹幕") : result->error); return; }
    busy_ = false; progress_ = -1; statusHint_ = false;
    QStringList details;
    if (result->invalid > 0) details.append(QStringLiteral("无效 %1 条").arg(result->invalid));
    if (result->unsupported > 0) details.append(QStringLiteral("不支持的模式 %1 条").arg(result->unsupported));
    if (result->duplicates > 0) details.append(QStringLiteral("去重 %1 条").arg(result->duplicates));
    status_ = QStringLiteral("已载入 %1 条弹幕").arg(result->items.size());
    if (!details.isEmpty()) status_ += QStringLiteral("（%1）").arg(details.join(QStringLiteral("，")));
    if (!result->warning.isEmpty()) { status_ += QStringLiteral("；已载入但缓存失败"); error_ = result->warning; }
    server_ = result->metadata.value("server").toString();
    ready_ = std::move(result);
    emit sourceReady(); emit changed();
}
std::shared_ptr<OnlineDanmakuResult> DanmakuLibrary::takeReadyResult() { return std::exchange(ready_, {}); }
void DanmakuLibrary::loadCached(const QString& key) {
    begin(QStringLiteral("正在载入缓存…"), true);
    work([directory = directory_, key](std::stop_token stop) {
        Work output; output.result = std::make_shared<OnlineDanmakuResult>(readCachedDanmaku(directory, key, stop)); return output;
    }, [this](Work output) { acceptResult(std::move(output.result)); });
}
void DanmakuLibrary::removeCached(const QString& key) {
    begin(QStringLiteral("正在删除缓存…"));
    work([directory = directory_, key](std::stop_token stop) {
        Work output;
        if (!stop.stop_requested()) output.error = deleteCachedDanmaku(directory, key);
        return output;
    }, [this](Work output) {
        if (!output.error.isEmpty()) fail(output.error);
        else { busy_ = false; status_ = QStringLiteral("缓存已删除；已载入的弹幕不受影响"); statusHint_ = false; emit changed(); }
        refreshCache();
    });
}
void DanmakuLibrary::refreshCache() {
    ++scanGeneration_; scannerStop_.request_stop(); scanner_.clear(); scannerStop_ = std::stop_source{};
    const auto generation = scanGeneration_;
    scanning_ = true; emit cacheChanged();
    pendingScan_ = std::make_shared<QVariantList>();
    scanner_.start(QRunnable::create([this, directory = directory_, generation, pending = pendingScan_, stop = scannerStop_.get_token()] {
        *pending = listCachedDanmaku(directory, stop);
        if (stop.stop_requested()) return;
        QMetaObject::invokeMethod(this, [this, generation, weak = std::weak_ptr<QVariantList>(pending)] {
            if (generation != scanGeneration_) return;
            const auto result = weak.lock(); if (!result) return;
            entries_ = std::move(*result); pendingScan_.reset(); scanning_ = false; emit cacheChanged();
        }, Qt::QueuedConnection);
    }));
}
