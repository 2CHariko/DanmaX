#pragma once
#include "application/AutomaticDanmaku.h"
#include "application/VideoOpenService.h"
#include "infrastructure/RecentVideoStore.h"
#include <QTimer>
#include "application/sources/SourcePreparationService.h"
#include <optional>
class MediaPlaybackHost;
class PlaybackCoordinator;
class SeekController;
class ExternalPlayerStore;

class MediaSession final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject* recent READ recent CONSTANT)
    Q_PROPERTY(QObject* automatic READ automatic CONSTANT)
    Q_PROPERTY(QObject* library READ library CONSTANT)
    Q_PROPERTY(QObject* videoOpen READ videoOpen CONSTANT)
    Q_PROPERTY(QString videoPath READ videoPath NOTIFY stateChanged)
    Q_PROPERTY(QString title READ title NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(QString sourceTitle READ sourceTitle NOTIFY stateChanged)
    Q_PROPERTY(int total READ total NOTIFY stateChanged)
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY stateChanged)
    Q_PROPERTY(bool restoring READ restoring NOTIFY stateChanged)
    Q_PROPERTY(bool restoreFailed READ restoreFailed NOTIFY stateChanged)
    Q_PROPERTY(bool canSelectSource READ canSelectSource NOTIFY stateChanged)
    Q_PROPERTY(double position READ position NOTIFY stateChanged)
    Q_PROPERTY(double duration READ duration NOTIFY stateChanged)
    Q_PROPERTY(bool targetSessionConnected READ connected NOTIFY stateChanged)
    Q_PROPERTY(bool manualMode READ manualMode CONSTANT)
    Q_PROPERTY(quint64 taskId READ taskId NOTIFY stateChanged)
  public:
    enum Intent { Normal, Continue, FromStart };
    Q_ENUM(Intent)
    MediaSession(const QString& data, const QString& cache, MediaPlaybackHost& runtime, PlaybackCoordinator& coordinator, QObject* parent, SeekController& seek, VideoOpenService* service,
                 ExternalPlayerStore* players, MediaMonitor* monitor);
    ~MediaSession() override;
    QObject* recent() { return &recent_; }
    QObject* automatic() { return &automatic_; }
    QObject* library() { return &library_; }
    QObject* videoOpen() { return service_; }
    QString videoPath() const { return video_; }
    QString title() const;
    QString status() const;
    QString error() const { return error_; }
    QString sourceTitle() const { return sourceTitle_; }
    int total() const { return total_; }
    bool active() const { return active_; }
    bool loading() const { return loading_; }
    bool restoring() const { return restoring_; }
    bool restoreFailed() const { return restoreFailed_; }
    bool canSelectSource() const { return active_ && ready_; }
    quint64 taskId() const { return task_; }
    double position() const { return latest_.position; }
    double duration() const { return latest_.duration; }
    bool connected() const;
    bool confirmedMedia() const { return confirmed_; }
    bool sameContent(const MediaSample& sample) const;
    bool restoringRequest(quint64 id) const { return restoring_ && id == seekRequest_; }
    QVariantMap contentMetadata() const { return contentMetadata_; }
    QVariantMap source() const { return source_; }
    PlaybackRecovery* recovery() { return automatic_.playbackRecovery(); }
    bool manualMode() const { return false; }
    QString boundSession() const { return bound_; }
    Q_INVOKABLE void openVideo(const QString& file, int intent = Normal);
    Q_INVOKABLE void retryRestore();
    Q_INVOKABLE void continueAtCurrentPosition();
    Q_INVOKABLE void loadFile(const QString& file);
    Q_INVOKABLE void loadCached(const QString& key);
    void searchForAnime(const QString& title, const QString& episodeTitle = {}, double episodeNumber = 0);
    Q_INVOKABLE void unload();
    Q_INVOKABLE void retryMatching();
    Q_INVOKABLE void cancelMatching();
    Q_INVOKABLE void cancelOnlineSearch();
    Q_INVOKABLE void showAutomaticDanmakuChoice();
    Q_INVOKABLE void searchDanmaku();
    Q_INVOKABLE void copyRecoveryTitle();
    void observe(const MediaSample& sample);
    void deactivate();
    void flush();
    void configure(const QStringList& servers);
    MediaSample latestSample() const { return latest_; }
    void playerExited(bool opening);
  signals:
    void showPanelRequested();
    void endRequested();
    void playerPageRequested();
    void stateChanged();
    void requestOnlineDanmakuSearch();
    void seekRequested(MediaSample expected, double seconds, quint64 request);
    void sourceCommitted();
  private:
    void beginTask(const QString& path);
    bool requireSource();
    void confirmed();
    void adoptContent(const MediaSample& sample);
    void beginRestore();
    void restoreError(const QString& error);
    void prepared();
    void startAutomaticMatching();
    void showSourceFailure(const QString& error);
    void accept(std::vector<danmaku::Item> items, const QString& title, const QVariantMap& source);
    void cancelLoader();
    MediaPlaybackHost& runtime_;
    PlaybackCoordinator& coordinator_;
    SeekController& seek_;
    VideoOpenService* service_;
    ExternalPlayerStore* players_;
    MediaMonitor* monitor_;
    RecentVideoStore recent_;
    AutomaticDanmaku automatic_;
    DanmakuLibrary library_;
    QString video_, bound_, status_, error_, sourceTitle_, cacheRoot_;
    QVariantMap source_;
    QVariantMap contentMetadata_;
    QStringList servers_;
    MediaSample latest_, confirmedSample_;
    struct PreparedSource { std::vector<danmaku::Item> items; QString title; QVariantMap source; };
    std::optional<PreparedSource> preparedSource_;
    QTimer saveTimer_;
    SourcePreparationService loader_;
    quint64 task_{}, loadGeneration_{}, seekRequest_{}, seekTask_{};
    double restorePosition_{}, lastObservedAt_{};
    int intent_{Normal}, total_{};
    bool active_{}, confirmed_{}, ready_{}, loading_{}, restoring_{}, restoreFailed_{}, writing_{}, manualSource_{}, opening_{}, starting_{};
    bool automaticStartPending_{};
    bool restoringOnlineSource_{};
};
