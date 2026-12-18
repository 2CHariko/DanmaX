#pragma once
#include "renderer/DanmakuItem.h"
#include <QWindow>

// Keep render-only changes (including opacity) out of the lane scheduler.
class RenderSettingsController {
  public:
    bool needsUpdate(const QVariantMap& settings, const QWindow* overlay) const {
        return applied_.isEmpty() || geometryChanged(overlay) || schedulerChanged(settings)
            || differs(settings, {"fontFamily", "fontSize", "strokeWidth", "lineSpacing",
                                  "opacity", "textureBudgetAuto", "textureBudgetMiB"});
    }
    void apply(const QVariantMap& settings, const QWindow* overlay, DanmakuItem& renderer,
               danmaku::Engine& engine, bool textChanged) {
        const bool measure = renderer.configure(settings) || textChanged;
        const auto size = dimensions(overlay);
        if (measure || applied_.isEmpty() || geometryChanged(overlay) || schedulerChanged(settings)) {
            const danmaku::Options options{settings["speed"].toDouble(), settings["fixedSeconds"].toDouble(),
                                           renderer.trackHeight(), settings["maxTracks"].toInt(),
                                           settings["maxActive"].toInt(), settings["overlap"].toBool()};
            danmaku::Engine::Measure metrics;
            if (measure) metrics = [&renderer](const auto& item) { return renderer.measure(item); };
            engine.reconfigure(options, size.width(), size.height(), metrics);
        }
        renderer.present(engine);
        applied_ = settings;
        size_ = size;
    }
  private:
    static QSize dimensions(const QWindow* window) { return window ? window->size() : QSize(1920, 1080); }
    bool geometryChanged(const QWindow* window) const { return size_ != dimensions(window); }
    bool differs(const QVariantMap& settings, std::initializer_list<const char*> keys) const {
        for (const auto* key : keys)
            if (settings.value(key) != applied_.value(key)) return true;
        return false;
    }
    bool schedulerChanged(const QVariantMap& settings) const {
        return differs(settings, {"speed", "fixedSeconds", "maxTracks", "maxActive", "overlap"});
    }
    QVariantMap applied_;
    QSize size_;
};
