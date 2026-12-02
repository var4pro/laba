module heatmap.logging;

import std;

namespace heatmap {

ConsoleLogger::ConsoleLogger(std::ostream& out) noexcept : out_(&out) {}

void ConsoleLogger::log(std::string_view message) {
    (*out_) << message << '\n';
}

std::string formatTimestamp(std::chrono::system_clock::time_point tp) {
    const auto msPoint = std::chrono::floor<std::chrono::milliseconds>(tp);
    return std::format("{:%Y-%m-%d %H:%M:%S} UTC", msPoint);
}

} // namespace heatmap
