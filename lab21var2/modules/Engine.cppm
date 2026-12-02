export module heatmap.engine;

import std;
export import heatmap.domain;

export namespace heatmap {

// Три режима выполнения задачи.
enum class ExecutionMode : std::uint8_t {
    SingleThread = 1,
    MultiThreadUnsync = 2,
    MultiThreadSync = 3
};

[[nodiscard]] std::string toString(ExecutionMode mode);
[[nodiscard]] ExecutionMode parseExecutionMode(std::string_view text);

// Промежуточная статистика потока (собирается локально без I/O и блокировок).
struct ThreadExecutionStats {
    std::size_t threadIndex = 0;
    std::size_t sourcesProcessed = 0;
    std::size_t cellUpdates = 0;
    std::uint64_t expectedContributionSum = 0;
    bool expectedSumOverflowed = false;
    double elapsedMs = 0.0;
};

struct ExecutionReport {
    ExecutionMode mode = ExecutionMode::SingleThread;
    std::size_t threadsUsed = 1;
    std::chrono::system_clock::time_point startWall{};
    std::chrono::system_clock::time_point endWall{};
    double computeElapsedMs = 0.0;
    std::uint64_t expectedTotalSum = 0;
    bool expectedTotalOverflowed = false;
    std::vector<ThreadExecutionStats> threadStats;
};

// Абстрактный контракт вычислителя тепловой карты (Strategy / OCP / DIP).
class IHeatmapCalculator {
public:
    virtual ~IHeatmapCalculator() = default;

    [[nodiscard]] virtual ExecutionMode mode() const noexcept = 0;
    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual ExecutionReport compute(
        Heatmap& map,
        std::span<const HeatSource> sources,
        std::size_t threadCount
    ) const = 0;

protected:
    IHeatmapCalculator() = default;
    IHeatmapCalculator(const IHeatmapCalculator&) = default;
    IHeatmapCalculator(IHeatmapCalculator&&) noexcept = default;
    IHeatmapCalculator& operator=(const IHeatmapCalculator&) = delete;
    IHeatmapCalculator& operator=(IHeatmapCalculator&&) = delete;
};

// Режим 1: без применения многопоточности.
class SingleThreadCalculator final : public IHeatmapCalculator {
public:
    [[nodiscard]] ExecutionMode mode() const noexcept override;
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] ExecutionReport compute(
        Heatmap& map,
        std::span<const HeatSource> sources,
        std::size_t threadCount
    ) const override;
};

// Режим 2: многопоточный без примитивов синхронизации (гонки на общей матрице).
class UnsynchronizedParallelCalculator final : public IHeatmapCalculator {
public:
    [[nodiscard]] ExecutionMode mode() const noexcept override;
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] ExecutionReport compute(
        Heatmap& map,
        std::span<const HeatSource> sources,
        std::size_t threadCount
    ) const override;
};

// Режим 3: многопоточный с синхронизацией (построчные alignas(64) std::mutex + std::lock_guard).
class SynchronizedParallelCalculator final : public IHeatmapCalculator {
public:
    [[nodiscard]] ExecutionMode mode() const noexcept override;
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] ExecutionReport compute(
        Heatmap& map,
        std::span<const HeatSource> sources,
        std::size_t threadCount
    ) const override;
};

[[nodiscard]] std::unique_ptr<IHeatmapCalculator> createCalculator(ExecutionMode mode);

} // namespace heatmap
