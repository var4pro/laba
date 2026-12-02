export module heatmap.app;

import std;
export import heatmap.cli;
export import heatmap.logging;

export namespace heatmap {

// Сводка полного запуска приложения.
struct RunSummary {
    Heatmap map;
    ExecutionReport report;
    IntensityStats stats;
    std::uint64_t checksum = 0;
    std::chrono::system_clock::time_point programStartWall{};
    std::chrono::system_clock::time_point programEndWall{};
    double totalProgramElapsedMs = 0.0;
};

// Оркестратор приложения (DIP: зависит только от IHeatmapCalculator, IHeatmapWriter, ILogger).
class HeatmapRunner {
public:
    HeatmapRunner(
        const IHeatmapCalculator& calculator,
        const IHeatmapWriter& matrixWriter,
        const IHeatmapWriter& ppmWriter,
        ILogger& logger
    ) noexcept;

    [[nodiscard]] RunSummary run(const AppConfig& config) const;

private:
    const IHeatmapCalculator* calculator_;
    const IHeatmapWriter* matrixWriter_;
    const IHeatmapWriter* ppmWriter_;
    ILogger* logger_;
};

} // namespace heatmap
