#include "infrastructure/AnimeMetadataParser.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
QString normalizeCoverUrl(QString url) {
    if (url.startsWith("http://lain.bgm.tv")) url.replace(0, 4, "https");
    return url;
}
}
AnimeMetadataParser::Result AnimeMetadataParser::parseResource(Kind kind, const QString& identity, const QByteArray& data, int weekday) {
    Result result;
    if (data.size() > maxResponse) return result;
    if (kind == Kind::Calendar) {
        const auto parsed = parseCalendarJson(data, weekday);
        if (!parsed.error.isEmpty()) return result;
        result.value = QVariantMap{{"weekly", parsed.weeklyCalendar}, {"today", parsed.airingToday}, {"top", parsed.topRated}, {"hero", parsed.heroAnime}};
    } else if (kind == Kind::Subject) {
        const auto parsed = parseSubjectDetail(data);
        if (parsed.value("id").toLongLong() != identity.toLongLong() || parsed.value("title").toString().trimmed().isEmpty()) return result;
        result.value = parsed;
    } else if (kind == Kind::Episodes) {
        const auto doc = QJsonDocument::fromJson(data);
        const auto obj = doc.object();
        const auto totalValue = obj.value("total");
        if (!doc.isObject() || !obj.value("data").isArray() || !totalValue.isDouble() || totalValue.toDouble() < 0
            || totalValue.toDouble() != std::floor(totalValue.toDouble()) || totalValue.toDouble() > 5000) return result;
        const auto values = obj.value("data").toArray();
        const int offset = identity.section(':', 1, 1).toInt() * 100;
        if ((obj.contains("offset") && obj.value("offset").toDouble(-1) != offset)
            || (obj.contains("limit") && obj.value("limit").toDouble(-1) != 100)) return result;
        if (values.size() != std::clamp(totalValue.toInt() - offset, 0, 100)) return result;
        QVariantList episodes; QSet<qint64> ids;
        for (const auto& value : values) {
            const auto ep = value.toObject();
            const auto id = ep.value("id").toInteger();
            const auto sort = ep.value("sort").toDouble(-1);
            if (id <= 0 || ids.contains(id) || ep.value("type").toInt(-1) != 0 || !std::isfinite(sort) || sort < 0) return result;
            ids.insert(id);
            auto title = ep.value("name_cn").toString().trimmed();
            if (title.isEmpty()) title = ep.value("name").toString().trimmed();
            if (title.isEmpty()) title = QStringLiteral("第 %1 话").arg(sort);
            episodes.append(QVariantMap{{"id", id}, {"sort", sort}, {"title", title}, {"airDate", ep.value("airdate").toString()}});
        }
        result.value = QVariantMap{{"episodes", episodes}, {"total", totalValue.toInt()}};
    } else {
        const auto doc = QJsonDocument::fromJson(data);
        const auto values = doc.object().value("data");
        const auto total = doc.object().value("total");
        if (!doc.isObject() || !values.isArray() || values.toArray().size() > 20 || !total.isDouble()
            || total.toDouble() < values.toArray().size() || total.toDouble() != std::floor(total.toDouble())
            || total.toDouble() > std::numeric_limits<int>::max()) return result;
        QVariantList items; QSet<qint64> ids;
        for (const auto& value : values.toArray()) {
            const auto obj = value.toObject(); const auto id = obj.value("id").toInteger();
            if (id <= 0 || ids.contains(id) || obj.value("type").toInt() != 2 || obj.value("nsfw").toBool()) continue;
            auto title = obj.value("name_cn").toString().trimmed();
            if (title.isEmpty()) title = obj.value("name").toString().trimmed();
            if (title.isEmpty()) continue;
            ids.insert(id);
            auto cover = obj.value("images").toObject().value("large").toString();
            if (cover.isEmpty()) cover = obj.value("images").toObject().value("common").toString();
            const auto score = obj.value("rating").toObject().value("score").toDouble();
            items.append(QVariantMap{{"id", id}, {"title", title}, {"originalTitle", obj.value("name").toString()},
                {"airDate", obj.value("date").toString()}, {"cover", normalizeCoverUrl(cover)},
                {"score", score > 0 && std::isfinite(score) ? QString::number(score, 'f', 1) : QString()}});
        }
        if (!values.toArray().isEmpty() && items.isEmpty()) return result;
        result.value = QVariantMap{{"items", items}, {"total", total.toInt()}};
    }
    result.available = true; return result;
}
AnimeMetadataParser::CalendarParsed AnimeMetadataParser::parseCalendarJson(
    const QByteArray& json, int todayDayOfWeek, std::stop_token stop)
{
    CalendarParsed res;
    const auto doc = QJsonDocument::fromJson(json);
    if (!doc.isArray() || doc.array().isEmpty()) {
        res.error = QStringLiteral("无效的日历 JSON 格式");
        return res;
    }

    QVariantList allItems;
    QSet<int> weekdays;
    const auto rootArray = doc.array();

    for (const auto& dayVal : rootArray) {
        if (stop.stop_requested()) return {};
        const auto dayObj = dayVal.toObject();
        const auto weekdayObj = dayObj.value(QStringLiteral("weekday")).toObject();
        const int weekdayId = weekdayObj.value(QStringLiteral("id")).toInt();
        if (weekdayId < 1 || weekdayId > 7 || weekdays.contains(weekdayId) || !dayObj.value("items").isArray()) {
            res.error = QStringLiteral("放送表星期或条目格式无效");
            return res;
        }
        weekdays.insert(weekdayId);
        const QString weekdayCn = weekdayObj.value(QStringLiteral("cn")).toString();
        const QString weekdayEn = weekdayObj.value(QStringLiteral("en")).toString();

        QVariantList dayItems;
        for (const auto& itemVal : dayObj.value(QStringLiteral("items")).toArray()) {
            if (stop.stop_requested()) return {};
            const auto itemObj = itemVal.toObject();
            const qint64 id = itemObj.value(QStringLiteral("id")).toInteger();
            if (id <= 0) continue;

            const QString name = itemObj.value(QStringLiteral("name")).toString();
            QString nameCn = itemObj.value(QStringLiteral("name_cn")).toString();
            if (nameCn.trimmed().isEmpty()) nameCn = name;
            const QString airDate = itemObj.value(QStringLiteral("air_date")).toString();

            const auto ratingObj = itemObj.value(QStringLiteral("rating")).toObject();
            const double score = ratingObj.value(QStringLiteral("score")).toDouble();
            const int total = ratingObj.value(QStringLiteral("total")).toInt();

            const auto imagesObj = itemObj.value(QStringLiteral("images")).toObject();
            QString cover = imagesObj.value(QStringLiteral("large")).toString();
            if (cover.isEmpty()) cover = imagesObj.value(QStringLiteral("common")).toString();
            if (cover.isEmpty()) cover = imagesObj.value(QStringLiteral("medium")).toString();
            cover = normalizeCoverUrl(cover);

            QVariantMap item;
            item[QStringLiteral("id")] = id;
            item[QStringLiteral("title")] = nameCn;
            item[QStringLiteral("originalTitle")] = name;
            item[QStringLiteral("airDate")] = airDate;
            item[QStringLiteral("score")] = score > 0.0 ? QString::number(score, 'f', 1) : QString();
            item[QStringLiteral("rawScore")] = score;
            item[QStringLiteral("ratingCount")] = total;
            item[QStringLiteral("cover")] = cover;
            item[QStringLiteral("weekday")] = weekdayId;

            dayItems.append(item);
            allItems.append(item);
        }

        QVariantMap dayMap;
        dayMap[QStringLiteral("weekdayId")] = weekdayId;
        dayMap[QStringLiteral("weekdayCn")] = weekdayCn;
        dayMap[QStringLiteral("weekdayEn")] = weekdayEn;
        dayMap[QStringLiteral("items")] = dayItems;
        res.weeklyCalendar.append(dayMap);

        if (weekdayId == todayDayOfWeek) {
            res.airingToday = dayItems;
        }
    }

    // Top rated sorting
    std::sort(allItems.begin(), allItems.end(), [](const QVariant& a, const QVariant& b) {
        return a.toMap().value(QStringLiteral("rawScore")).toDouble() >
               b.toMap().value(QStringLiteral("rawScore")).toDouble();
    });

    const qsizetype topLimit = std::min<qsizetype>(allItems.size(), 20);
    for (qsizetype i = 0; i < topLimit; ++i) {
        if (allItems[i].toMap().value(QStringLiteral("rawScore")).toDouble() > 0.0) {
            res.topRated.append(allItems[i]);
        }
    }

    // Determine Hero Anime: prefer highest rated today, otherwise top rated overall
    if (!res.airingToday.isEmpty()) {
        auto todaySorted = res.airingToday;
        std::sort(todaySorted.begin(), todaySorted.end(), [](const QVariant& a, const QVariant& b) {
            return a.toMap().value(QStringLiteral("rawScore")).toDouble() >
                   b.toMap().value(QStringLiteral("rawScore")).toDouble();
        });
        res.heroAnime = todaySorted.first().toMap();
    } else if (!res.topRated.isEmpty()) {
        res.heroAnime = res.topRated.first().toMap();
    }

    return res;
}

