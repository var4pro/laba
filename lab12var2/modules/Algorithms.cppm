export module maze.algorithms;

import std;
export import maze.structure;

export namespace maze {

// Аппаратный генератор случайных 64-битных чисел на основе инструкции x86-64 RDRAND.
class Rdrand64Engine {
public:
    using result_type = std::uint64_t;

    static constexpr result_type min() noexcept { return 0; }
    static constexpr result_type max() noexcept { return std::numeric_limits<result_type>::max(); }

    [[nodiscard]] result_type operator()() const {
        constexpr int kMaxAttempts = 64;
        for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
            result_type value = 0;
            bool ok = false;
            __asm__ __volatile__(
                "rdrand %0"
                : "=r"(value), "=@ccc"(ok)
            );
            if (ok) {
                return value;
            }
        }
        throw std::runtime_error(
            "Аппаратная инструкция RDRAND не смогла сгенерировать случайное число"
        );
    }
};

static_assert(std::uniform_random_bit_generator<Rdrand64Engine>);

// Стратегия случайного упорядочивания соседей при генерации (по умолчанию — на RDRAND).
template <std::uniform_random_bit_generator Engine = Rdrand64Engine>
class RandomNeighborOrderer {
public:
    RandomNeighborOrderer() = default;
    explicit RandomNeighborOrderer(Engine engine) : engine_(std::move(engine)) {}

    void operator()(Position /*current*/, std::vector<Position>& candidates) {
        std::ranges::shuffle(candidates, engine_);
    }

private:
    Engine engine_{};
};

// Политика по умолчанию: разрешает переход по любому открытому проходу вне зависимости от CellData.
struct AllowAllTransitions {
    template <typename CellData>
    [[nodiscard]] bool operator()(const Cell<CellData>&, const Cell<CellData>&) const noexcept {
        return true;
    }
};

// Политика порядка обхода направлений по умолчанию: Север -> Восток -> Юг -> Запад.
struct DefaultDirectionOrder {
    [[nodiscard]] std::array<Direction, 4> operator()(Position) const noexcept {
        return allDirections();
    }
};

// Генерирует идеальный лабиринт (остовное дерево) итеративным DFS с возвратом.
// Порядок выбора соседа передаётся извне через стратегию neighborOrderer.
template <
    typename CellData,
    typename NeighborOrderer = RandomNeighborOrderer<Rdrand64Engine>
>
void generatePerfectMaze(
    Maze<CellData>& maze,
    Position start = Position{ 0, 0 },
    NeighborOrderer&& neighborOrderer = NeighborOrderer{}
) {
    if (!maze.inBounds(start)) {
        throw std::out_of_range("Стартовая клетка генерации выходит за границы лабиринта");
    }

    maze.clearPassages();

    const std::size_t totalCells = maze.cellCount();
    std::vector<bool> visited(totalCells, false);
    std::vector<Position> stack;
    stack.reserve(totalCells);

    visited[maze.linearIndex(start)] = true;
    stack.push_back(start);

    std::vector<Position> unvisited;
    unvisited.reserve(4);

    while (!stack.empty()) {
        const Position current = stack.back();
        unvisited.clear();

        for (const Position candidate : maze.neighbors(current)) {
            if (!visited[maze.linearIndex(candidate)]) {
                unvisited.push_back(candidate);
            }
        }

        if (unvisited.empty()) {
            stack.pop_back();
            continue;
        }

        neighborOrderer(current, unvisited);
        const Position next = unvisited.front();

        maze.addPassage(current, next);
        visited[maze.linearIndex(next)] = true;
        stack.push_back(next);
    }
}

// Поиск кратчайшего маршрута методом BFS (независим от генерации и от типа CellData).
// Изменяемые правила: canTraverse(fromCell, toCell) и neighborOrder(currentPos).
template <
    typename CellData,
    typename CanTraverse = AllowAllTransitions,
    typename NeighborOrder = DefaultDirectionOrder
>
[[nodiscard]] std::optional<std::vector<Position>> findPath(
    const Maze<CellData>& maze,
    Position start,
    Position goal,
    CanTraverse&& canTraverse = CanTraverse{},
    NeighborOrder&& neighborOrder = NeighborOrder{}
) {
    if (!maze.inBounds(start) || !maze.inBounds(goal)) {
        throw std::out_of_range("Начальная или конечная клетка маршрута выходит за границы лабиринта");
    }
    if (start == goal) {
        return std::vector<Position>{ start };
    }

    const std::size_t totalCells = maze.cellCount();
    std::vector<bool> visited(totalCells, false);
    std::vector<std::optional<Position>> parent(totalCells, std::nullopt);
    std::queue<Position> frontier;

    visited[maze.linearIndex(start)] = true;
    frontier.push(start);

    bool found = false;
    while (!frontier.empty()) {
        const Position current = frontier.front();
        frontier.pop();

        if (current == goal) {
            found = true;
            break;
        }

        const Cell<CellData>& currentCell = maze.cell(current);
        for (const Direction dir : neighborOrder(current)) {
            const Cell<CellData>* nextCell = currentCell.neighbor(dir);
            if (nextCell == nullptr) {
                continue;
            }

            const Position nextPos = nextCell->position();
            const std::size_t nextIdx = maze.linearIndex(nextPos);
            if (visited[nextIdx] || !canTraverse(currentCell, *nextCell)) {
                continue;
            }

            visited[nextIdx] = true;
            parent[nextIdx] = current;
            frontier.push(nextPos);
        }
    }

    if (!found) {
        return std::nullopt;
    }

    std::vector<Position> path;
    for (Position step = goal; ; step = *parent[maze.linearIndex(step)]) {
        path.push_back(step);
        if (step == start) {
            break;
        }
    }
    std::ranges::reverse(path);
    return path;
}

// Проверяет связность лабиринта (достижимость всех клеток из (0, 0)).
template <typename CellData>
[[nodiscard]] bool isConnected(const Maze<CellData>& maze) {
    if (maze.cellCount() == 0) {
        return false;
    }

    std::vector<bool> visited(maze.cellCount(), false);
    std::queue<Position> frontier;

    const Position origin{ 0, 0 };
    visited[maze.linearIndex(origin)] = true;
    frontier.push(origin);
    std::size_t visitedCount = 1;

    while (!frontier.empty()) {
        const Position current = frontier.front();
        frontier.pop();

        for (const Position next : maze.accessibleNeighbors(current)) {
            const std::size_t idx = maze.linearIndex(next);
            if (!visited[idx]) {
                visited[idx] = true;
                ++visitedCount;
                frontier.push(next);
            }
        }
    }

    return visitedCount == maze.cellCount();
}

// Идеальный лабиринт — дерево: простой неориентированный граф с V вершинами
// является деревом (связным, ацикличным, с единственным простым путём между
// любыми двумя клетками) тогда и только тогда, когда он связен и E == V - 1.
template <typename CellData>
[[nodiscard]] bool isPerfectMaze(const Maze<CellData>& maze) {
    return maze.cellCount() > 0
        && maze.passageCount() == maze.cellCount() - 1
        && isConnected(maze);
}

} // namespace maze
