export module copier.report;

import std;
export import copier.domain;

export namespace copier {

// Интерфейс записи отчёта по копированию (SRP / OCP / DIP).
class IReportWriter {
public:
    virtual ~IReportWriter() = default;
    virtual void write(const CopyReport& report, const std::filesystem::path& outputPath) const = 0;

protected:
    IReportWriter() = default;
    IReportWriter(const IReportWriter&) = default;
    IReportWriter(IReportWriter&&) noexcept = default;
    IReportWriter& operator=(const IReportWriter&) = delete;
    IReportWriter& operator=(IReportWriter&&) = delete;
};

// Текстовый отчёт по каждому файлу с журналированием порядка завершения и сводкой.
class TextReportWriter final : public IReportWriter {
public:
    void write(const CopyReport& report, const std::filesystem::path& outputPath) const override;
};

} // namespace copier
