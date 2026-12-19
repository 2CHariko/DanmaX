#pragma once
#include <QDateTime>
#include <QVariant>
#include <stop_token>

class AnimeMetadataParser final {
public:
    static constexpr qint64 maxResponse = 16LL * 1024 * 1024;
    enum class Kind { Calendar, Subject, Episodes, Search };
    struct Result {
        QVariant value;
        QDateTime fetchedAt;
        bool available = false;
        bool refreshing = false;
        bool stale = false;
        QString error;
    };
    static Result parseResource(Kind kind, const QString& identity, const QByteArray& data, int weekday);
private:
    struct CalendarParsed {
        QVariantList weeklyCalendar, airingToday, topRated;
        QVariantMap heroAnime;
        QString error;
    };
    static CalendarParsed parseCalendarJson(const QByteArray&, int weekday, std::stop_token stop = {});
    static QVariantMap parseSubjectDetail(const QByteArray&, const QByteArray& episodes = {}, std::stop_token stop = {});
};
