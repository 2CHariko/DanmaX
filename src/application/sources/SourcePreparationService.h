#pragma once
#include "infrastructure/XmlLoader.h"
#include <QThreadPool>
#include <memory>

// One independent lane per owner. Only destruction waits for cooperative work.
// Workers never dereference a session. Queued callbacks hold no XML payload.
template<class Result>
class LatestPreparation final : public QObject {
  public:
    LatestPreparation() { pool_.setMaxThreadCount(1); }
    ~LatestPreparation() override { cancel(); pool_.waitForDone(); }
    void cancel() {
        stop_.request_stop();
        pool_.clear();
        pending_.reset();
    }
    using Progress = std::function<void(int)>;
    template<class Work, class Done>
    void start(Work work, Done done, Progress progress = {}) {
        cancel();
        stop_ = std::stop_source{};
        pending_ = std::make_shared<Result>();
        pool_.start([this, work = std::move(work), done = std::move(done),
                     progress = std::move(progress), token = stop_.get_token(), result = pending_]() mutable {
            if (token.stop_requested()) return;
            std::weak_ptr<Result> weak = result;
            Progress report;
            if (progress) {
                report = [this, weak, progress](int value) {
                    QMetaObject::invokeMethod(this, [this, weak, progress, value] {
                        if (pending_ && pending_ == weak.lock()) progress(value);
                    }, Qt::QueuedConnection);
                };
            }
            *result = work(token, report);
            if (token.stop_requested()) return;
            QMetaObject::invokeMethod(this, [this, weak, done = std::move(done)]() mutable {
                if (!pending_ || pending_ != weak.lock()) return;
                auto ready = std::move(pending_);
                done(std::move(*ready));
            }, Qt::QueuedConnection);
        });
    }
  private:
    QThreadPool pool_;
    std::stop_source stop_;
    std::shared_ptr<Result> pending_;
};

class SourcePreparationService {
  public:
    void cancel() { xml_.cancel(); }
    void prepareXml(const QString& path, std::function<void(XmlResult)> done,
                    std::function<void(int)> progress = {}) {
        xml_.start([path](std::stop_token stop, const auto& report) {
            return readDanmakuXml(path, stop, report);
        }, std::move(done), std::move(progress));
    }
  private:
    LatestPreparation<XmlResult> xml_;
};
