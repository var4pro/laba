export module copier.app;

import std;
export import copier.cli;
export import copier.scanner;
export import copier.engine;
export import copier.verifier;
export import copier.report;
export import copier.logging;

export namespace copier {

// Оркестратор процесса копирования (DIP: работает исключительно через абстракции).
class CopierRunner {
public:
    CopierRunner(
        const IDirectoryScanner& scanner,
        const IDirectoryCopier& copier,
        const IFileVerifier& verifier,
        const IReportWriter& reportWriter,
        ILogger& logger
    ) noexcept;

    [[nodiscard]] CopyReport run(const AppConfig& config) const;

private:
    const IDirectoryScanner* scanner_;
    const IDirectoryCopier* copier_;
    const IFileVerifier* verifier_;
    const IReportWriter* reportWriter_;
    ILogger* logger_;
};

} // namespace copier
