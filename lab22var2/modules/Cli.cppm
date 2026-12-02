export module copier.cli;

import std;
export import copier.domain;

export namespace copier {

struct AppConfig {
    bool runTests = false;
    bool useReference = false;
    bool showHelp = false;

    ExecutionMode mode = ExecutionMode::Async;
    std::filesystem::path sourceDir;
    std::filesystem::path destDir;
    std::size_t blockSize = 65536;
    std::size_t maxConcurrentFiles = 4;
    std::filesystem::path reportOutputPath;
};

[[nodiscard]] AppConfig parseConfigFile(const std::filesystem::path& path);
[[nodiscard]] AppConfig parseCliArgs(std::span<const std::string_view> args);
[[nodiscard]] std::string cliUsageText();

// Подготавливает воспроизводимое эталонное дерево файлов для защиты.
void prepareReferenceDataset(const std::filesystem::path& sourceRoot);
[[nodiscard]] AppConfig makeReferenceConfig(const std::filesystem::path& workspaceRoot);

} // namespace copier
