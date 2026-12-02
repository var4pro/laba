module copier.scanner;

import std;

namespace copier {

namespace {

FileCopyResult makeAuxEntry(
    std::filesystem::path rel,
    std::filesystem::path src,
    std::filesystem::path dst,
    CopyStatus status,
    std::string error
) {
    return FileCopyResult{
        .relativePath = std::move(rel),
        .sourcePath = std::move(src),
        .destPath = std::move(dst),
        .status = status,
        .errorMessage = std::move(error)
    };
}

void scanRecursive(
    const std::filesystem::path& rootSource,
    const std::filesystem::path& rootDest,
    const std::filesystem::path& currentDir,
    DirectoryScanResult& out
) {
    std::error_code ec;
    std::filesystem::directory_iterator it(currentDir, ec);
    if (ec) {
        const auto rel = currentDir.lexically_relative(rootSource);
        const auto eff = rel.empty() ? currentDir : rel;
        out.nonCopyEntries.push_back(makeAuxEntry(
            eff, currentDir, rootDest / eff, CopyStatus::Failed, "Ошибка чтения каталога: " + ec.message()
        ));
        return;
    }

    const std::filesystem::directory_iterator end;
    while (it != end) {
        const std::filesystem::path entryPath = it->path();
        // lexically_relative не разыменовывает символические ссылки.
        const std::filesystem::path relPath = entryPath.lexically_relative(rootSource);
        const std::filesystem::path effectiveRel = relPath.empty() ? entryPath.filename() : relPath;
        const std::filesystem::path targetPath = rootDest / effectiveRel;

        std::error_code statusEc;
        const std::filesystem::file_status st = std::filesystem::symlink_status(entryPath, statusEc);

        if (statusEc) {
            out.nonCopyEntries.push_back(makeAuxEntry(
                effectiveRel, entryPath, targetPath, CopyStatus::Failed,
                "Ошибка получения метаданных: " + statusEc.message()
            ));
        } else if (std::filesystem::is_symlink(st)) {
            out.nonCopyEntries.push_back(makeAuxEntry(
                effectiveRel, entryPath, targetPath, CopyStatus::SkippedSymlink,
                "Символическая ссылка пропущена"
            ));
        } else if (std::filesystem::is_directory(st)) {
            out.relativeDirectories.push_back(effectiveRel);
            scanRecursive(rootSource, rootDest, entryPath, out);
        } else if (std::filesystem::is_regular_file(st)) {
            out.tasks.push_back(CopyTask{
                .sourcePath = entryPath,
                .destPath = targetPath,
                .relativePath = effectiveRel
            });
        } else {
            out.nonCopyEntries.push_back(makeAuxEntry(
                effectiveRel, entryPath, targetPath, CopyStatus::Failed,
                "Неподдерживаемый тип объекта файловой системы"
            ));
        }

        ec.clear();
        it.increment(ec);
        if (ec) {
            out.nonCopyEntries.push_back(makeAuxEntry(
                effectiveRel, currentDir, rootDest, CopyStatus::Failed,
                "Ошибка итерации по каталогу: " + ec.message()
            ));
            break;
        }
    }
}

} // namespace

DirectoryScanResult FilesystemScanner::scan(
    const std::filesystem::path& sourceDir,
    const std::filesystem::path& destDir
) const {
    validateNotCopyIntoSelf(sourceDir, destDir);

    std::error_code ec;
    const auto srcStatus = std::filesystem::symlink_status(sourceDir, ec);
    if (ec || !std::filesystem::exists(srcStatus)) {
        throw std::invalid_argument("Исходный каталог не существует: " + sourceDir.string());
    }
    if (!std::filesystem::is_directory(srcStatus)) {
        throw std::invalid_argument("Исходный путь не является каталогом: " + sourceDir.string());
    }

    DirectoryScanResult result;
    scanRecursive(sourceDir, destDir, sourceDir, result);

    // Детерминированная сортировка обеспечивает воспроизводимость порядка запуска заданий.
    std::ranges::sort(result.relativeDirectories);
    std::ranges::sort(result.tasks, {}, &CopyTask::relativePath);
    std::ranges::sort(result.nonCopyEntries, {}, &FileCopyResult::relativePath);
    return result;
}

} // namespace copier
