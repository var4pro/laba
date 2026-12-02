export module copier.logging;

import std;

export namespace copier {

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

class ConsoleLogger final : public ILogger {
public:
    explicit ConsoleLogger(std::ostream& out = std::cout) noexcept;
    void log(std::string_view message) override;

private:
    std::ostream* out_;
};

[[nodiscard]] std::string formatTimestamp(std::chrono::system_clock::time_point tp);

} // namespace copier
