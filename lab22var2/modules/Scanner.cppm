export module copier.scanner;

import std;
export import copier.domain;

export namespace copier {

// Интерфейс сканирования дерева исходного каталога (SRP / DIP).
class IDirectoryScanner {
public:
    virtual ~IDirectoryScanner() = default;

    [[nodiscard]] virtual DirectoryScanResult scan(
        const std::filesystem::path& sourceDir,
        const std::filesystem::path& destDir
    ) const = 0;

protected:
    IDirectoryScanner() = default;
    IDirectoryScanner(const IDirectoryScanner&) = default;
    IDirectoryScanner(IDirectoryScanner&&) noexcept = default;
    IDirectoryScanner& operator=(const IDirectoryScanner&) = delete;
    IDirectoryScanner& operator=(IDirectoryScanner&&) = delete;
};

// Рекурсивный обходчик файловой системы:
// - не следует по символическим ссылкам (безопасно фиксирует их как SkippedSymlink);
// - сохраняет список всех вложенных каталогов (включая пустые);
// - сортирует задания для воспроизводимого порядка запуска.
class FilesystemScanner final : public IDirectoryScanner {
public:
    [[nodiscard]] DirectoryScanResult scan(
        const std::filesystem::path& sourceDir,
        const std::filesystem::path& destDir
    ) const override;
};

} // namespace copier
