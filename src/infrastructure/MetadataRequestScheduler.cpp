#include "infrastructure/MetadataRequestScheduler.h"
#include "version.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <algorithm>

namespace {
constexpr qint64 maxResponse = AnimeMetadataParser::maxResponse;
}
MetadataRequestScheduler::MetadataRequestScheduler(MetadataCache& cache, int timeoutMs)
    : cache_(cache), timeoutMs_(timeoutMs) {
    worker_.setMaxThreadCount(1);
}
MetadataRequestScheduler::~MetadataRequestScheduler() {
    reset();
    worker_.waitForDone();
}
QString MetadataRequestScheduler::resourceKey(Kind kind, const QString& identity) const {
    return baseUrl_ + '|' + QString::number(static_cast<int>(kind)) + '|'
        + (kind == Kind::Search ? QStringLiteral("/v0/search/subjects?limit=20&offset=0|")
           : kind == Kind::Episodes ? QStringLiteral("episodes-page-v1|") : QString()) + identity;
}
bool MetadataRequestScheduler::setBaseUrl(QString url) {
    while (url.endsWith('/')) url.chop(1);
    if (url == baseUrl_) return false;
    reset();
    baseUrl_ = std::move(url);
    return true;
}
bool MetadataRequestScheduler::coolingDown(const QString& key) const {
    const auto failed = failedAt_.value(key);
    const auto age = failed.secsTo(cache_.now());
    return failed.isValid() && age >= 0 && age < 300;
}
bool MetadataRequestScheduler::retain(Kind kind, const QString& identity, const QString& scope, bool force) {
    const auto job = jobs_.value(resourceKey(kind, identity));
    if (!job || !std::any_of(job->watches.begin(), job->watches.end(),
                             [&](const Watch& watch) { return watch.scope == scope; })) return false;
    job->force |= force;
    return true;
}
void MetadataRequestScheduler::reset() {
    failedAt_.clear();
    for (const auto& job : std::as_const(jobs_)) {
        job->active = false;
        if (auto* reply = job->reply.data()) { job->reply = nullptr; reply->abort(); reply->deleteLater(); }
    }
    jobs_.clear();
    worker_.clear();
}
void MetadataRequestScheduler::unsubscribe(const QString& scope) {
    const auto jobs = jobs_.values();
    for (const auto& job : jobs) {
        job->watches.removeIf([&](const Watch& watch) { return watch.scope == scope; });
        if (!job->watches.isEmpty()) continue;
        job->active = false; jobs_.remove(job->key);
        if (auto* reply = job->reply.data()) { job->reply = nullptr; reply->abort(); reply->deleteLater(); }
    }
}
void MetadataRequestScheduler::publish(const std::shared_ptr<Job>& job, Result result, bool done) {
    if (!job->active) return;
    const auto watches = job->watches;
    job->cached = result;
    if (done) { job->active = false; jobs_.remove(job->key); }
    for (const auto& watch : watches) watch.callback(result);
}
void MetadataRequestScheduler::request(Kind kind, QString identity, QString scope, bool force, std::function<void(Result)> callback) {
    const auto key = resourceKey(kind, identity);
    if (auto found = jobs_.value(key)) {
        // Explicit refresh bypasses a pending disk lookup as well as a fresh hit.
        found->force |= force;
        found->watches.append({std::move(scope), callback});
        if (found->cached.available) callback(found->cached);
        return;
    }
    auto job = std::make_shared<Job>();
    job->key = key; job->identity = std::move(identity); job->kind = kind; job->force = force;
    job->ttl = kind == Kind::Subject ? 86400 : kind == Kind::Search ? 3600 : 21600;
    job->watches.append({std::move(scope), std::move(callback)});
    jobs_.insert(key, job);
    cache_.read(key, false, [self = QPointer(this), this, job](MetadataCache::Record record) {
        if (!self || !job->active) return;
        if (!record.valid && job->kind == Kind::Calendar && baseUrl_ == "https://api.bgm.tv") {
            cache_.importCalendar([self, job](MetadataCache::Record legacy) {
                if (self) self->cached(job, std::move(legacy), true);
            });
        } else cached(job, std::move(record));
    });
}
void MetadataRequestScheduler::cached(const std::shared_ptr<Job>& job, MetadataCache::Record record, bool legacy) {
    if (!job->active) return;
    const auto weekday = cache_.now().toLocalTime().date().dayOfWeek();
    worker_.start([this, job, record = std::move(record), legacy, weekday] {
        auto result = record.valid ? AnimeMetadataParser::parseResource(job->kind, job->identity, record.data, weekday) : Result{};
        QMetaObject::invokeMethod(this, [this, job, result = std::move(result), record, legacy]() mutable {
            if (!job->active) return;
            const bool cooldown = !job->force && coolingDown(job->key);
            const bool fresh = cache_.fresh(record, job->ttl);
            const bool fetch = job->force || ((!result.available || !fresh) && !cooldown);
            if (result.available) {
                result.fetchedAt = record.fetchedAt;
                // Resume cleanup if the process exited after migration committed but before its callback.
                if (!legacy && job->kind == Kind::Calendar && baseUrl_ == "https://api.bgm.tv") cache_.finishCalendarMigration();
                result.stale = !fresh; result.refreshing = fetch;
                if (cooldown && !fresh) result.error = QStringLiteral("更新失败，继续显示本地缓存；稍后自动重试");
                if (legacy) cache_.write(job->key, false, record.data, record.fetchedAt, [cache = &cache_, key = job->key](MetadataCache::Record) {
                    // Verify the new entry exists before deleting the legacy file.
                    cache->read(key, false, [cache](MetadataCache::Record saved) { if (saved.valid) cache->finishCalendarMigration(); });
                });
                publish(job, result, !fetch);
            } else if (!fetch) {
                result.error = QStringLiteral("请求失败，请稍后重试或手动刷新"); publish(job, result, true);
            }
            if (fetch && job->active) network(job);
        }, Qt::QueuedConnection);
    });
}
// Next counts specials even with type=0. Validate the full snapshot before
// splitting regular episodes into the existing v0-compatible cache pages.
bool MetadataRequestScheduler::NextEpisodes::append(const QByteArray& body, qint64 subject) {
    const auto root = QJsonDocument::fromJson(body).object();
    const int count = root.value("total").toInt(-1);
    const auto data = root.value("data");
    if (count < 0 || count > 5000 || (total >= 0 && count != total)
        || !data.isArray() || data.toArray().size() != std::min(limit, count - offset)
        || (root.contains("offset") && root.value("offset").toInt(-1) != offset)) return false;
    total = count;
    const auto rows = data.toArray();
    for (const auto& row : rows) {
        const auto ep = row.toObject();
        const auto id = ep.value("id").toInteger();
        const int type = ep.value("type").toInt(-1);
        if (ep.value("subjectID").toInteger() != subject || id <= 0 || ids.contains(id) || type < 0) return false;
        ids.insert(id);
        if (type != 0) continue;
        if (ep.value("sort").toDouble(-1) < 0) return false;
        regular.append(QJsonObject{{"id", id}, {"type", 0}, {"sort", ep.value("sort")},
                                   {"name_cn", ep.value("nameCN")}, {"name", ep.value("name")},
                                   {"airdate", ep.value("airdate")}});
    }
    offset += rows.size();
    return true;
}

