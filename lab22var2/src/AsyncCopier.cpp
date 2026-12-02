module;

#include <boost/asio.hpp>
#include <boost/asio/as_tuple.hpp>
#include <boost/asio/stream_file.hpp>

module copier.engine;

import std;

namespace copier {

namespace {

namespace asio = boost::asio;

// RAII-счётчик активных конкурентных файлов в event loop.
class ActiveFileGuard {
public:
    ActiveFileGuard(std::size_t& active, std::size_t& peak) noexcept : active_(active) {
        ++active_;
        peak = std::max(peak, active_);
    }

    ActiveFileGuard(const ActiveFileGuard&) = delete;
    ActiveFileGuard& operator=(const ActiveFileGuard&) = delete;
    ~ActiveFileGuard() noexcept { --active_; }

private:
    std::size_t& active_;
};

// Асинхронная корутина блочного копирования файла через Boost.Asio stream_file (Linux io_uring).
asio::awaitable<FileCopyResult> copySingleFileAsync(
    const CopyTask& task,
    std::size_t blockSize,
    std::size_t launchOrder,
    std::size_t& currentActive,
    std::size_t& peakActive
) {
    const ActiveFileGuard guard(currentActive, peakActive);
    const auto fileStart = std::chrono::steady_clock::now();

    FileCopyResult res{
        .relativePath = task.relativePath,
        .sourcePath = task.sourcePath,
        .destPath = task.destPath,
        .launchOrder = launchOrder
    };

    auto elapsedNow = [&] {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - fileStart).count();
    };

    const auto executor = co_await asio::this_coro::executor;
    asio::stream_file srcFile(executor);
    asio::stream_file dstFile(executor);

    boost::system::error_code openEc;
    srcFile.open(task.sourcePath.string(), asio::file_base::read_only, openEc);
    if (openEc) {
        res.errorMessage = "Не удалось открыть исходный файл: " + openEc.message();
        res.elapsedMs = elapsedNow();
        co_return res;
    }

    dstFile.open(
        task.destPath.string(),
        asio::file_base::write_only | asio::file_base::create | asio::file_base::truncate,
        openEc
    );
    if (openEc) {
        res.errorMessage = "Не удалось открыть целевой файл: " + openEc.message();
        boost::system::error_code closeEc;
        srcFile.close(closeEc);
        res.elapsedMs = elapsedNow();
        co_return res;
    }

    std::vector<char> buffer(blockSize);
    bool copyOk = false;

    for (;;) {
        const auto [readEc, bytesRead] = co_await srcFile.async_read_some(
            asio::buffer(buffer),
            asio::as_tuple(asio::use_awaitable)
        );

        if (bytesRead > 0) {
            const auto [writeEc, bytesWritten] = co_await asio::async_write(
                dstFile,
                asio::buffer(buffer.data(), bytesRead),
                asio::as_tuple(asio::use_awaitable)
            );
            if (writeEc) {
                res.errorMessage = "Ошибка асинхронной записи: " + writeEc.message();
                break;
            }
            res.bytesCopied += bytesWritten;
        }

        if (readEc == asio::error::eof) {
            copyOk = true;
            break;
        }
        if (readEc) {
            res.errorMessage = "Ошибка асинхронного чтения: " + readEc.message();
            break;
        }
    }

    boost::system::error_code srcCloseEc;
    srcFile.close(srcCloseEc);
    boost::system::error_code dstCloseEc;
    dstFile.close(dstCloseEc);

    if (copyOk && dstCloseEc) {
        copyOk = false;
        res.errorMessage = "Ошибка закрытия целевого файла: " + dstCloseEc.message();
    }
    if (copyOk) {
        res.status = CopyStatus::Success;
    }

    res.elapsedMs = elapsedNow();
    co_return res;
}

} // namespace

ExecutionMode AsyncDirectoryCopier::mode() const noexcept { return ExecutionMode::Async; }
std::string AsyncDirectoryCopier::name() const {
    return "Асинхронный режим (Boost.Asio + корутины C++23 + Linux io_uring)";
}

CopyBatchResult AsyncDirectoryCopier::copyAll(
    std::span<const CopyTask> tasks,
    std::size_t blockSize,
    std::size_t maxConcurrentFiles
) const {
    if (blockSize == 0) {
        throw std::invalid_argument("Размер блока чтения/записи должен быть положительным");
    }
    if (maxConcurrentFiles == 0) {
        throw std::invalid_argument("Максимальное число одновременно копируемых файлов должно быть >= 1");
    }

    CopyBatchResult batch;
    batch.completedResults.reserve(tasks.size());
    if (tasks.empty()) {
        return batch;
    }

    const auto batchStart = std::chrono::steady_clock::now();
    asio::io_context io(1);

    std::size_t nextTaskIdx = 0;
    std::size_t launchCounter = 0;
    std::size_t completionCounter = 0;
    std::size_t currentActive = 0;
    std::size_t peakActive = 0;
    std::exception_ptr fatalError;

    // Пул из min(maxConcurrentFiles, tasks.size()) конкурентных корутин ограничивает параллельность.
    const std::size_t workerCount = std::min(maxConcurrentFiles, tasks.size());
    auto workerCoroutine = [&]() -> asio::awaitable<void> {
        while (nextTaskIdx < tasks.size()) {
            const std::size_t idx = nextTaskIdx++;
            const std::size_t launchOrder = ++launchCounter;
            FileCopyResult result = co_await copySingleFileAsync(
                tasks[idx], blockSize, launchOrder, currentActive, peakActive
            );
            result.completionOrder = ++completionCounter;
            batch.completedResults.push_back(std::move(result));
        }
        co_return;
    };

    for (std::size_t w = 0; w < workerCount; ++w) {
        asio::co_spawn(io, workerCoroutine, [&fatalError](std::exception_ptr ep) {
            if (ep && !fatalError) {
                fatalError = ep;
            }
        });
    }

    io.run();

    const auto batchEnd = std::chrono::steady_clock::now();
    batch.peakConcurrentFiles = peakActive;
    batch.elapsedMs = std::chrono::duration<double, std::milli>(batchEnd - batchStart).count();

    if (fatalError) {
        std::rethrow_exception(fatalError);
    }
    return batch;
}

} // namespace copier
