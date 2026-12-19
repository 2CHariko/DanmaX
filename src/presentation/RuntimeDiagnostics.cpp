#include "presentation/RuntimeDiagnostics.h"
#include "presentation/PlaybackRuntime.h"
#include "application/diagnostics/PerformanceMonitor.h"
#include "platform/windows/WindowQueries.h"
#include "renderer/DanmakuItem.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QScreen>

QVariantMap RuntimeDiagnostics::collect(const danmaku::Engine& engine, DanmakuItem* renderer, QWindow* overlay,
                                       PerformanceMonitor& performance, const QVariantMap& embedded,
                                       double position, quint64 generation, int playbackState) {
    auto metrics = WindowQueries::processMetrics();
    metrics["embeddedPlayback"] = embedded;
    metrics["active"] = static_cast<int>(engine.activeCount());
    metrics["dropped"] = static_cast<qulonglong>(engine.dropped());
    metrics["retiredBySettings"] = static_cast<qulonglong>(engine.retiredBySettings());
    metrics["suppressedWhileHidden"] = static_cast<qulonglong>(engine.suppressedWhileHidden());
    metrics["danmakuPosition"] = position;
    metrics["mediaGeneration"] = static_cast<qulonglong>(generation);
    metrics["playbackState"] = static_cast<int>(playbackState);
    performance.collect(metrics);
    if (renderer) {
        metrics["cacheEntries"] = renderer->cacheEntries();
        metrics["cacheHits"] = static_cast<qulonglong>(renderer->cacheHits());
        metrics["cacheMisses"] = static_cast<qulonglong>(renderer->cacheMisses());
        metrics["renderBackend"] = renderer->imageBackend() ? "cached-raster" : "qt-text";
        metrics["snapshotCount"] = renderer->snapshotCount();
        metrics["imageNodes"] = renderer->imageNodeCount();
        metrics["textFallbackNodes"] = renderer->sceneEntries() - renderer->imageNodeCount();
        metrics["sceneEntries"] = renderer->sceneEntries();
        metrics["textureEstimatedBytes"] = renderer->textureBytes();
        metrics["textureBudgetBytes"] = renderer->textureBudgetBytes();
        metrics["textureDemandBytes"] = renderer->textureDemandBytes();
        metrics["textureFallbackReasons"] = renderer->textureFallbackReasons();
    }
    if (overlay) {
        metrics["width"] = overlay->width();
        metrics["height"] = overlay->height();
        metrics["dpr"] = overlay->devicePixelRatio();
    }
    return metrics;
}

void RuntimeDiagnostics::writeReport(const QString& path, QVariantMap& metrics, PlaybackRuntime& playback,
                                     QWindow* overlay, const QObject& validation, const Snapshot& snapshot) {
    metrics["sessions"] = snapshot.sessions;
    metrics["mediaTitle"] = snapshot.mediaTitle;
    metrics["position"] = snapshot.position;
    metrics["duration"] = snapshot.duration;
    metrics["playing"] = snapshot.playing;
    metrics["status"] = snapshot.status;
    metrics["qtVersion"] = qVersion();
    metrics["requestedCount"] = snapshot.total;
    metrics["videoPosition"] = playback.nowPlaying().position();
    metrics["videoDuration"] = playback.nowPlaying().duration();
    metrics["videoPlaying"] = playback.nowPlaying().playing();
    metrics["videoActive"] = playback.nowPlaying().active();
    metrics["videoViewportShown"] = playback.videoViewport().shown();
    metrics["videoOverlayFollow"] = playback.videoViewport().followMetrics();
    metrics["videoHandle"] = QString::number(playback.videoViewport().nativeHandle());
    metrics["videoConnection"] = playback.media().boundSession();
    metrics["presentation"] = playback.presentation().diagnostics();
    metrics["fullscreen"] = playback.presentation().fullscreen();
    metrics["fullscreenControlsVisible"] = playback.presentation().controlsVisible();
    metrics["videoError"] = playback.nowPlaying().error();
    metrics["validationElapsedSeconds"] = validation.property("validationElapsedSeconds");
    metrics["validationFullscreenSamples"] = validation.property("validationFullscreenSamples");
    metrics["validationQmlWarning"] = validation.property("validationQmlWarning");
    metrics["validationPlayingSamples"] = validation.property("validationPlayingSamples");
    metrics["validationChecks"] = validation.property("validationChecks");
    metrics["metricNote"] =
        "p95/p99 are GUI tick intervals; presentedPerSecond counts overlay frameSwapped, not optical FPS; CPU normalized across logical processors";
    if (overlay) {
        if (auto* screen = overlay->screen()) metrics["refreshRate"] = screen->refreshRate();
        metrics.insert(WindowQueries::windowMetrics(overlay->winId()));
    }
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(QJsonObject::fromVariantMap(metrics)).toJson());
        file.commit();
    }
}
