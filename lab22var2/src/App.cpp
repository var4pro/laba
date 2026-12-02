module copier.app;

import std;

namespace copier {

CopierRunner::CopierRunner(
    const IDirectoryScanner& scanner,
    const IDirectoryCopier& copier,
    const IFileVerifier& verifier,
    const IReportWriter& reportWriter,
    ILogger& logger
) noexcept
    : scanner_(&scanner),
      copier_(&copier),
      verifier_(&verifier),
      reportWriter_(&reportWriter),
      logger_(&logger) {}

CopyReport CopierRunner::run(const AppConfig& config) const {
    const auto programStartWall = std::chrono::system_clock::now();
    const auto programStartMono = std::chrono::steady_clock::now();

    CopyReport report;
    report.mode = copier_->mode();
    report.sourceDir = config.sourceDir;
    report.destDir = config.destDir;
    report.blockSize = config.blockSize;
    report.maxConcurrentFiles = config.maxConcurrentFiles;
    report.startWall = programStartWall;

    // 1. Сканирование исходного каталога (включая проверку запрета самокопирования).
    DirectoryScanResult scanResult = scanner_->scan(config.sourceDir, config.destDir);
    report.auxiliaryEntries = std::move(scanResult.nonCopyEntries);

    // 2. Воспроизведение структуры вложенных каталогов в целевом расположении.
    std::error_code rootEc;
    std::filesystem::create_directories(config.destDir, rootEc);
    if (rootEc) {
        throw std::runtime_error(
            "Не удалось создать целевой каталог '" + config.destDir.string() + "': " + rootEc.message()
        );
    }

    for (const std::filesystem::path& relDir : scanResult.relativeDirectories) {
        const std::filesystem::path targetDir = config.destDir / relDir;
        std::error_code dirEc;
        std::filesystem::create_directories(targetDir, dirEc);
        if (dirEc) {
            report.auxiliaryEntries.push_back(FileCopyResult{
                .relativePath = relDir,
                .sourcePath = config.sourceDir / relDir,
                .destPath = targetDir,
                .status = CopyStatus::Failed,
                .errorMessage = "Ошибка создания подкаталога: " + dirEc.message()
            });
        } else {
            ++report.directoriesCreated;
        }
    }

    // 3. Копирование файлов выбранной стратегией (без логирования внутри I/O).
    CopyBatchResult batch = copier_->copyAll(scanResult.tasks, config.blockSize, config.maxConcurrentFiles);
    report.completedResults = std::move(batch.completedResults);
    report.peakConcurrentFiles = batch.peakConcurrentFiles;
    report.copyElapsedMs = batch.elapsedMs;

    // 4. Побайтовая верификация успешно скопированных файлов.
    const auto verifyStart = std::chrono::steady_clock::now();
    for (FileCopyResult& item : report.completedResults) {
        if (item.status == CopyStatus::Success) {
            const VerificationResult vr = verifier_->verify(item.sourcePath, item.destPath, config.blockSize);
            item.verified = vr.matches;
            if (vr.matches) {
                ++report.totalFilesVerified;
            } else {
                ++report.totalVerificationFailed;
                item.errorMessage = vr.errorMessage;
            }
            ++report.totalFilesSucceeded;
            report.totalBytesCopied += item.bytesCopied;
        } else if (item.status == CopyStatus::Failed) {
            ++report.totalFilesFailed;
        }
    }

    for (const FileCopyResult& aux : report.auxiliaryEntries) {
        if (aux.status == CopyStatus::SkippedSymlink) {
            ++report.totalSymlinksSkipped;
        } else if (aux.status == CopyStatus::Failed) {
            ++report.totalFilesFailed;
        }
    }

    const auto verifyEnd = std::chrono::steady_clock::now();
    report.verifyElapsedMs = std::chrono::duration<double, std::milli>(verifyEnd - verifyStart).count();

    const auto programEndMono = std::chrono::steady_clock::now();
    report.endWall = std::chrono::system_clock::now();
    report.totalElapsedMs = std::chrono::duration<double, std::milli>(programEndMono - programStartMono).count();

    // 5. Запись отчёта и итоговое логирование (строго в порядке завершения операций).
    if (!config.reportOutputPath.empty()) {
        reportWriter_->write(report, config.reportOutputPath);
    }

    logger_->log("============================================================");
    logger_->log("Начало работы программы: " + formatTimestamp(report.startWall));
    logger_->log("Окончание работы программы: " + formatTimestamp(report.endWall));
    logger_->log(std::format(
        "Длительность: копирование = {:.3f} мс | верификация = {:.3f} мс | всего = {:.3f} мс",
        report.copyElapsedMs, report.verifyElapsedMs, report.totalElapsedMs
    ));
    logger_->log("Режим: " + copier_->name());
    logger_->log(std::format(
        "Каталоги: {} -> {} | блок = {} Б | лимит/пик = {}/{}",
        config.sourceDir.string(), config.destDir.string(),
        config.blockSize, config.maxConcurrentFiles, report.peakConcurrentFiles
    ));
    logger_->log(std::format(
        "Итог: успешно = {}, ошибок = {}, symlink = {}, верифицировано = {}/{}, байт = {}",
        report.totalFilesSucceeded, report.totalFilesFailed, report.totalSymlinksSkipped,
        report.totalFilesVerified, report.totalFilesSucceeded, report.totalBytesCopied
    ));

    logger_->log("Результаты операций копирования (в порядке завершения):");
    for (const FileCopyResult& item : report.completedResults) {
        std::string line = std::format(
            "  [завершён #{:>3} | запущен #{:>3}] {:<7} | {:>10} Б | сверка: {:<3} | {:>7.3f} мс | {}",
            item.completionOrder, item.launchOrder, toString(item.status),
            item.bytesCopied, item.verified ? "ДА" : "НЕТ", item.elapsedMs, item.relativePath.string()
        );
        if (!item.errorMessage.empty()) {
            line += " | " + item.errorMessage;
        }
        logger_->log(line);
    }
    for (const FileCopyResult& aux : report.auxiliaryEntries) {
        logger_->log(std::format(
            "  [{:<15}] {} | {}", toString(aux.status), aux.relativePath.string(), aux.errorMessage
        ));
    }

    if (!config.reportOutputPath.empty()) {
        logger_->log("Файл отчёта сохранён: " + config.reportOutputPath.string());
    }
    logger_->log("============================================================");

    return report;
}

} // namespace copier
