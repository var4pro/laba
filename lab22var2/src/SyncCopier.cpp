module copier.engine;

import std;

namespace copier {

ExecutionMode SyncDirectoryCopier::mode() const noexcept { return ExecutionMode::Sync; }
std::string SyncDirectoryCopier::name() const {
    return "Синхронный режим (последовательное блочное копирование)";
}

CopyBatchResult SyncDirectoryCopier::copyAll(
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
    batch.peakConcurrentFiles = tasks.empty() ? 0uz : 1uz;

    std::vector<char> buffer(blockSize);
    const auto batchStart = std::chrono::steady_clock::now();

    for (std::size_t i = 0; i < tasks.size(); ++i) {
        const CopyTask& task = tasks[i];
        const auto fileStart = std::chrono::steady_clock::now();

        FileCopyResult res{
            .relativePath = task.relativePath,
            .sourcePath = task.sourcePath,
            .destPath = task.destPath,
            .launchOrder = i + 1,
            .completionOrder = i + 1
        };

        std::ifstream in(task.sourcePath, std::ios::in | std::ios::binary);
        if (!in.is_open()) {
            res.errorMessage = "Не удалось открыть исходный файл для чтения";
        } else {
            std::ofstream out(task.destPath, std::ios::out | std::ios::binary | std::ios::trunc);
            if (!out.is_open()) {
                res.errorMessage = "Не удалось открыть целевой файл для записи";
            } else {
                bool ok = true;
                while (in) {
                    in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
                    const std::streamsize bytesRead = in.gcount();
                    if (bytesRead > 0) {
                        out.write(buffer.data(), bytesRead);
                        if (!out) {
                            res.errorMessage = "Ошибка записи блока в целевой файл";
                            ok = false;
                            break;
                        }
                        res.bytesCopied += static_cast<std::uint64_t>(bytesRead);
                    }
                    if (in.bad()) {
                        res.errorMessage = "Ошибка чтения блока из исходного файла";
                        ok = false;
                        break;
                    }
                }
                if (ok) {
                    out.flush();
                    if (!out) {
                        res.errorMessage = "Ошибка сброса буфера целевого файла";
                    } else {
                        res.status = CopyStatus::Success;
                    }
                }
            }
        }

        const auto fileEnd = std::chrono::steady_clock::now();
        res.elapsedMs = std::chrono::duration<double, std::milli>(fileEnd - fileStart).count();
        batch.completedResults.push_back(std::move(res));
    }

    const auto batchEnd = std::chrono::steady_clock::now();
    batch.elapsedMs = std::chrono::duration<double, std::milli>(batchEnd - batchStart).count();
    return batch;
}

std::unique_ptr<IDirectoryCopier> createCopier(ExecutionMode mode) {
    switch (mode) {
        case ExecutionMode::Sync:  return std::make_unique<SyncDirectoryCopier>();
        case ExecutionMode::Async: return std::make_unique<AsyncDirectoryCopier>();
        default: throw std::invalid_argument("Неподдерживаемый режим копирования");
    }
}

} // namespace copier
