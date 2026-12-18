#pragma once
#include "application/playback/MediaConnection.h"
#include "application/SessionPorts.h"
#include "application/diagnostics/PerformanceMonitor.h"
#include "infrastructure/AnimeMetadataService.h"
#include "core/DanmakuEngine.h"
#include "core/MediaClock.h"
#include "application/DanmakuLibrary.h"
#include "application/AutomaticDanmaku.h"
#include "application/VideoOpenService.h"
#include "application/PlaybackCoordinator.h"
#include "application/DanmakuSession.h"
#include "application/MediaSession.h"
#include "application/NowPlayingModel.h"
#include "application/SeekController.h"
#include "infrastructure/ExternalPlayerStore.h"
#include "infrastructure/LogModel.h"
#include "infrastructure/SettingsStore.h"
#include "platform/windows/MediaMonitor.h"
#include "platform/windows/SystemUiPreferences.h"
#include "infrastructure/ChineseConverter.h"
 #include "renderer/DanmakuItem.h"
#include "renderer/RenderSettingsController.h"
 #include "platform/windows/ToolbarInputFilter.h"
#include "platform/windows/ToolbarPointerMonitor.h"
#include "platform/windows/WindowLayerController.h"
#include "platform/windows/VideoViewportController.h"
#include "platform/windows/PlaybackPresentationController.h"
#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>
#include <QWindow>
#include "application/sources/SourcePreparationService.h"
#include <functional>
#include <memory>
struct XmlResult;
class AppController final : public QObject, private StandalonePlayback, private MediaPlaybackHost {
    Q_OBJECT
    Q_PROPERTY(QObject* settings READ settings CONSTANT)
    Q_PROPERTY(QObject* logs READ logs CONSTANT)
    Q_PROPERTY(QObject* library READ library CONSTANT)
    Q_PROPERTY(QObject* videoOpen READ videoOpen CONSTANT)
    Q_PROPERTY(QObject* media READ media CONSTANT)
    Q_PROPERTY(QObject* standalone READ standalone CONSTANT)
    Q_PROPERTY(QObject* nowPlaying READ nowPlaying CONSTANT)
    Q_PROPERTY(QObject* players READ players CONSTANT)
    Q_PROPERTY(QObject* metadata READ metadata CONSTANT)
    Q_PROPERTY(QObject* uiPreferences READ uiPreferences CONSTANT)
    Q_PROPERTY(QObject* toolbarPointer READ toolbarPointer CONSTANT)
    Q_PROPERTY(QObject* videoViewport READ videoViewport CONSTANT)
    Q_PROPERTY(QObject* presentation READ presentation CONSTANT)
    Q_PROPERTY(bool embeddedVideo READ embeddedVideo NOTIFY stateChanged)
    Q_PROPERTY(QString sourceTitle READ sourceTitle NOTIFY stateChanged)
    Q_PROPERTY(bool targetSessionConnected READ targetSessionConnected NOTIFY stateChanged)
    Q_PROPERTY(QStringList screens READ screens NOTIFY screensChanged)
    Q_PROPERTY(QStringList fontFamilies READ fontFamilies NOTIFY fontFamiliesChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY stateChanged)
    Q_PROPERTY(QString mediaTitle READ mediaTitle NOTIFY stateChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY stateChanged)
    Q_PROPERTY(int loadProgress READ loadProgress NOTIFY stateChanged)
    Q_PROPERTY(bool running READ running NOTIFY stateChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(bool manualMode READ manualMode NOTIFY stateChanged)
    Q_PROPERTY(PlaybackState playbackState READ playbackState NOTIFY stateChanged)
    Q_PROPERTY(bool completed READ completed NOTIFY stateChanged)
    Q_PROPERTY(bool overlayVisible READ overlayVisible NOTIFY stateChanged)
    Q_PROPERTY(bool toolbarPresentationAllowed READ toolbarPresentationAllowed NOTIFY stateChanged)
    Q_PROPERTY(bool danmakuVisible READ danmakuVisible WRITE setDanmakuVisible NOTIFY danmakuVisibleChanged)
     Q_PROPERTY(int total READ total NOTIFY stateChanged)
    Q_PROPERTY(double position READ position NOTIFY metricsChanged)
    Q_PROPERTY(double danmakuPosition READ danmakuPosition NOTIFY metricsChanged)
    Q_PROPERTY(double duration READ duration NOTIFY stateChanged)
    Q_PROPERTY(QVariantMap metrics READ metrics NOTIFY metricsChanged)
    Q_PROPERTY(bool hasFluentIcons READ hasFluentIcons CONSTANT)
  public:
    enum PlaybackState { Empty, Ready, Playing, Paused, Completed, WaitingForPlayer, PlayerStopped, SyncTimeout };
    Q_ENUM(PlaybackState)
    using ForegroundQuery = std::function<bool(const QString&)>;
    using MainForegroundQuery = std::function<bool(QWindow*)>;
    explicit AppController(QString dataDirectory, QObject* parent = nullptr,
                           ForegroundQuery foregroundQuery = {}, QString cacheDirectory = {},
                           MainForegroundQuery mainForegroundQuery = {},
                           ToolbarPointerMonitor::CursorQuery cursorQuery = {},
                           WindowLayerController::Positioner positioner = {}, VideoOpenService::Hooks videoHooks = {});
    ~AppController() override;
    QObject* settings() {
        return &settings_;
    }
    QObject* logs() {
        return &logs_;
    }
    QObject* library() { return media_.library(); }
    QObject* automatic() { return media_.automatic(); }
    QObject* videoOpen() { return &videoOpen_; }
    QObject* danmaku() { return &danmaku_; }
    QObject* standalone() { return &danmaku_; }
    QObject* media() { return &media_; }
    QObject* coordinator() { return &coordinator_; }
    QObject* nowPlaying() { return &nowPlaying_; }
    QObject* players() { return &players_; }
    QObject* metadata() { return &metadata_; }
    QObject* uiPreferences() { return &uiPreferences_; }
    QObject* toolbarPointer() { return &toolbarPointer_; }
    QObject* videoViewport() { return &videoViewport_; }
    QObject* presentation() { return &presentation_; }
    bool embeddedVideo() const { return media_.active() && monitor_.embedded(media_.boundSession()); }
    Q_INVOKABLE bool requestClose();
    bool closingApplication() const { return closingApplication_; }
    QString sourceTitle() const { return sourceTitle_; }
    QVariantList sessions() const {
        return sessions_;
    }
    bool targetSessionConnected() const { return connection_.connected(); }
    QStringList screens() const;
    Q_INVOKABLE QObject* screenForName(const QString& name) const;
    QStringList fontFamilies();
    QString status() const {
        return status_;
    }
    QString error() const {
        return error_;
    }
    QString filePath() const {
        return file_;
    }
    QString mediaTitle() const {
        return mediaTitle_;
    }
    bool loading() const {
        return loading_;
    }
    int loadProgress() const {
        return progress_;
    }
    bool running() const {
        return running_;
    }
    bool playing() const {
        return playing_;
    }
    bool manualMode() const {
        return manual_;
    }
    PlaybackState playbackState() const { return playbackState_; }
    bool completed() const { return playbackState_ == Completed; }
    bool overlayVisible() const {
        return visible_;
    }
    bool toolbarPresentationAllowed() const { return toolbarAllowed_; }
    bool danmakuVisible() const {
        return danmakuVisible_;
    }
     void setDanmakuVisible(bool visible);
    ToolbarInputFilter* toolbarInputFilter() {
        return &toolbarInputFilter_;
    }
     int total() const {
        return static_cast<int>(engine_.items().size());
    }
    double position() const {
        return position_;
    }
    double danmakuPosition() const;
    double duration() const {
        return duration_;
    }
    QVariantMap metrics() const {
        return metrics_;
    }
    bool hasFluentIcons() const;
    Q_INVOKABLE void attach(QObject* renderer, QObject* overlay, QObject* toolbar = nullptr,
                           QObject* mainWindow = nullptr);
    // Low-level C++ test drivers. Product entry points belong to the two sessions.
    void loadFile(const QString& path);
    void cancelLoad();
    void start(bool manual = false);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void unload();
    void setManualMode(bool manual);
    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void seek(double position);
    void setRenderTestSession(const QString& id);
    Q_INVOKABLE void exportLogs(const QString& path);
     Q_INVOKABLE void clearError();
     Q_INVOKABLE void clearActiveDanmaku();
     Q_INVOKABLE void stepTimeOffset(double delta);
     Q_INVOKABLE void stepFontSize(int delta);
     Q_INVOKABLE void showMainWindow();
     Q_INVOKABLE void showMatchingWindow(QObject* window, int width, int height);
    Q_INVOKABLE void showOnlineDanmakuForAnime(const QString& animeTitle, const QString& episodeTitle = {}, double episodeNumber = 0);
    Q_INVOKABLE void loadCachedDanmaku(const QString& key);
    Q_INVOKABLE void showAutomaticDanmakuChoice();
    Q_INVOKABLE void copyRecoveryTitle();
    void beginDemo(int activeCount = 40);
    void writeReport(const QString& path);
  signals:
    void stateChanged();
    void metricsChanged();
    void sessionsChanged();
    void screensChanged();
    void fontFamiliesChanged();
    void danmakuVisibleChanged();
     void loadCompleted(bool success);
     void requestShowMainWindow();
    void requestNavigateToPage(int page, int sourceTab = 0);
    void requestOnlineDanmakuSearch();
    void closeReady();

  private slots:
    void onSample(const MediaSample& sample);

  private:
    quint64 mediaGeneration() const override { return connection_.generation(); }
    void commitStandalone(danmaku::Dataset data, const QString& title, const QString& file) override;
    void handoff(PlaybackCoordinator::Owner owner);
    void bindMedia(const QString& id);
    void presentMedia(std::vector<danmaku::Item> items, const QString& title, MediaSample sample);
    void clearMediaItems();
    void commitDanmakuItems(std::vector<danmaku::Item> items, const QString& title, const QVariantMap& metadata = {});
    void unloadDanmaku();
    QString boundSession() const;
    double sourceTime() const;
    void tick();
    void configure();
    void applyRendererSettings(bool remeasure = false);
    void discardLoad();
    void resetPlayback(bool unloadSource);
    void setPlaybackState(PlaybackState state);
    void resetDanmakuTimeline();
    void clearDisconnectedContent();
    void commitItems(danmaku::Dataset items, const QString& title);

    void fail(const QString& message, bool danmaku = false);
    void applyChineseConversion();
    void updateWindow();
    bool updatePresentationVisibility(bool forceForeground = false, bool notify = true);
    void updateMetrics();
    void refreshFontFamilies(bool notify = true);
    static QString localPath(const QString& path);
    SettingsStore settings_;
    LogModel logs_;
    PlaybackCoordinator coordinator_;
    DanmakuSession danmaku_;
    AnimeMetadataService metadata_;
    VideoOpenService videoOpen_;
    ExternalPlayerStore players_;
    bool bindingVideo_{};
    bool automaticCommit_{}, automaticSource_{};
    SystemUiPreferences uiPreferences_;
    VideoViewportController videoViewport_;
    PlaybackPresentationController presentation_;
    MediaMonitor monitor_;
    SeekController seek_;
    MediaSession media_;
    NowPlayingModel nowPlaying_;
    bool presentingMedia_{};
    bool closingApplication_{};
    bool startup_{true};
    MediaConnection connection_;
    bool disconnectedContentCleared_{};
    ForegroundQuery foregroundQuery_;
    MainForegroundQuery mainForegroundQuery_;
    danmaku::Engine engine_;
    danmaku::Dataset rawItems_;
    LatestPreparation<danmaku::Dataset> conversion_;
    danmaku::MediaClock mediaClock_;
    QPointer<DanmakuItem> renderer_;
    QPointer<QWindow> overlay_;
    QPointer<QWindow> toolbarWindow_;
    QPointer<QWindow> mainWindow_;
    ToolbarInputFilter toolbarInputFilter_;
    ToolbarPointerMonitor toolbarPointer_;
    WindowLayerController windowLayers_;
    QTimer timer_, connectionTimer_, metricsTimer_, disconnectCleanup_;
    QElapsedTimer frameTime_, sampleTime_, foregroundTime_;
    SourcePreparationService loader_;
    quint64 onlineLoadGeneration_{};
    double lastSampleObservedAt_{};
    bool syncConnected_{};
    PlaybackState playbackState_{Empty};
    QString sourceTitle_;
    QString renderTestSession_; // Synthetic clock input for C++ renderer tests, never persisted or exposed to QML.
    QVariantList sessions_;
    QStringList fontFamilies_;
    bool fontsLoaded_{};
    QVariantMap metrics_, lastSettings_;
    RenderSettingsController renderSettings_;
    bool rendererSettingsPending_{};
    QString status_{QStringLiteral("请选择弹幕文件")}, error_, file_, mediaTitle_, mediaIdentity_;
    bool foreground_{true};
    bool panelForeground_{}, desiredOverlayAllowed_{}, toolbarAllowed_{}, presentationUpdating_{};
    bool awaitingInitialExposure_{};
    bool loading_{}, running_{}, playing_{}, manual_{}, visible_{}, snapshotDirty_{true}, demo_{}, danmakuVisible_{true};
    int progress_{};
    double position_{}, duration_{}, loadedDuration_{}, rate_{1};
    PerformanceMonitor performance_;
};
