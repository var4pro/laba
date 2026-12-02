module heatmap.domain;

import std;

namespace heatmap {

namespace {

std::uint8_t computeRedChannelExact(std::uint64_t intensity, std::uint64_t maxIntensity) noexcept {
    if (maxIntensity == 0) {
        return 0;
    }
    if (intensity >= maxIntensity) {
        return 255;
    }

    constexpr std::uint64_t kMaxRgb = 255;
    if (intensity <= std::numeric_limits<std::uint64_t>::max() / kMaxRgb) {
        return static_cast<std::uint8_t>((intensity * kMaxRgb) / maxIntensity);
    }

    // Точное 128-битное вычисление floor(255 * intensity / maxIntensity) без __int128:
    // 255 * intensity = (intensity << 8) - intensity.
    const std::uint64_t shiftedLo = intensity << 8;
    const std::uint64_t shiftedHi = intensity >> 56;
    const std::uint64_t borrow = (shiftedLo < intensity) ? 1 : 0;
    const std::uint64_t prodLo = shiftedLo - intensity;
    const std::uint64_t prodHi = shiftedHi - borrow;

    auto mulU64BySmall = [](std::uint64_t val, std::uint64_t k) noexcept
        -> std::pair<std::uint64_t, std::uint64_t> {
        constexpr std::uint64_t kLowMask = 0xFFFFFFFFULL;
        const std::uint64_t lo32 = (val & kLowMask) * k;
        const std::uint64_t hi32 = (val >> 32) * k + (lo32 >> 32);
        return { hi32 >> 32, (hi32 << 32) | (lo32 & kLowMask) };
    };

    std::uint64_t lo = 0;
    std::uint64_t hi = kMaxRgb;
    while (lo < hi) {
        const std::uint64_t mid = lo + (hi - lo + 1) / 2;
        const auto [mHi, mLo] = mulU64BySmall(maxIntensity, mid);
        if (mHi < prodHi || (mHi == prodHi && mLo <= prodLo)) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    return static_cast<std::uint8_t>(lo);
}

} // namespace

std::ostream& operator<<(std::ostream& os, const RgbColor& color) {
    return os << "RGB(" << static_cast<unsigned>(color.r)
              << ", " << static_cast<unsigned>(color.g)
              << ", " << static_cast<unsigned>(color.b) << ')';
}

std::uint64_t absDiffI64(std::int64_t a, std::int64_t b) noexcept {
    if (a >= b) {
        return static_cast<std::uint64_t>(a) - static_cast<std::uint64_t>(b);
    }
    return static_cast<std::uint64_t>(b) - static_cast<std::uint64_t>(a);
}

std::uint64_t checkedAddU64(std::uint64_t a, std::uint64_t b) {
    if (b > std::numeric_limits<std::uint64_t>::max() - a) {
        throw std::overflow_error("Целочисленное переполнение при сложении интенсивностей (uint64_t)");
    }
    return a + b;
}

std::uint64_t checkedMulU64(std::uint64_t a, std::uint64_t b) {
    if (a != 0 && b > std::numeric_limits<std::uint64_t>::max() / a) {
        throw std::overflow_error("Целочисленное переполнение при умножении вклада источника (uint64_t)");
    }
    return a * b;
}

std::uint64_t computeSourceContribution(const HeatSource& source, std::uint64_t distance) {
    if (distance > source.radius) {
        return 0;
    }
    const std::uint64_t diff = source.radius - distance;
    if (diff == std::numeric_limits<std::uint64_t>::max()) {
        throw std::overflow_error("Целочисленное переполнение при вычислении (R + 1 - d)");
    }
    return checkedMulU64(source.intensity, diff + 1);
}

std::optional<std::pair<std::size_t, std::size_t>> clampAxisRange(
    std::int64_t center,
    std::uint64_t radius,
    std::size_t limit
) noexcept {
    if (limit == 0) {
        return std::nullopt;
    }

    const std::uint64_t maxIndex = limit - 1;
    if (center < 0) {
        const std::uint64_t distToZero = absDiffI64(0, center);
        if (distToZero > radius) {
            return std::nullopt;
        }
        const std::uint64_t rem = radius - distToZero;
        return std::pair<std::size_t, std::size_t>{ 0uz, rem >= maxIndex ? maxIndex : rem };
    }

    const std::uint64_t c = static_cast<std::uint64_t>(center);
    if (c > maxIndex) {
        const std::uint64_t distToMax = c - maxIndex;
        if (distToMax > radius) {
            return std::nullopt;
        }
        const std::uint64_t rem = radius - distToMax;
        return std::pair<std::size_t, std::size_t>{ rem >= maxIndex ? 0uz : (maxIndex - rem), maxIndex };
    }

    const std::size_t lo = (radius >= c) ? 0uz : (c - radius);
    const std::size_t hi = (radius >= maxIndex - c) ? maxIndex : (c + radius);
    return std::pair<std::size_t, std::size_t>{ lo, hi };
}

RgbColor intensityToRgb(std::uint64_t intensity, std::uint64_t maxIntensity) noexcept {
    return RgbColor{ computeRedChannelExact(intensity, maxIntensity), 0, 0 };
}

Heatmap::Heatmap(std::size_t width, std::size_t height)
    : width_(width), height_(height) {
    if (width_ == 0 || height_ == 0) {
        throw std::invalid_argument("Ширина и высота тепловой карты должны быть положительными");
    }
    const auto maxCoord = static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max());
    if (width_ > maxCoord || height_ > maxCoord) {
        throw std::invalid_argument("Размеры карты превышают допустимый диапазон координат");
    }
    if (width_ > std::numeric_limits<std::size_t>::max() / height_) {
        throw std::invalid_argument("Слишком большой размер карты (переполнение числа клеток)");
    }
    cells_.assign(width_ * height_, 0);
}

std::size_t Heatmap::width() const noexcept { return width_; }
std::size_t Heatmap::height() const noexcept { return height_; }
std::size_t Heatmap::cellCount() const noexcept { return cells_.size(); }
bool Heatmap::inBounds(std::size_t x, std::size_t y) const noexcept { return x < width_ && y < height_; }

std::uint64_t Heatmap::at(std::size_t x, std::size_t y) const {
    ensureInBounds(x, y);
    return cells_[y * width_ + x];
}

void Heatmap::set(std::size_t x, std::size_t y, std::uint64_t value) {
    ensureInBounds(x, y);
    cells_[y * width_ + x] = value;
}

void Heatmap::addChecked(std::size_t x, std::size_t y, std::uint64_t delta) {
    ensureInBounds(x, y);
    std::uint64_t& target = cells_[y * width_ + x];
    target = checkedAddU64(target, delta);
}

void Heatmap::clear() noexcept {
    std::ranges::fill(cells_, std::uint64_t{ 0 });
}

std::uint64_t Heatmap::minIntensity() const noexcept { return stats().min; }
std::uint64_t Heatmap::maxIntensity() const noexcept { return stats().max; }

IntensityStats Heatmap::stats() const noexcept {
    if (cells_.empty()) {
        return {};
    }

    IntensityStats result{ .min = cells_.front(), .max = cells_.front() };
    constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
    for (const std::uint64_t value : cells_) {
        result.min = std::min(result.min, value);
        result.max = std::max(result.max, value);
        if (!result.sumOverflowed) {
            if (value > kMaxU64 - result.sum) {
                result.sumOverflowed = true;
            } else {
                result.sum += value;
            }
        }
    }
    return result;
}

std::uint64_t Heatmap::checksum() const noexcept {
    constexpr std::uint64_t kFnvOffset = 14695981039346656037ULL;
    constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

    std::uint64_t hash = kFnvOffset;
    for (const std::uint64_t value : cells_) {
        for (int shift = 0; shift < 64; shift += 8) {
            hash ^= (value >> shift) & 0xFFULL;
            hash *= kFnvPrime;
        }
    }
    return hash;
}

std::span<std::uint64_t> Heatmap::data() noexcept { return cells_; }
std::span<const std::uint64_t> Heatmap::data() const noexcept { return cells_; }

bool operator==(const Heatmap& lhs, const Heatmap& rhs) noexcept {
    return lhs.width_ == rhs.width_ && lhs.height_ == rhs.height_ && lhs.cells_ == rhs.cells_;
}

void Heatmap::ensureInBounds(std::size_t x, std::size_t y) const {
    if (!inBounds(x, y)) {
        throw std::out_of_range("Координаты клетки выходят за границы тепловой карты");
    }
}

} // namespace heatmap
