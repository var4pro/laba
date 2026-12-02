export module heatmap.domain;

import std;

export namespace heatmap {

// Источник воздействия: центр (sx, sy), неотрицательные радиус R и интенсивность A.
struct HeatSource {
    std::int64_t sx = 0;
    std::int64_t sy = 0;
    std::uint64_t radius = 0;
    std::uint64_t intensity = 0;

    [[nodiscard]] friend bool operator==(const HeatSource&, const HeatSource&) = default;
};

struct RgbColor {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    [[nodiscard]] friend bool operator==(const RgbColor&, const RgbColor&) = default;
};

std::ostream& operator<<(std::ostream& os, const RgbColor& color);

struct IntensityStats {
    std::uint64_t min = 0;
    std::uint64_t max = 0;
    std::uint64_t sum = 0;
    bool sumOverflowed = false;
};

// Безопасные целочисленные операции с явным контролем переполнения.
[[nodiscard]] std::uint64_t absDiffI64(std::int64_t a, std::int64_t b) noexcept;
[[nodiscard]] std::uint64_t checkedAddU64(std::uint64_t a, std::uint64_t b);
[[nodiscard]] std::uint64_t checkedMulU64(std::uint64_t a, std::uint64_t b);

// Вклад источника A * max(0, R + 1 - d) с контролем переполнения.
[[nodiscard]] std::uint64_t computeSourceContribution(
    const HeatSource& source,
    std::uint64_t distance
);

// Диапазон координат [lo, hi] в пределах [0, limit - 1], где |v - center| <= radius.
[[nodiscard]] std::optional<std::pair<std::size_t, std::size_t>> clampAxisRange(
    std::int64_t center,
    std::uint64_t radius,
    std::size_t limit
) noexcept;

// Точный цвет клетки RGB(255 * I / M, 0, 0) при M > 0, иначе RGB(0, 0, 0).
[[nodiscard]] RgbColor intensityToRgb(std::uint64_t intensity, std::uint64_t maxIntensity) noexcept;

// Прямоугольная матрица интенсивностей тепловой карты.
class Heatmap {
public:
    Heatmap(std::size_t width, std::size_t height);

    [[nodiscard]] std::size_t width() const noexcept;
    [[nodiscard]] std::size_t height() const noexcept;
    [[nodiscard]] std::size_t cellCount() const noexcept;

    [[nodiscard]] bool inBounds(std::size_t x, std::size_t y) const noexcept;
    [[nodiscard]] std::uint64_t at(std::size_t x, std::size_t y) const;

    void set(std::size_t x, std::size_t y, std::uint64_t value);
    void addChecked(std::size_t x, std::size_t y, std::uint64_t delta);
    void clear() noexcept;

    [[nodiscard]] std::uint64_t minIntensity() const noexcept;
    [[nodiscard]] std::uint64_t maxIntensity() const noexcept;
    [[nodiscard]] IntensityStats stats() const noexcept;
    [[nodiscard]] std::uint64_t checksum() const noexcept;

    [[nodiscard]] std::span<std::uint64_t> data() noexcept;
    [[nodiscard]] std::span<const std::uint64_t> data() const noexcept;

    friend bool operator==(const Heatmap& lhs, const Heatmap& rhs) noexcept;

private:
    void ensureInBounds(std::size_t x, std::size_t y) const;

    std::size_t width_ = 0;
    std::size_t height_ = 0;
    std::vector<std::uint64_t> cells_;
};

[[nodiscard]] bool operator==(const Heatmap& lhs, const Heatmap& rhs) noexcept;

} // namespace heatmap
