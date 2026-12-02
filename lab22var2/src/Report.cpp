module copier.report;

import std;
import copier.logging;

namespace copier {

void TextReportWriter::write(
    const CopyReport& report,
    const std::filesystem::path& outputPath
) const {
    if (outputPath.empty()) {
        throw std::invalid_argument("Путь к файлу отчёта не может быть пустым");
    }
    if (const std::filesystem::path parent = outputPath.parent_path(); !parent.empty()) {
        std::filesystem::create_directories(parent);
    }

    std::ofstream out(outputPath, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        throw std::runtime_error("Не удалось открыть файл отчёта для записи: " + outputPath.string());
    }

    out << "============================================================\n"
        << "Отчёт о копировании каталога\n"
        << "============================================================\n"
        << "Режим работы:                " << toString(report.mode) << '\n'
        << "Исходный каталог:            " << report.sourceDir.string() << '\n'
        << "Целевой каталог:             " << report.destDir.string() << '\n'
        << "Размер блока:                " << report.blockSize << " Б\n"
        << "Лимит / пик параллельных:    " << report.maxConcurrentFiles << " / " << report.peakConcurrentFiles << '\n'
        << "Время начала:                " << formatTimestamp(report.startWall) << '\n'
        << "Время окончания:             " << formatTimestamp(report.endWall) << '\n'
        << std::format(
               "Длительность (мс):           копирование = {:.3f} | верификация = {:.3f} | всего = {:.3f}\n",
               report.copyElapsedMs, report.verifyElapsedMs, report.totalElapsedMs
           )
        << std::format(
               "Итог:                        каталогов = {}, успешно = {}, ошибок = {}, symlink = {}, верифицировано = {}/{}, байт = {}\n",
               report.directoriesCreated, report.totalFilesSucceeded, report.totalFilesFailed,
               report.totalSymlinksSkipped, report.totalFilesVerified, report.totalFilesSucceeded,
               report.totalBytesCopied
           )
        << "------------------------------------------------------------\n"
        << "Журнал операций копирования (в порядке завершения):\n";

    for (const FileCopyResult& item : report.completedResults) {
        out << std::format(
            "  [завершён #{:>3} | запущен #{:>3}] {:<7} | {:>10} Б | сверка: {:<3} | {:>7.3f} мс | {}",
            item.completionOrder, item.launchOrder, toString(item.status),
            item.bytesCopied, item.verified ? "ДА" : "НЕТ", item.elapsedMs, item.relativePath.string()
        );
        if (!item.errorMessage.empty()) {
            out << " | ошибка: " << item.errorMessage;
        }
        out << '\n';
    }

    if (!report.auxiliaryEntries.empty()) {
        out << "------------------------------------------------------------\n"
            << "Пропущенные символические ссылки и ошибки обхода/каталогов:\n";
        for (const FileCopyResult& item : report.auxiliaryEntries) {
            out << std::format(
                "  [{:<15}] {} | {}\n",
                toString(item.status), item.relativePath.string(), item.errorMessage
            );
        }
    }

    out << "============================================================\n";
    if (!out) {
        throw std::runtime_error("Ошибка записи в файл отчёта: " + outputPath.string());
    }
}

} // namespace copier
