#include "infrastructure/AnimeMetadataService.h"
#include "infrastructure/CoverCache.h"
#include "infrastructure/MetadataRequestScheduler.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

AnimeMetadataService::AnimeMetadataService(QString root, QObject* parent, int timeoutMs)
    : AnimeMetadataService(std::move(root), MetadataCache::Policy{}, parent, timeoutMs) {}
AnimeMetadataService::AnimeMetadataService(QString root, MetadataCache::Policy policy, QObject* parent, int timeoutMs)
    : QObject(parent), cache_(std::move(root), std::move(policy)), requests_(std::make_unique<MetadataRequestScheduler>(cache_, timeoutMs)) {
    covers_ = new CoverCache(&cache_, this, timeoutMs);
    homePump_.setSingleShot(true);
    connect(&homePump_, &QTimer::timeout, this, &AnimeMetadataService::pumpHome);
    todayWeekday_ = cache_.now().toLocalTime().date().dayOfWeek();
    refreshTimer_.setInterval(60000);
    connect(&refreshTimer_, &QTimer::timeout, this, [this] { refreshCalendar(false); });
    connect(&cache_, &MetadataCache::usageChanged, this, [this](qint64 json, qint64 covers) {
        jsonBytes_ = json; coverBytes_ = covers; emit cacheChanged();
    });
    // Loading is asynchronous and source-aware; the home page initiates the first access.
}
AnimeMetadataService::~AnimeMetadataService() {
    cancelAll();
    delete covers_; covers_ = nullptr;
}
QObject* AnimeMetadataService::coverCache() { return covers_; }
QString AnimeMetadataService::baseUrl() const { return requests_->baseUrl(); }
void AnimeMetadataService::setBaseUrl(const QString& url) {
    if (!requests_->setBaseUrl(url)) return;
    cancelAll();
    homeInfo_.clear();
    weeklyCalendar_.clear(); airingToday_.clear(); topRated_.clear(); heroAnime_.clear();
    loading_ = false; error_.clear(); calendarStale_ = false; calendarDate_ = {};
    calendarFetchedAt_ = {}; heroFetchedAt_ = {};
    clearSearch(); clearDetail();
    cache_.setPins("calendar", {}); cache_.setPins("hero", {});
    rebuildHome();
    emit calendarChanged(); emit stateChanged();
}
void AnimeMetadataService::cancelAll() {
    cancelHome();
    refreshTimer_.stop();
    requests_->reset();
    ++calendarGeneration_; ++heroGeneration_; ++detailGeneration_; ++searchGeneration_;
}
void AnimeMetadataService::applyCalendar(QVariantMap value) {
    const auto oldId = heroAnime_.value("id");
    const auto oldHero = heroAnime_;
    const auto oldWeekly = weeklyCalendar_, oldToday = airingToday_, oldTop = topRated_;
    const auto oldWeekday = todayWeekday_;
    weeklyCalendar_ = value.value("weekly").toList(); airingToday_ = value.value("today").toList();
    topRated_ = value.value("top").toList(); heroAnime_ = value.value("hero").toMap();
    if (oldId == heroAnime_.value("id")) {
        if (oldHero.contains("summary")) heroAnime_["summary"] = oldHero.value("summary");
        if (oldHero.contains("tags")) heroAnime_["tags"] = oldHero.value("tags");
    } else heroFetchedAt_ = {};
    calendarDate_ = cache_.now().toLocalTime().date(); todayWeekday_ = calendarDate_.dayOfWeek();
    if (weeklyCalendar_ != oldWeekly || airingToday_ != oldToday || topRated_ != oldTop
        || heroAnime_ != oldHero || todayWeekday_ != oldWeekday) emit calendarChanged();
    prepareHome();
}

