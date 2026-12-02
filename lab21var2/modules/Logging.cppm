export module heatmap.logging;

import std;

export namespace heatmap {

// Абстрактный интерфейс логгера (ISP / DIP).
class ILogger {
public:
    virtual ~ILogger() = default;
    virtual void log(std::string_view message) = 0;

protected:
    ILogger() = default;
    ILogger(const ILogger&) = default;
    ILogger(ILogger&&) noexcept = default;
    ILogger& operator=(const ILogger&) = delete;
    ILogger& operator=(ILogger&&) = delete;
};

// Логгер в выходной поток (по умолчанию std::cout).
class ConsoleLogger final : public ILogger {
public:
    explicit ConsoleLogger(std::ostream& out = std::cout) noexcept;
    void log(std::string_view message) override;

private:
    std::ostream* out_;
};

// Форматирует временную метку в ISO-вид YYYY-MM-DD HH:MM:SS.mmm UTC.
[[nodiscard]] std::string formatTimestamp(std::chrono::system_clock::time_point tp);

} // namespace heatmap
