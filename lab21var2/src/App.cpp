module heatmap.app;

import std;

namespace heatmap {

HeatmapRunner::HeatmapRunner(
    const IHeatmapCalculator& calculator,
    const IHeatmapWriter& matrixWriter,
    const IHeatmapWriter& ppmWriter,
    ILogger& logger
) noexcept
    : calculator_(&calculator),
      matrixWriter_(&matrixWriter),
      ppmWriter_(&ppmWriter),
      logger_(&logger) {}

RunSummary HeatmapRunner::run(const AppConfig& config) const {
    const auto programStartWall = std::chrono::system_clock::now();
    const auto programStartMono = std::chrono::steady_clock::now();

    Heatmap map(config.width, config.height);

    // Внутри compute() логирование и I/O отсутствуют, чтобы не искажать замер времени.
    ExecutionReport report = calculator_->compute(map, config.sources, config.threadCount);

    if (!config.matrixOutputPath.empty()) {
        matrixWriter_->write(map, config.matrixOutputPath);
    }
    if (!config.ppmOutputPath.empty()) {
        ppmWriter_->write(map, config.ppmOutputPath);
    }

    const IntensityStats mapStats = map.stats();
    const std::uint64_t mapChecksum = map.checksum();
    const auto programEndMono = std::chrono::steady_clock::now();
    const auto programEndWall = std::chrono::system_clock::now();
    const double totalElapsedMs =
        std::chrono::duration<double, std::milli>(programEndMono - programStartMono).count();

    logger_->log("============================================================");
    logger_->log("Начало работы программы: " + formatTimestamp(programStartWall));
    logger_->log("Окончание работы программы: " + formatTimestamp(programEndWall));
    logger_->log(std::format(
        "Длительность расчёта: {:.3f} мс | Общее время работы (с I/O): {:.3f} мс",
        report.computeElapsedMs, totalElapsedMs
    ));
    logger_->log("Режим: " + calculator_->name());
    logger_->log(std::format(
        "Карта: {} x {}, источников: {}, потоков: {} | min = {} | max = {} | checksum = 0x{:016x}",
        config.width, config.height, config.sources.size(), report.threadsUsed,
        mapStats.min, mapStats.max, mapChecksum
    ));

    if (!report.expectedTotalOverflowed && !mapStats.sumOverflowed) {
        const std::uint64_t lost =
            report.expectedTotalSum >= mapStats.sum ? (report.expectedTotalSum - mapStats.sum) : 0ULL;
        const std::uint64_t surplus =
            mapStats.sum > report.expectedTotalSum ? (mapStats.sum - report.expectedTotalSum) : 0ULL;
        logger_->log(std::format(
            "Сумма вкладов: ожидаемая = {}, фактическая = {}, потеряно = {}, искажение(+) = {}",
            report.expectedTotalSum, mapStats.sum, lost, surplus
        ));
    } else {
        logger_->log("Сумма всех клеток превышает uint64_t (для сверки используйте checksum)");
    }

    logger_->log("Промежуточная статистика по потокам:");
    for (const ThreadExecutionStats& ts : report.threadStats) {
        logger_->log(std::format(
            "  Поток #{}: источников = {}, обновлений = {}, сумма вкладов = {}, время = {:.3f} мс",
            ts.threadIndex, ts.sourcesProcessed, ts.cellUpdates, ts.expectedContributionSum, ts.elapsedMs
        ));
    }

    if (!config.matrixOutputPath.empty()) {
        logger_->log("Числовая матрица сохранена: " + config.matrixOutputPath.string());
    }
    if (!config.ppmOutputPath.empty()) {
        logger_->log("Изображение PPM сохранено: " + config.ppmOutputPath.string());
    }
    logger_->log("============================================================");

    return RunSummary{
        .map = std::move(map),
        .report = std::move(report),
        .stats = mapStats,
        .checksum = mapChecksum,
        .programStartWall = programStartWall,
        .programEndWall = programEndWall,
        .totalProgramElapsedMs = totalElapsedMs
    };
}

} // namespace heatmap
