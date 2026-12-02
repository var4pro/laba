module heatmap.engine;

import std;

namespace heatmap {

namespace {

struct alignas(64) AlignedMutex {
    std::mutex mtx;
};

void accumulateExpectedSum(std::uint64_t& sum, bool& overflowed, std::uint64_t delta) noexcept {
    if (overflowed) {
        return;
    }
    if (delta > std::numeric_limits<std::uint64_t>::max() - sum) {
        overflowed = true;
    } else {
        sum += delta;
    }
}

void applySourceToMap(
    std::span<std::uint64_t> cells,
    std::size_t width,
    std::size_t height,
    const HeatSource& source,
    AlignedMutex* rowMutexes,
    ThreadExecutionStats& stats
) {
    ++stats.sourcesProcessed;
    if (source.intensity == 0) {
        return;
    }

    const auto yRange = clampAxisRange(source.sy, source.radius, height);
    if (!yRange.has_value()) {
        return;
    }

    const auto [minY, maxY] = *yRange;
    for (std::size_t y = minY; y <= maxY; ++y) {
        const std::uint64_t dy = absDiffI64(static_cast<std::int64_t>(y), source.sy);
        const auto xRange = clampAxisRange(source.sx, source.radius - dy, width);
        if (!xRange.has_value()) {
            continue;
        }

        const auto [minX, maxX] = *xRange;
        const std::size_t rowOffset = y * width;

        auto updateRow = [&] {
            for (std::size_t x = minX; x <= maxX; ++x) {
                const std::uint64_t dx = absDiffI64(static_cast<std::int64_t>(x), source.sx);
                const std::uint64_t contrib = computeSourceContribution(source, dx + dy);
                if (contrib == 0) {
                    continue;
                }
                cells[rowOffset + x] = checkedAddU64(cells[rowOffset + x], contrib);
                accumulateExpectedSum(stats.expectedContributionSum, stats.expectedSumOverflowed, contrib);
                ++stats.cellUpdates;
            }
        };

        if (rowMutexes != nullptr) {
            const std::lock_guard<std::mutex> lock(rowMutexes[y].mtx);
            updateRow();
        } else {
            updateRow();
        }
    }
}

void finalizeExpectedTotals(ExecutionReport& report) noexcept {
    report.expectedTotalSum = 0;
    report.expectedTotalOverflowed = false;
    for (const ThreadExecutionStats& ts : report.threadStats) {
        if (ts.expectedSumOverflowed) {
            report.expectedTotalOverflowed = true;
            break;
        }
        accumulateExpectedSum(report.expectedTotalSum, report.expectedTotalOverflowed, ts.expectedContributionSum);
    }
}

ExecutionReport runParallelImpl(
    Heatmap& map,
    std::span<const HeatSource> sources,
    std::size_t threadCount,
    ExecutionMode mode,
    bool useSynchronization
) {
    if (threadCount == 0) {
        throw std::invalid_argument("Количество вычислительных потоков должно быть не менее 1");
    }

    map.clear();
    const std::size_t activeThreads = sources.empty() ? 1uz : std::min(threadCount, sources.size());

    ExecutionReport report;
    report.mode = mode;
    report.threadsUsed = activeThreads;
    report.threadStats.resize(activeThreads);
    for (std::size_t tid = 0; tid < activeThreads; ++tid) {
        report.threadStats[tid].threadIndex = tid;
    }

    std::unique_ptr<AlignedMutex[]> rowMutexes =
        useSynchronization ? std::make_unique<AlignedMutex[]>(map.height()) : nullptr;

    std::vector<std::exception_ptr> workerExceptions(activeThreads);
    std::span<std::uint64_t> cells = map.data();
    const std::size_t width = map.width();
    const std::size_t height = map.height();

    report.startWall = std::chrono::system_clock::now();
    const auto startMono = std::chrono::steady_clock::now();

    {
        std::vector<std::thread> workers;
        workers.reserve(activeThreads);
        for (std::size_t tid = 0; tid < activeThreads; ++tid) {
            workers.emplace_back([&, tid] {
                const auto threadStart = std::chrono::steady_clock::now();
                try {
                    ThreadExecutionStats& localStats = report.threadStats[tid];
                    for (std::size_t idx = tid; idx < sources.size(); idx += activeThreads) {
                        applySourceToMap(cells, width, height, sources[idx], rowMutexes.get(), localStats);
                    }
                } catch (...) {
                    workerExceptions[tid] = std::current_exception();
                }
                const auto threadEnd = std::chrono::steady_clock::now();
                report.threadStats[tid].elapsedMs =
                    std::chrono::duration<double, std::milli>(threadEnd - threadStart).count();
            });
        }
        for (std::thread& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

    const auto endMono = std::chrono::steady_clock::now();
    report.endWall = std::chrono::system_clock::now();
    report.computeElapsedMs = std::chrono::duration<double, std::milli>(endMono - startMono).count();

    for (const std::exception_ptr& ex : workerExceptions) {
        if (ex) {
            std::rethrow_exception(ex);
        }
    }

    finalizeExpectedTotals(report);
    return report;
}

} // namespace

std::string toString(ExecutionMode mode) {
    switch (mode) {
        case ExecutionMode::SingleThread:      return "single";
        case ExecutionMode::MultiThreadUnsync: return "unsync";
        case ExecutionMode::MultiThreadSync:   return "sync";
        default: throw std::invalid_argument("Неизвестный режим выполнения");
    }
}

ExecutionMode parseExecutionMode(std::string_view text) {
    if (text == "single" || text == "1") return ExecutionMode::SingleThread;
    if (text == "unsync" || text == "2") return ExecutionMode::MultiThreadUnsync;
    if (text == "sync" || text == "3")   return ExecutionMode::MultiThreadSync;
    throw std::invalid_argument(
        "Некорректный режим работы '" + std::string(text) + "' (ожидается single/1, unsync/2 или sync/3)"
    );
}

ExecutionMode SingleThreadCalculator::mode() const noexcept { return ExecutionMode::SingleThread; }
std::string SingleThreadCalculator::name() const { return "Однопоточный режим (без многопоточности)"; }

ExecutionReport SingleThreadCalculator::compute(
    Heatmap& map,
    std::span<const HeatSource> sources,
    std::size_t /*threadCount*/
) const {
    map.clear();

    ExecutionReport report;
    report.mode = ExecutionMode::SingleThread;
    report.threadsUsed = 1;
    report.threadStats.resize(1);

    std::span<std::uint64_t> cells = map.data();
    const std::size_t width = map.width();
    const std::size_t height = map.height();

    report.startWall = std::chrono::system_clock::now();
    const auto startMono = std::chrono::steady_clock::now();

    for (const HeatSource& source : sources) {
        applySourceToMap(cells, width, height, source, nullptr, report.threadStats[0]);
    }

    const auto endMono = std::chrono::steady_clock::now();
    report.endWall = std::chrono::system_clock::now();
    report.computeElapsedMs = std::chrono::duration<double, std::milli>(endMono - startMono).count();
    report.threadStats[0].elapsedMs = report.computeElapsedMs;

    finalizeExpectedTotals(report);
    return report;
}

ExecutionMode UnsynchronizedParallelCalculator::mode() const noexcept { return ExecutionMode::MultiThreadUnsync; }
std::string UnsynchronizedParallelCalculator::name() const { return "Многопоточный режим без синхронизации"; }

ExecutionReport UnsynchronizedParallelCalculator::compute(
    Heatmap& map,
    std::span<const HeatSource> sources,
    std::size_t threadCount
) const {
    return runParallelImpl(map, sources, threadCount, ExecutionMode::MultiThreadUnsync, false);
}

ExecutionMode SynchronizedParallelCalculator::mode() const noexcept { return ExecutionMode::MultiThreadSync; }
std::string SynchronizedParallelCalculator::name() const {
    return "Многопоточный режим с синхронизацией (построчные std::mutex + std::lock_guard)";
}

ExecutionReport SynchronizedParallelCalculator::compute(
    Heatmap& map,
    std::span<const HeatSource> sources,
    std::size_t threadCount
) const {
    return runParallelImpl(map, sources, threadCount, ExecutionMode::MultiThreadSync, true);
}

std::unique_ptr<IHeatmapCalculator> createCalculator(ExecutionMode mode) {
    switch (mode) {
        case ExecutionMode::SingleThread:      return std::make_unique<SingleThreadCalculator>();
        case ExecutionMode::MultiThreadUnsync: return std::make_unique<UnsynchronizedParallelCalculator>();
        case ExecutionMode::MultiThreadSync:   return std::make_unique<SynchronizedParallelCalculator>();
        default: throw std::invalid_argument("Неподдерживаемый режим вычисления");
    }
}

} // namespace heatmap
