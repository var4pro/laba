export module maze.renderer;

import std;
export import maze.structure;

export namespace maze {

// Текстовое представление лабиринта: старт (S), финиш (E), совпавшие старт и финиш (X), маршрут (*).
template <typename CellData>
[[nodiscard]] std::string renderMaze(
    const Maze<CellData>& maze,
    std::optional<Position> start = std::nullopt,
    std::optional<Position> goal = std::nullopt,
    std::span<const Position> path = {}
) {
    if (start.has_value() && !maze.inBounds(*start)) {
        throw std::out_of_range("Координаты старта для отрисовки выходят за границы лабиринта");
    }
    if (goal.has_value() && !maze.inBounds(*goal)) {
        throw std::out_of_range("Координаты финиша для отрисовки выходят за границы лабиринта");
    }

    std::vector<bool> inPath(maze.cellCount(), false);
    for (const Position pos : path) {
        if (!maze.inBounds(pos)) {
            throw std::out_of_range("Координата маршрута для отрисовки выходит за границы лабиринта");
        }
        inPath[maze.linearIndex(pos)] = true;
    }

    const std::size_t rows = maze.rows();
    const std::size_t cols = maze.cols();
    std::ostringstream oss;

    oss << '+';
    for (std::size_t c = 0; c < cols; ++c) {
        oss << "---+";
    }
    oss << '\n';

    for (std::size_t r = 0; r < rows; ++r) {
        oss << '|';
        for (std::size_t c = 0; c < cols; ++c) {
            const Position pos{ r, c };
            const Cell<CellData>& current = maze.cell(pos);
            const bool isStart = start.has_value() && pos == *start;
            const bool isGoal = goal.has_value() && pos == *goal;

            char marker = ' ';
            if (isStart && isGoal) {
                marker = 'X';
            } else if (isStart) {
                marker = 'S';
            } else if (isGoal) {
                marker = 'E';
            } else if (inPath[r * cols + c]) {
                marker = '*';
            }

            oss << ' ' << marker << ' ' << (current.hasPassage(Direction::East) ? ' ' : '|');
        }
        oss << '\n';

        oss << '+';
        for (std::size_t c = 0; c < cols; ++c) {
            const bool openSouth = maze.cell(Position{ r, c }).hasPassage(Direction::South);
            oss << (openSouth ? "   +" : "---+");
        }
        oss << '\n';
    }

    return oss.str();
}

} // namespace maze
