export module copier.domain;

import std;

export namespace copier {

enum class ExecutionMode : std::uint8_t {
    Sync = 1,
    Async = 2
};

[[nodiscard]] std::string toString(ExecutionMode mode);
[[nodiscard]] ExecutionMode parseExecutionMode(std::string_view text);

enum class CopyStatus : std::uint8_t {
    Success = 0,
    Failed = 1,
    SkippedSymlink = 2
};

[[nodiscard]] std::string toString(CopyStatus status);

// Задание на копирование одного обычного файла.
struct CopyTask {
    std::filesystem::path sourcePath;
    std::filesystem::path destPath;
    std::filesystem::path relativePath;
};

// Результат обработки одного файла (порядок запуска и завершения фиксируются отдельно).
struct FileCopyResult {
    std::filesystem::path relativePath;
    std::filesystem::path sourcePath;
    std::filesystem::path destPath;
    std::size_t launchOrder = 0;
    std::size_t completionOrder = 0;
    std::uint64_t bytesCopied = 0;
    CopyStatus status = CopyStatus::Failed;
    bool verified = false;
    double elapsedMs = 0.0;
    std::string errorMessage{};
};

struct DirectoryScanResult {
    std::vector<std::filesystem::path> relativeDirectories;
    std::vector<CopyTask> tasks;
    std::vector<FileCopyResult> nonCopyEntries;
};

struct CopyReport {
    ExecutionMode mode = ExecutionMode::Sync;
    std::filesystem::path sourceDir;
    std::filesystem::path destDir;
    std::size_t blockSize = 0;
    std::size_t maxConcurrentFiles = 1;
    std::size_t peakConcurrentFiles = 0;

    std::size_t directoriesCreated = 0;
    std::size_t totalFilesSucceeded = 0;
    std::size_t totalFilesFailed = 0;
    std::size_t totalSymlinksSkipped = 0;
    std::size_t totalFilesVerified = 0;
    std::size_t totalVerificationFailed = 0;
    std::uint64_t totalBytesCopied = 0;

    std::chrono::system_clock::time_point startWall{};
    std::chrono::system_clock::time_point endWall{};
    double copyElapsedMs = 0.0;
    double verifyElapsedMs = 0.0;
    double totalElapsedMs = 0.0;

    // Результаты копирования строго в порядке завершения операций.
    std::vector<FileCopyResult> completedResults;
    // Пропущенные символические ссылки и ошибки обхода/создания каталогов.
    std::vector<FileCopyResult> auxiliaryEntries;
};

// Запрет копирования каталога внутрь самого себя (бросает std::invalid_argument).
void validateNotCopyIntoSelf(
    const std::filesystem::path& sourceDir,
    const std::filesystem::path& destDir
);

// Покомпонентная проверка: совпадает ли candidate с base или лежит внутри него.
[[nodiscard]] bool isSameOrSubpath(
    const std::filesystem::path& base,
    const std::filesystem::path& candidate
);

} // namespace copier
