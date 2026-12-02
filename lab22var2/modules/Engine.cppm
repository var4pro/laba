export module copier.engine;

import std;
export import copier.domain;

export namespace copier {

// Результат фазы копирования списка заданий (без верификации и записи отчёта).
struct CopyBatchResult {
    std::vector<FileCopyResult> completedResults;
    std::size_t peakConcurrentFiles = 0;
    double elapsedMs = 0.0;
};

// Абстрактный контракт стратегии копирования файлов (Strategy / OCP / DIP).
class IDirectoryCopier {
public:
    virtual ~IDirectoryCopier() = default;

    [[nodiscard]] virtual ExecutionMode mode() const noexcept = 0;
    [[nodiscard]] virtual std::string name() const = 0;

    [[nodiscard]] virtual CopyBatchResult copyAll(
        std::span<const CopyTask> tasks,
        std::size_t blockSize,
        std::size_t maxConcurrentFiles
    ) const = 0;

protected:
    IDirectoryCopier() = default;
    IDirectoryCopier(const IDirectoryCopier&) = default;
    IDirectoryCopier(IDirectoryCopier&&) noexcept = default;
    IDirectoryCopier& operator=(const IDirectoryCopier&) = delete;
    IDirectoryCopier& operator=(IDirectoryCopier&&) = delete;
};

// Режим 1: синхронное последовательное блочное копирование файлов.
class SyncDirectoryCopier final : public IDirectoryCopier {
public:
    [[nodiscard]] ExecutionMode mode() const noexcept override;
    [[nodiscard]] std::string name() const override;

    [[nodiscard]] CopyBatchResult copyAll(
        std::span<const CopyTask> tasks,
        std::size_t blockSize,
        std::size_t maxConcurrentFiles
    ) const override;
};

// Режим 2: асинхронное конкурентное блочное копирование на базе Boost.Asio,
// корутин C++23 (co_await / awaitable) и платформенного файлового I/O (Linux io_uring).
class AsyncDirectoryCopier final : public IDirectoryCopier {
public:
    [[nodiscard]] ExecutionMode mode() const noexcept override;
    [[nodiscard]] std::string name() const override;

    [[nodiscard]] CopyBatchResult copyAll(
        std::span<const CopyTask> tasks,
        std::size_t blockSize,
        std::size_t maxConcurrentFiles
    ) const override;
};

[[nodiscard]] std::unique_ptr<IDirectoryCopier> createCopier(ExecutionMode mode);

} // namespace copier
