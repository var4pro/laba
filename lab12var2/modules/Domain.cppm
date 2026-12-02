export module maze.domain;

import std;

export namespace maze {

// Координаты клетки в прямоугольной сетке лабиринта (индексация с нуля).
struct Position {
    std::size_t row = 0;
    std::size_t col = 0;

    [[nodiscard]] friend bool operator==(const Position&, const Position&) = default;
    [[nodiscard]] friend auto operator<=>(const Position&, const Position&) = default;
};

inline std::ostream& operator<<(std::ostream& os, const Position& pos) {
    return os << '(' << pos.row << ", " << pos.col << ')';
}

// Направления сторон клетки лабиринта.
enum class Direction : std::uint8_t {
    North = 0,
    East = 1,
    South = 2,
    West = 3
};

[[nodiscard]] constexpr std::size_t directionIndex(Direction dir) noexcept {
    return static_cast<std::size_t>(dir);
}

[[nodiscard]] constexpr std::array<Direction, 4> allDirections() noexcept {
    return { Direction::North, Direction::East, Direction::South, Direction::West };
}

[[nodiscard]] inline Direction opposite(Direction dir) {
    switch (dir) {
        case Direction::North: return Direction::South;
        case Direction::East:  return Direction::West;
        case Direction::South: return Direction::North;
        case Direction::West:  return Direction::East;
        default:
            throw std::invalid_argument("Неизвестное направление в лабиринте");
    }
}

// Пытается сделать шаг на 1 клетку в направлении dir в пределах сетки rows x cols.
[[nodiscard]] inline std::optional<Position> tryStep(
    Position from,
    Direction dir,
    std::size_t rows,
    std::size_t cols
) noexcept {
    if (from.row >= rows || from.col >= cols) {
        return std::nullopt;
    }

    switch (dir) {
        case Direction::North:
            return from.row > 0 ? std::optional<Position>{ Position{ from.row - 1, from.col } } : std::nullopt;
        case Direction::East:
            return from.col + 1 < cols ? std::optional<Position>{ Position{ from.row, from.col + 1 } } : std::nullopt;
        case Direction::South:
            return from.row + 1 < rows ? std::optional<Position>{ Position{ from.row + 1, from.col } } : std::nullopt;
        case Direction::West:
            return from.col > 0 ? std::optional<Position>{ Position{ from.row, from.col - 1 } } : std::nullopt;
        default:
            return std::nullopt;
    }
}

// Возвращает направление от from к to, если клетки имеют общую сторону; иначе std::nullopt.
[[nodiscard]] inline std::optional<Direction> directionBetween(Position from, Position to) noexcept {
    if (from.row == to.row) {
        if (from.col + 1 == to.col) return Direction::East;
        if (to.col + 1 == from.col) return Direction::West;
    } else if (from.col == to.col) {
        if (from.row + 1 == to.row) return Direction::South;
        if (to.row + 1 == from.row) return Direction::North;
    }
    return std::nullopt;
}

// Пример пользовательских данных клетки уровня; алгоритмы от этой структуры не зависят.
struct RoomInfo {
    std::string label;
    bool blocked = false;
};

} // namespace maze
