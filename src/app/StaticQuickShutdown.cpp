#include <QAbstractEventDispatcher>
#include <QCoreApplication>
#include <QThread>
#include <QTimerEvent>
#include <QtQuick/private/qquickpixmapcache_p.h>
#include <chrono>

namespace {
// Qt 6.11.0 on Windows /MT destroys the GUI thread's Qt TLS before the
// function-static QQuickPixmapCache. Finish its expiry cycle while the
// original dispatcher still exists, after the last QML engine has gone.
void finishPixmapExpiry() {
    auto* dispatcher = QAbstractEventDispatcher::instance();
    auto* cache = QQuickPixmapCache::instance();
    if (!dispatcher || cache->thread() != QThread::currentThread())
        return;

    const auto timers = dispatcher->timersForObject(cache);
    if (timers.size() != 1 || timers.first().interval != std::chrono::seconds(30))
        return;

    // purgeCache() drops unused images, but only timerEvent() both stops the
    // timer and resets the cache's timer ID. Do not pump unrelated events.
    cache->purgeCache();
    QTimerEvent expiry(timers.first().timerId);
    QCoreApplication::sendEvent(cache, &expiry);
}

void registerQuickShutdown() {
    qAddPostRoutine(finishPixmapExpiry);
}
} // namespace

Q_COREAPP_STARTUP_FUNCTION(registerQuickShutdown)