QByteArray MetadataRequestScheduler::NextEpisodes::page(int index) const {
    QJsonArray rows;
    const int start = index * 100;
    for (int i = start; i < start + 100 && i < regular.size(); ++i) rows.append(regular.at(i));
    return QJsonDocument(QJsonObject{{"total", regular.size()}, {"offset", start},
                                     {"limit", 100}, {"data", rows}}).toJson(QJsonDocument::Compact);
}

void MetadataRequestScheduler::fallback(const std::shared_ptr<Job>& job) {
    job->fallback = true;
    job->next = {};
    network(job);
}

void MetadataRequestScheduler::network(const std::shared_ptr<Job>& job) {
    if (!job->active) return;
    auto origin = baseUrl_;
    QString path;
    if (job->kind == Kind::Calendar) path = "/calendar";
    else if (job->kind == Kind::Subject) path = "/v0/subjects/" + job->identity;
    else if (job->kind == Kind::Search) path = "/v0/search/subjects?limit=20&offset=0";
    else if (job->useNext()) {
        // Injected origins (including offline tests) must never contact production.
        if (origin == "https://api.bgm.tv") origin = QStringLiteral("https://next.bgm.tv");
        path = QStringLiteral("/p1/subjects/%1/episodes?limit=%2&offset=%3")
            .arg(job->identity.section(':', 0, 0)).arg(NextEpisodes::limit).arg(job->next.offset);
    } else path = "/v0/episodes?subject_id=" + job->identity.section(':', 0, 0)
        + "&type=0&limit=100&offset=" + QString::number(job->identity.section(':', 1, 1).toInt() * 100);
    QNetworkRequest req(QUrl(origin + path));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral(DANMAX_HTTP_USER_AGENT));
    req.setRawHeader("Accept", "application/json");
    req.setTransferTimeout(timeoutMs_);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    QNetworkReply* reply;
    if (job->kind == Kind::Search) {
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        reply = network_.post(req, job->identity.toUtf8());
    } else reply = network_.get(req);
    job->reply = reply;
    reply->setReadBufferSize(maxResponse + 1);
    connect(reply, &QIODevice::readyRead, reply, [reply] { if (reply->bytesAvailable() > maxResponse) reply->abort(); });
    QTimer::singleShot(timeoutMs_, reply, [reply] { if (!reply->isFinished()) reply->abort(); });
    connect(reply, &QNetworkReply::finished, this, [this, job, reply] {
        const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = reply->error() == QNetworkReply::NoError && status == 200;
        const auto body = reply->isOpen() ? reply->readAll() : QByteArray{};
        reply->deleteLater(); job->reply = nullptr;
        if (!job->active) return;
        if (!ok || body.size() > maxResponse) {
            if (job->useNext()) return fallback(job);
            failedAt_[job->key] = cache_.now();
            auto result = job->cached; result.refreshing = false;
            result.error = status > 0
                ? (result.available ? QStringLiteral("更新失败，继续显示本地缓存（HTTP %1）").arg(status)
                                    : QStringLiteral("请求失败（HTTP %1），请重试").arg(status))
                : (result.available ? QStringLiteral("网络连接失败或超时，继续显示本地缓存")
                                    : QStringLiteral("网络连接失败或超时，请检查网络后重试"));
            publish(job, result, true); return;
        }
        if (job->useNext()) parseNext(job, body);
        else parseNetwork(job, body);
    });
}
void MetadataRequestScheduler::parseNext(const std::shared_ptr<Job>& job, QByteArray body) {
    const auto weekday = cache_.now().toLocalTime().date().dayOfWeek();
    worker_.start([this, job, weekday, body = std::move(body), batch = std::move(job->next)]() mutable {
        const auto subject = job->identity.section(':', 0, 0);
        const int requested = job->identity.section(':', 1, 1).toInt();
        bool valid = batch.append(body, subject.toLongLong());
        QList<QByteArray> pages;
        Result result;
        if (valid && batch.offset == batch.total) {
            const int pageCount = std::max(1, (int(batch.regular.size()) + 99) / 100);
            for (int i = 0; i < pageCount; ++i)
                pages.append(batch.page(i));
            const auto selected = requested < pageCount ? pages.at(requested) : batch.page(requested);
            result = AnimeMetadataParser::parseResource(Kind::Episodes, job->identity, selected, weekday);
            valid = result.available;
        }
        QMetaObject::invokeMethod(this, [this, job, subject, valid, result = std::move(result),
                batch = std::move(batch), pages = std::move(pages)]() mutable {
            if (!job->active) return;
            if (!valid) return fallback(job);
            if (pages.isEmpty()) {
                job->next = std::move(batch);
                return network(job);
            }
            result.fetchedAt = cache_.now();
            failedAt_.remove(job->key);
            for (int i = 0; i < pages.size(); ++i) {
                const auto key = resourceKey(Kind::Episodes, subject + ':' + QString::number(i));
                failedAt_.remove(key);
                cache_.write(key, false, pages.at(i), result.fetchedAt);
            }
            publish(job, result, true);
        }, Qt::QueuedConnection);
    });
}
void MetadataRequestScheduler::parseNetwork(const std::shared_ptr<Job>& job, QByteArray body) {
    const auto weekday = cache_.now().toLocalTime().date().dayOfWeek();
    worker_.start([this, job, body = std::move(body), weekday]() mutable {
        auto result = AnimeMetadataParser::parseResource(job->kind, job->identity, body, weekday);
        QMetaObject::invokeMethod(this, [this, job, body = std::move(body), result = std::move(result)]() mutable {
            if (!job->active) return;
            if (!result.available) {
                failedAt_[job->key] = cache_.now();
                auto failure = job->cached; failure.refreshing = false;
                failure.error = failure.available ? QStringLiteral("返回数据无效，继续显示本地缓存") : QStringLiteral("服务返回数据无效，请重试");
                publish(job, failure, true); return;
            }
            failedAt_.remove(job->key);
            result.fetchedAt = cache_.now();
            cache_.write(job->key, false, body, result.fetchedAt);
            publish(job, result, true);
        }, Qt::QueuedConnection);
    });
}
