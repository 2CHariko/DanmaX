#pragma once
#include "infrastructure/OnlineDanmakuData.h"
#include <QObject>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QTimer>
#include <QThreadPool>
#include <functional>
#include <memory>
#include <stop_token>

class DanmakuLibrary final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList servers READ servers NOTIFY changed)
    Q_PROPERTY(QString activeServer READ activeServer NOTIFY changed)
    Q_PROPERTY(QVariantList animes READ animes NOTIFY changed)
    Q_PROPERTY(QVariantList episodes READ episodes NOTIFY changed)
    Q_PROPERTY(QVariantList cachedEntries READ cachedEntries NOTIFY cacheChanged)
    Q_PROPERTY(QString selectedAnime READ selectedAnime NOTIFY changed)
    Q_PROPERTY(QString selectedEpisode READ selectedEpisode NOTIFY changed)
    Q_PROPERTY(bool selectedCached READ selectedCached NOTIFY cacheChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool searchingAnime READ searchingAnime NOTIFY changed)
    Q_PROPERTY(bool loadingEpisodes READ loadingEpisodes NOTIFY changed)
    Q_PROPERTY(bool scanning READ scanning NOTIFY cacheChanged)
    Q_PROPERTY(int progress READ progress NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool statusHint READ statusHint NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString searchKeyword READ searchKeyword NOTIFY searchKeywordChanged)
    Q_PROPERTY(QString requestedEpisode READ requestedEpisode NOTIFY changed)
  public:
    explicit DanmakuLibrary(QString cacheRoot, QObject* parent = nullptr, int timeoutMs = 30000, bool scanOnStart = true);
    ~DanmakuLibrary() override;
    QStringList servers() const { return servers_; }
    QString activeServer() const { return server_; }
    QVariantList animes() const { return animes_; }
    QVariantList episodes() const { return episodes_; }
    QVariantList cachedEntries() const { return entries_; }
    QString selectedAnime() const { return animeId_; }
    QString selectedEpisode() const { return episodeId_; }
    bool selectedCached() const;
    bool busy() const { return busy_; }
    bool searchingAnime() const { return busy_ && operation_ == Operation::Search; }
    bool loadingEpisodes() const { return busy_ && operation_ == Operation::Episodes; }
    bool scanning() const { return scanning_; }
    int progress() const { return progress_; }
    QString status() const { return status_; }
    bool statusHint() const { return statusHint_; }
    QString error() const { return error_; }
    QString searchKeyword() const { return searchKeyword_; }
    QString requestedEpisode() const;
    void setServers(const QStringList& addresses);
    Q_INVOKABLE void searchAnime(const QString& keyword);
    Q_INVOKABLE void searchAnimeForEpisode(const QString& keyword, const QString& episodeTitle, double episodeNumber);
    Q_INVOKABLE void selectAnime(const QString& id);
    Q_INVOKABLE void selectEpisode(const QString& id);
    Q_INVOKABLE void downloadEpisode(bool refresh = false);
    Q_INVOKABLE void loadCached(const QString& key);
    Q_INVOKABLE void removeCached(const QString& key);
    Q_INVOKABLE void refreshCache();
    Q_INVOKABLE void cancel();
    std::shared_ptr<OnlineDanmakuResult> takeReadyResult();
    void loadKnownAnime(const QVariantMap& metadata, double episodeNumber);
    void loadKnownEpisode(const QVariantMap& metadata);
    void setSearchKeyword(const QString& keyword);
    void clearSelection();
  signals:
    void changed();
    void searchKeywordChanged();
    void cacheChanged();
    void sourceLoadStarted();
    void operationStarted();
    void operationFailed(const QString& error);
    void sourceReady();
  private:
    struct Work {
        QVariantList list;
        std::shared_ptr<OnlineDanmakuResult> result;
        QString error;
        QStringList aliases;
    };
    enum class Operation { Other, Search, Episodes };
    Operation operation_{Operation::Other};
    void begin(const QString& status, bool sourceLoad = false, Operation operation = Operation::Other);
    void fail(const QString& error);
    void startAttempts(std::function<void()> attempt);
    void nextAttempt(const QString& reason = {});
    void request(const QString& path, const QString& query,
                 std::function<void(QByteArray)> completed);
    void work(std::function<Work(std::stop_token)> action, std::function<void(Work)> completed);
    void fetchEpisode(QVariantMap metadata);
    void acceptResult(std::shared_ptr<OnlineDanmakuResult> result);
    QVariantMap episodeMetadata() const;
    void invalidate();
    void matchRequestedEpisode();
    void selectAnimeChecked(const QString& id, bool verifyTitle);
    QString searchKeyword_, requestedEpisodeTitle_;
    double requestedEpisodeNumber_{};
    QString directory_, server_, animeId_, episodeId_, status_, error_;
    QStringList servers_, attemptErrors_;
    qsizetype attemptIndex_{-1};
    QString operationStatus_;
    std::function<void()> attempt_;
    QVariantList animes_, episodes_, entries_;
    QNetworkAccessManager network_;
    QPointer<QNetworkReply> reply_;
    QTimer deadline_;
    int timeoutMs_, progress_{-1};
    bool busy_{}, scanning_{}, statusHint_{};
    quint64 generation_{}, scanGeneration_{};
    QThreadPool worker_, scanner_;
    std::stop_source workerStop_, scannerStop_;
    std::shared_ptr<Work> pending_;
    std::shared_ptr<QVariantList> pendingScan_;
    std::shared_ptr<OnlineDanmakuResult> ready_;
};
