#pragma once
#include "renderer/RenderSettingsController.h"
#include <QPointer>
#include <QTimer>

class SettingsStore;
class DanmakuSession;
class MediaSession;
class AnimeMetadataService;
class LogModel;

class RuntimeSettings final : public QObject {
    Q_OBJECT
public:
    RuntimeSettings(SettingsStore& store, MediaSession& media, DanmakuSession& standalone,
                    AnimeMetadataService& metadata, LogModel& logs, danmaku::Engine& engine);
    void attach(DanmakuItem* renderer, QWindow* overlay);
    void refresh();
    void flush(bool remeasure = false);
signals:
    void offsetChanged();
    void conversionChanged();
    void rendererConfigured();
    void refreshed();
private:
    void apply(bool remeasure = false);
    SettingsStore& store_;
    MediaSession& media_;
    DanmakuSession& standalone_;
    AnimeMetadataService& metadata_;
    LogModel& logs_;
    danmaku::Engine& engine_;
    QVariantMap previous_;
    RenderSettingsController render_;
    QPointer<DanmakuItem> renderer_;
    QPointer<QWindow> overlay_;
    QTimer pending_;
};