QVariantMap AnimeMetadataParser::parseSubjectDetail(
    const QByteArray& json, const QByteArray& episodesJson, std::stop_token stop)
{
    QVariantMap res;
    const auto doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) return res;
    const auto obj = doc.object();

    const qint64 id = obj.value(QStringLiteral("id")).toInteger();
    const QString name = obj.value(QStringLiteral("name")).toString();
    QString nameCn = obj.value(QStringLiteral("name_cn")).toString();
    if (nameCn.trimmed().isEmpty()) nameCn = name;
    const QString summary = obj.value(QStringLiteral("summary")).toString().trimmed();
    const QString airDate = obj.value(QStringLiteral("date")).toString();
    const QString platform = obj.value(QStringLiteral("platform")).toString();
    const int eps = obj.value(QStringLiteral("eps")).toInt();

    const auto imagesObj = obj.value(QStringLiteral("images")).toObject();
    QString cover = imagesObj.value(QStringLiteral("large")).toString();
    if (cover.isEmpty()) cover = imagesObj.value(QStringLiteral("common")).toString();
    cover = normalizeCoverUrl(cover);

    const auto ratingObj = obj.value(QStringLiteral("rating")).toObject();
    const double score = ratingObj.value(QStringLiteral("score")).toDouble();
    const int total = ratingObj.value(QStringLiteral("total")).toInt();

    QStringList metaTags, userTags;
    for (const auto& value : obj.value("meta_tags").toArray()) {
        const auto tag = value.toString().trimmed();
        if (!tag.isEmpty() && !metaTags.contains(tag)) metaTags.append(tag);
    }
    for (const auto& tagVal : obj.value(QStringLiteral("tags")).toArray()) {
        const auto tagObj = tagVal.toObject();
        const QString tag = tagObj.value(QStringLiteral("name")).toString().trimmed();
        if (!tag.isEmpty() && !userTags.contains(tag)) userTags.append(tag);
    }
    const auto classify = [](const QStringList& values) {
        QSet<QString> regions;
        for (const auto& tag : values) {
            if (tag.contains("合拍") || tag == "中日合作") return QString("unknown");
            if (QStringList{"中国", "中国大陆", "国产", "国漫", "国创", "国产动画"}.contains(tag)) regions.insert("china");
            else if (QStringList{"日本", "日漫", "日本动画"}.contains(tag)) regions.insert("japan");
            else if (QStringList{"美国", "英国", "法国", "韩国", "加拿大", "德国", "俄罗斯", "中国香港", "中国台湾", "香港", "台湾"}.contains(tag)) regions.insert("other");
        }
        return regions.isEmpty() ? QString{} : regions.size() == 1 ? *regions.cbegin() : QString("unknown");
    };
    auto region = classify(metaTags);
    if (region.isEmpty()) region = classify(userTags);
    QStringList tags = metaTags;
    for (const auto& tag : userTags) if (!tags.contains(tag)) tags.append(tag);

    res[QStringLiteral("id")] = id;
    res[QStringLiteral("title")] = nameCn;
    res[QStringLiteral("originalTitle")] = name;
    res[QStringLiteral("summary")] = summary;
    res[QStringLiteral("airDate")] = airDate;
    res[QStringLiteral("platform")] = platform;
    res[QStringLiteral("eps")] = eps;
    res[QStringLiteral("cover")] = cover;
    res[QStringLiteral("score")] = score > 0.0 ? QString::number(score, 'f', 1) : QString();
    res[QStringLiteral("ratingCount")] = total;
    res[QStringLiteral("tags")] = tags;
    res["metaTags"] = metaTags;
    res["userTags"] = userTags;
    res["region"] = region.isEmpty() ? "unknown" : region;

    // Episodes
    QVariantList epsList;
    if (!episodesJson.isEmpty()) {
        const auto epDoc = QJsonDocument::fromJson(episodesJson);
        const auto epArray = epDoc.isObject() ? epDoc.object().value(QStringLiteral("data")).toArray() : epDoc.array();
        for (const auto& val : epArray) {
            if (stop.stop_requested()) break;
            const auto epObj = val.toObject();
            const int epType = epObj.value(QStringLiteral("type")).toInt();
            // type 0 = 本篇
            if (epType != 0 && epObj.contains(QStringLiteral("type"))) continue;

            const qint64 epId = epObj.value(QStringLiteral("id")).toInteger();
            const double sortNum = epObj.value(QStringLiteral("sort")).toDouble();
            QString epName = epObj.value(QStringLiteral("name_cn")).toString().trimmed();
            if (epName.isEmpty()) epName = epObj.value(QStringLiteral("name")).toString().trimmed();
            if (epName.isEmpty()) epName = QStringLiteral("第 %1 话").arg(sortNum > 0 ? QString::number(sortNum) : QString::number(epId));

            QVariantMap ep;
            ep[QStringLiteral("id")] = epId;
            ep[QStringLiteral("sort")] = sortNum;
            ep[QStringLiteral("title")] = epName;
            ep[QStringLiteral("airDate")] = epObj.value(QStringLiteral("airdate")).toString();
            epsList.append(ep);
        }
    }
    res[QStringLiteral("episodes")] = epsList;

    return res;
}
