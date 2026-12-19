#pragma once
#include "infrastructure/AnimeMetadataParser.h"
#include "infrastructure/MetadataCache.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <memory>

// One job per resource. Scopes share disk lookup, parsing and HTTP retries.
class MetadataRequestScheduler final : public QObject {
public:
    using Kind = AnimeMetadataParser::Kind;
    using Result = AnimeMetadataParser::Result;
    explicit MetadataRequestScheduler(MetadataCache& cache, int timeoutMs);
    ~MetadataRequestScheduler() override;
    QString baseUrl() const { return baseUrl_; }
    bool setBaseUrl(QString url);
    bool coolingDown(const QString& key) const;
    bool retain(Kind kind, const QString& identity, const QString& scope, bool force);
    void unsubscribe(const QString& scope);
    void reset();
    QString resourceKey(Kind kind, const QString& identity) const;
    void request(Kind kind, QString identity, QString scope, bool force, std::function<void(Result)> callback);
private:
    struct Watch { QString scope; std::function<void(Result)> callback; };
    struct Job {
        QString key, identity;
        Kind kind;
        qint64 ttl;
        QList<Watch> watches;
        QPointer<QNetworkReply> reply;
        Result cached;
        bool active = true;
        bool force = false;
    };
    void cached(const std::shared_ptr<Job>& job, MetadataCache::Record record, bool legacy = false);
    void network(const std::shared_ptr<Job>& job);
    void parseNetwork(const std::shared_ptr<Job>& job, QByteArray body);
    void publish(const std::shared_ptr<Job>& job, Result result, bool done);
    MetadataCache& cache_;
    QNetworkAccessManager network_;
    QThreadPool worker_;
    QHash<QString, std::shared_ptr<Job>> jobs_;
    QHash<QString, QDateTime> failedAt_;
    QString baseUrl_{QStringLiteral("https://api.bgm.tv")};
    int timeoutMs_;
};
