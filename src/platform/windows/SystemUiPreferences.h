#pragma once
#include <QObject>
#include <QAbstractNativeEventFilter>
#include <functional>

class SystemUiPreferences final : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(bool animationsEnabled READ animationsEnabled NOTIFY changed)
    Q_PROPERTY(bool autoHideScrollBars READ autoHideScrollBars NOTIFY changed)
    Q_PROPERTY(bool transparencyEnabled READ transparencyEnabled NOTIFY changed)
public:
    explicit SystemUiPreferences(QObject* parent = nullptr, std::function<bool()> query = {});
    ~SystemUiPreferences() override;
    bool animationsEnabled() const { return animationsEnabled_; }
    bool autoHideScrollBars() const { return autoHideScrollBars_; }
    bool transparencyEnabled() const { return transparencyEnabled_; }
    bool nativeEventFilter(const QByteArray&, void*, qintptr*) override;
public slots:
    void refresh();
signals:
    void changed();
private:
    std::function<bool()> query_;
    bool animationsEnabled_{true};
    bool autoHideScrollBars_{true};
    bool transparencyEnabled_{false};
};