void AnimeMetadataService::cancelHome() {
    ++homeGeneration_;
    homePump_.stop(); homeQueue_.clear();
    const auto active = homeActive_; homeActive_.clear();
    for (const auto id : active) requests_->unsubscribe("home:" + QString::number(id));
    cache_.setPins("home", {});
}
void AnimeMetadataService::setShowChineseAnime(bool show) {
    if (homeEnabled_ && showChineseAnime_ == show) return;
    homeEnabled_ = true; showChineseAnime_ = show;
    prepareHome();
}
void AnimeMetadataService::prepareHome() {
    cancelHome();
    QSet<qint64> ids;
    auto append = [&](const QVariantList& items) {
        for (const auto& item : items) {
            const auto id = item.toMap().value("id").toLongLong();
            if (id <= 0 || ids.contains(id)) continue;
            ids.insert(id);
            const auto info = homeInfo_.value(id);
            if (homeEnabled_ && !showChineseAnime_ && !clearing_
                && !cache_.fresh({.fetchedAt = info.fetchedAt, .valid = info.fetchedAt.isValid()}, info.available ? 86400 : 300))
                homeQueue_.append(id);
        }
    };
    append(airingToday_); append(topRated_);
    for (const auto& day : weeklyCalendar_) append(day.toMap().value("items").toList());
    homeInfo_.removeIf([&](auto it) { return !ids.contains(it.key()); });
    rebuildHome();
    if (!homeQueue_.isEmpty()) homePump_.start();
}
void AnimeMetadataService::pumpHome() {
    if (clearing_ || !homeEnabled_ || showChineseAnime_) return;
    const auto gen = homeGeneration_;
    while (homeActive_.size() < 3 && !homeQueue_.isEmpty()) {
        const auto id = homeQueue_.takeFirst();
        homeActive_.insert(id);
        requests_->request(Kind::Subject, QString::number(id), "home:" + QString::number(id), false,
            [this, gen, id](Result result) {
                if (gen != homeGeneration_) return;
                if (result.available) homeInfo_[id] = {result.value.toMap(), result.fetchedAt, true};
                if (!result.refreshing) {
                    if (!result.available && !homeInfo_.contains(id)) homeInfo_[id] = {{}, cache_.now(), false};
                    homeActive_.remove(id);
                    homePump_.start();
                }
                rebuildHome();
            });
    }
    QSet<QString> pins;
    for (auto id : homeActive_) pins.insert(requests_->resourceKey(Kind::Subject, QString::number(id)));
    cache_.setPins("home", pins);
    rebuildHome();
}
void AnimeMetadataService::rebuildHome() {
    QVariantList weekly, today, all, top;
    QSet<qint64> seen;
    for (const auto& entry : weeklyCalendar_) {
        auto day = entry.toMap(); QVariantList items;
        for (const auto& value : day.value("items").toList()) {
            auto item = value.toMap(); const auto id = item.value("id").toLongLong();
            const auto info = homeInfo_.constFind(id);
            if (homeEnabled_ && !showChineseAnime_
                && (info == homeInfo_.cend() || info->subject.value("region").toString() == "china")) continue;
            if (info != homeInfo_.cend() && info->available) {
                item["summary"] = info->subject.value("summary");
                item["tags"] = info->subject.value("tags");
            } else if (id == heroAnime_.value("id").toLongLong()) {
                item["summary"] = heroAnime_.value("summary"); item["tags"] = heroAnime_.value("tags");
            }
            items.append(item);
            if (!seen.contains(id)) { all.append(item); seen.insert(id); }
        }
        if (day.value("weekdayId").toInt() == todayWeekday_) today = items;
        day["items"] = items; weekly.append(day);
    }
    const auto byScore = [](const QVariant& a, const QVariant& b) {
        return a.toMap().value("rawScore").toDouble() > b.toMap().value("rawScore").toDouble();
    };
    std::stable_sort(all.begin(), all.end(), byScore);
    for (const auto& item : all) {
        if (top.size() == 20) break;
        if (item.toMap().value("rawScore").toDouble() > 0) top.append(item);
    }
    std::stable_sort(today.begin(), today.end(), byScore);
    homeHeroAnime_ = !today.isEmpty() ? today.first().toMap() : !top.isEmpty() ? top.first().toMap() : QVariantMap{};
    homeWeeklyCalendar_ = weekly; homeTopRated_ = top;
    emit homeChanged();
}
void AnimeMetadataService::refreshCalendar(bool force) {
    if (clearing_ || (loading_ && !force)) return;
    // Re-entering the page must not restart the timer or reload a fresh snapshot.
    if (!refreshTimer_.isActive()) refreshTimer_.start();
    const auto now = cache_.now();
    const bool cooldown = requests_->coolingDown(requests_->resourceKey(Kind::Calendar, {}));
    if (!force && calendarFetchedAt_.isValid() && calendarDate_ == now.toLocalTime().date()
        && (cache_.fresh({.fetchedAt = calendarFetchedAt_, .valid = true}, 21600) || cooldown)) {
        if (baseUrl() == "https://api.bgm.tv") cache_.finishCalendarMigration();
        fetchHeroDetails();
        return;
    }
    requests_->unsubscribe("calendar"); const auto gen = ++calendarGeneration_;
    cache_.setPins("calendar", {requests_->resourceKey(Kind::Calendar, {})});
    loading_ = true; error_.clear(); emit stateChanged();
    requests_->request(Kind::Calendar, {}, "calendar", force, [this, gen, force](Result result) {
        if (gen != calendarGeneration_) return;
        loading_ = result.refreshing; calendarStale_ = result.stale; error_ = result.error;
        if (result.available) {
            calendarFetchedAt_ = result.fetchedAt;
            applyCalendar(result.value.toMap()); fetchHeroDetails(force && !result.refreshing);
        }
        emit stateChanged();
    });
}
void AnimeMetadataService::fetchHeroDetails(bool force) {
    const auto id = heroAnime_.value("id").toLongLong();
    if (!force && cache_.fresh({.fetchedAt = heroFetchedAt_, .valid = heroFetchedAt_.isValid()}, 86400)) return;
    if (requests_->retain(Kind::Subject, QString::number(id), "hero", force)) return;
    requests_->unsubscribe("hero"); const auto gen = ++heroGeneration_;
    cache_.setPins("hero", id > 0 ? QSet<QString>{requests_->resourceKey(Kind::Subject, QString::number(id))} : QSet<QString>{});
    if (id <= 0) return;
    requests_->request(Kind::Subject, QString::number(id), "hero", force, [this, gen, id](Result result) {
        if (gen != heroGeneration_ || heroAnime_.value("id").toLongLong() != id || !result.available) return;
        const auto subject = result.value.toMap();
        const auto previous = heroAnime_;
        heroFetchedAt_ = result.fetchedAt;
        heroAnime_["summary"] = subject.value("summary"); heroAnime_["tags"] = subject.value("tags");
        if (heroAnime_ != previous) emit calendarChanged();
        rebuildHome();
    });
}
void AnimeMetadataService::clearDetail() {
    ++detailGeneration_; ++episodeGeneration_; requests_->unsubscribe("detail"); requests_->unsubscribe("episodes"); cache_.setPins("detail", {});
    detailId_ = 0; loadingDetail_ = detailSubjectLoading_ = detailEpisodesLoading_ = false;
    episodesAvailable_ = false;
    episodePage_ = episodeTotal_ = 0;
    episodeTotalFetchedAt_ = {};
    detailStale_ = detailSubjectStale_ = detailEpisodesStale_ = false;
    detailError_.clear(); subjectError_.clear(); episodesError_.clear(); detailSubject_.clear(); detailEpisodes_.clear(); currentDetail_.clear(); emit detailChanged();
}
void AnimeMetadataService::updateDetail() {
    currentDetail_ = detailSubject_;
    if (!currentDetail_.isEmpty()) currentDetail_["episodes"] = detailEpisodes_;
    loadingDetail_ = detailSubjectLoading_ || detailEpisodesLoading_;
    detailStale_ = detailSubjectStale_ || detailEpisodesStale_;
    detailError_ = !subjectError_.isEmpty() ? subjectError_ : episodesError_;
    emit detailChanged();
}
void AnimeMetadataService::fetchDetail(qint64 id, bool force) {
    if (id <= 0 || clearing_) return;
    if (id != detailId_) clearDetail(); else { ++detailGeneration_; requests_->unsubscribe("detail"); }
    detailId_ = id; const auto gen = detailGeneration_;
    detailSubjectLoading_ = true; subjectError_.clear(); updateDetail();
    const auto identity = QString::number(id);
    requests_->request(Kind::Subject, identity, "detail", force, [this, gen](Result result) {
        if (gen != detailGeneration_) return;
        detailSubjectLoading_ = result.refreshing; detailSubjectStale_ = result.stale; subjectError_ = result.error;
        if (result.available) detailSubject_ = result.value.toMap(); updateDetail();
    });
    fetchEpisodePage(episodePage_, force);
}
void AnimeMetadataService::fetchEpisodePage(int page, bool force) {
    if (detailId_ <= 0 || clearing_ || page < 0 || page >= episodePageCount()) return;
    const bool changed = page != episodePage_;
    ++episodeGeneration_; requests_->unsubscribe("episodes");
    const auto gen = episodeGeneration_;
    episodePage_ = page;
    if (changed) { detailEpisodes_.clear(); episodesAvailable_ = false; }
    detailEpisodesLoading_ = true; detailEpisodesStale_ = false; episodesError_.clear(); updateDetail();
    const auto identity = QString::number(detailId_) + ':' + QString::number(page);
    cache_.setPins("detail", {requests_->resourceKey(Kind::Subject, QString::number(detailId_)), requests_->resourceKey(Kind::Episodes, identity)});
    requests_->request(Kind::Episodes, identity, "episodes", force, [this, gen, force](Result result) {
        if (gen != episodeGeneration_) return;
        detailEpisodesLoading_ = result.refreshing; detailEpisodesStale_ = result.stale; episodesError_ = result.error;
        if (result.available) {
            const auto value = result.value.toMap();
            // A cached older page must not undo a newer total learned on another page.
            auto timestamp = result.fetchedAt;
            if (timestamp > cache_.now()) timestamp = {};
            if (!episodeTotalFetchedAt_.isValid() || (timestamp.isValid() && timestamp >= episodeTotalFetchedAt_)) {
                episodeTotal_ = value.value("total").toInt(); episodeTotalFetchedAt_ = timestamp;
            }
            if (episodePage_ >= episodePageCount()) { fetchEpisodePage(episodePageCount() - 1, true); return; }
            const auto episodes = value.value("episodes").toList();
            const int expected = std::clamp(episodeTotal_ - episodePage_ * 100, 0, 100);
            detailEpisodes_ = episodes.mid(0, expected); episodesAvailable_ = true;
            if (episodes.size() != expected && !force && !result.refreshing) { fetchEpisodePage(episodePage_, true); return; }
        }
        updateDetail();
    });
}
void AnimeMetadataService::clearSearch() {
    ++searchGeneration_; requests_->unsubscribe("search"); cache_.setPins("search", {});
    searching_ = searchStale_ = false; searchResults_.clear(); searchKeyword_.clear(); searchError_.clear(); searchTotal_ = 0; emit searchChanged();
}
void AnimeMetadataService::searchBangumi(const QString& keyword, bool force) {
    if (clearing_) return;
    const auto trimmed = keyword.trimmed();
    if (trimmed != searchKeyword_) clearSearch(); else { ++searchGeneration_; requests_->unsubscribe("search"); }
    if (trimmed.isEmpty()) return;
    searchKeyword_ = trimmed;
    if (trimmed.size() > 512) { searching_ = false; searchError_ = QStringLiteral("搜索词不能超过 512 个字符"); emit searchChanged(); return; }
    searching_ = true; searchError_.clear(); const auto gen = searchGeneration_; emit searchChanged();
    const auto payload = QJsonDocument(QJsonObject{{"keyword", trimmed}, {"sort", "match"},
        {"filter", QJsonObject{{"type", QJsonArray{2}}, {"nsfw", false}}}}).toJson(QJsonDocument::Compact);
    cache_.setPins("search", {requests_->resourceKey(Kind::Search, QString::fromUtf8(payload))});
    requests_->request(Kind::Search, QString::fromUtf8(payload), "search", force, [this, gen](Result result) {
        if (gen != searchGeneration_) return;
        searching_ = result.refreshing; searchStale_ = result.stale; searchError_ = result.error;
        if (result.available) { const auto values = result.value.toMap(); searchResults_ = values.value("items").toList(); searchTotal_ = values.value("total").toInt(); }
        emit searchChanged();
    });
}
void AnimeMetadataService::clearMetadataCache() {
    if (clearing_) return;
    clearing_ = true; cacheCleared_ = false; cacheError_.clear(); cancelAll(); covers_->reset();
    clearSearch(); clearDetail(); weeklyCalendar_.clear(); airingToday_.clear(); topRated_.clear(); heroAnime_.clear();
    homeInfo_.clear(); rebuildHome();
    calendarDate_ = {}; loading_ = calendarStale_ = false; error_.clear();
    calendarFetchedAt_ = {}; heroFetchedAt_ = {};
    cache_.setPins("calendar", {}); cache_.setPins("hero", {});
    emit calendarChanged(); emit stateChanged(); emit cacheChanged();
    cache_.clear([this](QString error) { clearing_ = false; cacheCleared_ = error.isEmpty(); cacheError_ = error; emit cacheChanged(); });
}
