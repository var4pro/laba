export module heatmap.cli;

import std;
export import heatmap.domain;
export import heatmap.engine;
export import heatmap.io;

export namespace heatmap {

// Конфигурация запуска консольного приложения.
struct AppConfig {
    bool runTests = false;
    bool showHelp = false;

    ExecutionMode mode = ExecutionMode::SingleThread;
    std::size_t threadCount = 4;
    std::size_t width = 0;
    std::size_t height = 0;
    std::vector<HeatSource> sources;

    std::filesystem::path matrixOutputPath;
    std::filesystem::path ppmOutputPath;
};

[[nodiscard]] AppConfig parseConfigFile(const std::filesystem::path& path);
[[nodiscard]] AppConfig parseCliArgs(std::span<const std::string_view> args);
[[nodiscard]] std::string cliUsageText();

// Эталонная задача (5x5, 3 пересекающихся источника, проверено аналитически).
[[nodiscard]] AppConfig makeReferenceConfig(
    const std::filesystem::path& matrixOut = "reference_matrix.txt",
    const std::filesystem::path& ppmOut = "reference_heatmap.ppm"
);

} // namespace heatmap
