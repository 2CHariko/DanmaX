#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <string>
#include <vector>

namespace danmaku {
enum class Mode : int { Scroll = 1, Bottom = 4, Top = 5 };
struct Item {
    double time{};
    Mode mode{Mode::Scroll};
    std::string text;
    std::uint32_t color{0xffffff};
    int fontSize{25}; // XML source size; 25 maps to the configured base font.
};
// Only normalized, immutable data may be shared by a session and its engine.
class Dataset {
  public:
    Dataset() = default;
    static Dataset prepare(std::vector<Item> items);
    const std::vector<Item>& items() const {
        static const std::vector<Item> empty;
        return data_ ? *data_ : empty;
    }
    bool empty() const { return items().empty(); }
    std::size_t size() const { return items().size(); }
    const Item& back() const { return items().back(); }
    void clear() { data_.reset(); }

    template<class Convert, class Cancel>
    Dataset translated(Convert convert, Cancel cancelled) const {
        std::vector<Item> result;
        result.reserve(size());
        for (const auto& item : items()) {
            if (cancelled()) return {};
            result.push_back({item.time, item.mode, convert(item.text), item.color, item.fontSize});
        }
        return Dataset(std::move(result));
    }
  private:
    explicit Dataset(std::vector<Item> data)
        : data_(std::make_shared<const std::vector<Item>>(std::move(data))) {}
    std::shared_ptr<const std::vector<Item>> data_;
};
struct Options {
    double speed{180}, fixedSeconds{5}, trackHeight{36};
    int maxTracks{18}, maxActive{500};
    bool overlap{};
};
struct Active {
    bool alive{};
    std::uint64_t id{};
    std::size_t item{};
    Mode mode{};
    double x{}, y{}, width{}, height{}, remaining{};
    double age{}; // Animation time already displayed, excluding pauses.
};
class Engine {
  public:
    struct Extent {
        double width{}, height{};
        Extent(double w, double h = 0) : width(w), height(h) {}
    };
    using Measure = std::function<Extent(const Item&)>;
    void load(std::vector<Item> items);
    void configure(Options options, double width, double height);
    // Preserve timeline, IDs and motion. A measure callback requests live text remeasurement.
    void reconfigure(Options options, double width, double height, const Measure& measure = {});
    void seek(double position);
    void clear();
    // Unload the file and release all pool/occupancy storage; keep playback options.
    void unload();
    void loadDataset(Dataset data);
    Dataset useTranslation(Dataset data);
    enum class Discontinuity { Detect, Explicit };
    void tick(double position, double elapsed, bool playing, const Measure& measure, bool emitNew = true,
              Discontinuity discontinuity = Discontinuity::Detect);
    [[nodiscard]] const std::vector<Item>& items() const {
        return dataset_.items();
    }
    [[nodiscard]] const std::vector<Active>& activeSlots() const {
        return slots_;
    }
    [[nodiscard]] const std::vector<std::size_t>& activeIndices() const { return active_; }
    [[nodiscard]] std::size_t activeCount() const {
        return activeCount_;
    }
    [[nodiscard]] bool finished() const {
        return cursor_ >= dataset_.size() && activeCount_ == 0;
    }
    [[nodiscard]] std::uint64_t dropped() const {
        return dropped_;
    }
    [[nodiscard]] std::uint64_t retiredBySettings() const { return retiredBySettings_; }
    [[nodiscard]] std::uint64_t suppressedWhileHidden() const { return suppressedWhileHidden_; }
    [[nodiscard]] double position() const {
        return position_;
    }

  private:
    int fittingLanes(Mode mode, double height) const;
    double laneY(Mode mode, int lane, double height) const;
    bool spawn(std::size_t index, Extent extent);
    void rebuildOccupancy();
    void indexSlot(std::size_t slot);
    bool fits(const Active& candidate) const;
    Dataset dataset_;
    std::vector<Active> slots_;
    std::vector<std::size_t> free_;
    std::vector<std::size_t> active_;
    std::vector<std::vector<std::size_t>> occupancy_;
    Options options_;
    double width_{1920}, height_{1080}, position_{}, lastPosition_{};
    bool initialized_{};
    std::size_t cursor_{}, activeCount_{}, overlapTrack_{};
    std::uint64_t sequence_{}, dropped_{}, retiredBySettings_{}, suppressedWhileHidden_{};
};
} // namespace danmaku
