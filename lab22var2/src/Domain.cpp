module copier.domain;

import std;

namespace copier {

namespace {

std::vector<std::filesystem::path> normalizedComponents(const std::filesystem::path& p) {
    std::error_code ec;
    std::filesystem::path canonical = std::filesystem::weakly_canonical(p, ec);
    if (ec) {
        canonical = std::filesystem::absolute(p, ec);
        if (ec) {
            canonical = p;
        }
    }
    canonical = canonical.lexically_normal();

    std::vector<std::filesystem::path> parts;
    for (const auto& comp : canonical) {
        if (!comp.empty() && comp != ".") {
            parts.push_back(comp);
        }
    }
    return parts;
}

} // namespace

std::string toString(ExecutionMode mode) {
    switch (mode) {
        case ExecutionMode::Sync:  return "sync";
        case ExecutionMode::Async: return "async";
        default: throw std::invalid_argument("Неизвестный режим копирования");
    }
}

ExecutionMode parseExecutionMode(std::string_view text) {
    if (text == "sync" || text == "1")  return ExecutionMode::Sync;
    if (text == "async" || text == "2") return ExecutionMode::Async;
    throw std::invalid_argument(
        "Некорректный режим работы '" + std::string(text) + "' (ожидается sync/1 или async/2)"
    );
}

std::string toString(CopyStatus status) {
    switch (status) {
        case CopyStatus::Success:        return "SUCCESS";
        case CopyStatus::Failed:         return "FAILED";
        case CopyStatus::SkippedSymlink: return "SKIPPED_SYMLINK";
        default: throw std::invalid_argument("Неизвестный статус копирования");
    }
}

bool isSameOrSubpath(
    const std::filesystem::path& base,
    const std::filesystem::path& candidate
) {
    const auto baseParts = normalizedComponents(base);
    const auto candParts = normalizedComponents(candidate);
    if (baseParts.empty() || candParts.size() < baseParts.size()) {
        return false;
    }
    for (std::size_t i = 0; i < baseParts.size(); ++i) {
        if (baseParts[i] != candParts[i]) {
            return false;
        }
    }
    return true;
}

void validateNotCopyIntoSelf(
    const std::filesystem::path& sourceDir,
    const std::filesystem::path& destDir
) {
    if (sourceDir.empty() || destDir.empty()) {
        throw std::invalid_argument("Пути к исходному и целевому каталогам не могут быть пустыми");
    }
    if (isSameOrSubpath(sourceDir, destDir)) {
        throw std::invalid_argument(
            "Копирование каталога внутрь самого себя запрещено: source='"
            + sourceDir.string() + "', dest='" + destDir.string() + "'"
        );
    }
}

} // namespace copier
