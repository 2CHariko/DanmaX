#include "presentation/RuntimeSettings.h"
#include "application/DanmakuSession.h"
#include "application/MediaSession.h"
#include "infrastructure/AnimeMetadataService.h"
#include "infrastructure/LogModel.h"
#include "infrastructure/SettingsStore.h"

RuntimeSettings::RuntimeSettings(SettingsStore& store, MediaSession& media, DanmakuSession& standalone,
                                 AnimeMetadataService& metadata, LogModel& logs, danmaku::Engine& engine)
    : store_(store), media_(media), standalone_(standalone), metadata_(metadata), logs_(logs), engine_(engine) {
    pending_.setSingleShot(true);
    connect(&pending_, &QTimer::timeout, this, [this] { apply(); });
    connect(&store_, &SettingsStore::changed, this, &RuntimeSettings::refresh);
    connect(&store_, &SettingsStore::errorChanged, this, [this] {
        if (!store_.error().isEmpty()) logs_.append("ERROR", store_.error());
    });
}

void RuntimeSettings::attach(DanmakuItem* renderer, QWindow* overlay) {
    pending_.stop();
    render_ = {};
    renderer_ = renderer;
    overlay_ = overlay;
}

void RuntimeSettings::refresh() {
    const auto values = store_.values();
    const auto previous = previous_;
    previous_ = values;
    const auto changed = [&](const QString& key) { return values.value(key) != previous.value(key); };
    if (changed("danmakuServers")) {
        const auto servers = values.value("danmakuServers").toStringList();
        media_.configure(servers);
        standalone_.configure(servers);
    }
    if (changed("homeShowChineseAnime")) metadata_.setShowChineseAnime(values.value("homeShowChineseAnime").toBool());
    if (changed("logToFile") || changed("logLevel"))
        logs_.configure(values.value("logToFile").toBool(), values.value("logLevel").toString());
    if (changed("timeOffset")) emit offsetChanged();
    if (changed("chineseConversion")) emit conversionChanged();
    if (renderer_ && !pending_.isActive() && render_.needsUpdate(values, overlay_)) pending_.start(0);
    emit refreshed();
}

void RuntimeSettings::flush(bool remeasure) {
    if (!pending_.isActive() && !remeasure) return;
    pending_.stop();
    apply(remeasure);
}

void RuntimeSettings::apply(bool remeasure) {
    if (!renderer_) return;
    render_.apply(store_.values(), overlay_, *renderer_, engine_, remeasure);
    emit rendererConfigured();
}
