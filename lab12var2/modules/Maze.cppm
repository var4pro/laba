export module maze.structure;

import std;
export import maze.domain;

export namespace maze {

template <typename CellData>
class Maze;

// Узел-клетка лабиринта.
// Модель владения: экземплярами Cell единолично владеет Maze через std::unique_ptr<Cell>.
// passages_ хранит строго невладеющие наблюдающие указатели (Cell*) на смежные клетки
// внутри того же Maze (nullptr означает закрытую стену).
template <typename CellData = std::monostate>
class Cell {
public:
    Cell(Position position, CellData data)
        : position_(position), data_(std::move(data)) {}

    Cell(const Cell&) = delete;
    Cell& operator=(const Cell&) = delete;
    Cell(Cell&&) = delete;
    Cell& operator=(Cell&&) = delete;
    ~Cell() = default;

    [[nodiscard]] Position position() const noexcept { return position_; }
    [[nodiscard]] const CellData& data() const noexcept { return data_; }
    [[nodiscard]] CellData& data() noexcept { return data_; }

    [[nodiscard]] bool hasPassage(Direction dir) const noexcept {
        return passages_[directionIndex(dir)] != nullptr;
    }

    // Возвращает невладеющий указатель на соседнюю клетку за открытым проходом или nullptr.
    [[nodiscard]] const Cell* neighbor(Direction dir) const noexcept {
        return passages_[directionIndex(dir)];
    }

private:
    friend class Maze<CellData>;

    void connect(Direction dir, Cell* target) noexcept {
        passages_[directionIndex(dir)] = target;
    }

    void disconnect(Direction dir) noexcept {
        passages_[directionIndex(dir)] = nullptr;
    }

    void clearPassages() noexcept {
        passages_.fill(nullptr);
    }

    const Position position_;
    CellData data_;
    std::array<Cell*, 4> passages_{ nullptr, nullptr, nullptr, nullptr };
};

// Прямоугольный лабиринт (граф клеток), параметризованный типом данных клетки CellData.
// Инварианты:
// 1. Размер >= 2 x 2 (и rows * cols не переполняет size_t).
// 2. Все обращения по координатам проверяются на выход за границы [0, rows) x [0, cols).
// 3. Проходы создаются и удаляются только между клетками с общей стороной.
// 4. Проходы симметричны (hasPassage(a, b) == hasPassage(b, a)), passageCount_ точен.
// Модель владения: Maze единолично владеет клетками через vector<unique_ptr<Cell>>,
// что обеспечивает стабильность адресов Cell* при move и исключает утечки.
template <typename CellData = std::monostate>
class Maze {
public:
    static constexpr std::size_t kMinDimension = 2;

    Maze(std::size_t rows, std::size_t cols, const CellData& initialData = CellData{})
        : rows_(rows), cols_(cols) {
        if (rows_ < kMinDimension || cols_ < kMinDimension) {
            throw std::invalid_argument("Размер лабиринта должен быть не менее 2x2 клеток");
        }
        if (rows_ > std::numeric_limits<std::size_t>::max() / cols_) {
            throw std::invalid_argument("Слишком большой размер лабиринта (переполнение числа клеток)");
        }

        cells_.reserve(rows_ * cols_);
        for (std::size_t r = 0; r < rows_; ++r) {
            for (std::size_t c = 0; c < cols_; ++c) {
                cells_.push_back(std::make_unique<Cell<CellData>>(Position{ r, c }, initialData));
            }
        }
    }

    // Глубокое копирование: создаёт новые узлы Cell и перепривязывает проходы к новым адресам.
    Maze(const Maze& other)
        : rows_(other.rows_), cols_(other.cols_) {
        cells_.reserve(other.cells_.size());
        for (const auto& cellPtr : other.cells_) {
            cells_.push_back(std::make_unique<Cell<CellData>>(cellPtr->position(), cellPtr->data()));
        }

        for (std::size_t r = 0; r < rows_; ++r) {
            for (std::size_t c = 0; c < cols_; ++c) {
                const Position pos{ r, c };
                const Cell<CellData>& srcCell = other.cell(pos);
                if (srcCell.hasPassage(Direction::East)) {
                    addPassage(pos, Position{ r, c + 1 });
                }
                if (srcCell.hasPassage(Direction::South)) {
                    addPassage(pos, Position{ r + 1, c });
                }
            }
        }
    }

    Maze& operator=(const Maze& other) {
        if (this == &other) {
            return *this;
        }
        Maze copy(other);
        swap(copy);
        return *this;
    }

    Maze(Maze&& other) noexcept
        : rows_(std::exchange(other.rows_, 0)),
          cols_(std::exchange(other.cols_, 0)),
          passageCount_(std::exchange(other.passageCount_, 0)),
          cells_(std::move(other.cells_)) {}

    Maze& operator=(Maze&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        rows_ = std::exchange(other.rows_, 0);
        cols_ = std::exchange(other.cols_, 0);
        passageCount_ = std::exchange(other.passageCount_, 0);
        cells_ = std::move(other.cells_);
        return *this;
    }

    ~Maze() = default;

    void swap(Maze& other) noexcept {
        std::swap(rows_, other.rows_);
        std::swap(cols_, other.cols_);
        std::swap(passageCount_, other.passageCount_);
        cells_.swap(other.cells_);
    }

    [[nodiscard]] std::size_t rows() const noexcept { return rows_; }
    [[nodiscard]] std::size_t cols() const noexcept { return cols_; }
    [[nodiscard]] std::size_t cellCount() const noexcept { return cells_.size(); }
    [[nodiscard]] std::size_t passageCount() const noexcept { return passageCount_; }

    [[nodiscard]] bool inBounds(Position pos) const noexcept {
        return pos.row < rows_ && pos.col < cols_;
    }

    [[nodiscard]] std::size_t linearIndex(Position pos) const {
        ensureInBounds(pos);
        return pos.row * cols_ + pos.col;
    }

    [[nodiscard]] Cell<CellData>& cell(Position pos) { return *cells_[linearIndex(pos)]; }
    [[nodiscard]] const Cell<CellData>& cell(Position pos) const { return *cells_[linearIndex(pos)]; }

    // Все смежные по сетке (имеющие общую сторону) клетки, независимо от наличия прохода.
    [[nodiscard]] std::vector<Position> neighbors(Position pos) const {
        ensureInBounds(pos);
        std::vector<Position> result;
        result.reserve(4);
        for (Direction dir : allDirections()) {
            if (const auto next = tryStep(pos, dir, rows_, cols_)) {
                result.push_back(*next);
            }
        }
        return result;
    }

    // Соседние клетки, соединённые с pos открытым проходом.
    [[nodiscard]] std::vector<Position> accessibleNeighbors(Position pos) const {
        const Cell<CellData>& node = cell(pos);
        std::vector<Position> result;
        result.reserve(4);
        for (Direction dir : allDirections()) {
            if (const Cell<CellData>* target = node.neighbor(dir); target != nullptr) {
                result.push_back(target->position());
            }
        }
        return result;
    }

    // Создаёт симметричный проход между двумя смежными клетками с общей стороной.
    void addPassage(Position a, Position b) {
        ensureInBounds(a);
        ensureInBounds(b);
        const auto dir = directionBetween(a, b);
        if (!dir) {
            throw std::invalid_argument(
                "Проход можно создавать только между клетками, имеющими общую сторону"
            );
        }

        Cell<CellData>& cellA = *cells_[a.row * cols_ + a.col];
        Cell<CellData>& cellB = *cells_[b.row * cols_ + b.col];
        if (cellA.hasPassage(*dir)) {
            return;
        }
        cellA.connect(*dir, &cellB);
        cellB.connect(opposite(*dir), &cellA);
        ++passageCount_;
    }

    // Удаляет симметричный проход между двумя смежными клетками с общей стороной.
    void removePassage(Position a, Position b) {
        ensureInBounds(a);
        ensureInBounds(b);
        const auto dir = directionBetween(a, b);
        if (!dir) {
            throw std::invalid_argument(
                "Удалять проход можно только между клетками, имеющими общую сторону"
            );
        }

        Cell<CellData>& cellA = *cells_[a.row * cols_ + a.col];
        Cell<CellData>& cellB = *cells_[b.row * cols_ + b.col];
        if (!cellA.hasPassage(*dir)) {
            return;
        }
        cellA.disconnect(*dir);
        cellB.disconnect(opposite(*dir));
        --passageCount_;
    }

    // Проверяет наличие открытого прохода между двумя клетками в границах лабиринта.
    [[nodiscard]] bool hasPassage(Position a, Position b) const {
        ensureInBounds(a);
        ensureInBounds(b);
        const auto dir = directionBetween(a, b);
        return dir.has_value() && cell(a).hasPassage(*dir);
    }

    // Закрывает все проходы в лабиринте.
    void clearPassages() noexcept {
        for (auto& cellPtr : cells_) {
            cellPtr->clearPassages();
        }
        passageCount_ = 0;
    }

private:
    void ensureInBounds(Position pos) const {
        if (!inBounds(pos)) {
            throw std::out_of_range("Координаты клетки выходят за границы лабиринта");
        }
    }

    std::size_t rows_ = 0;
    std::size_t cols_ = 0;
    std::size_t passageCount_ = 0;
    std::vector<std::unique_ptr<Cell<CellData>>> cells_;
};

} // namespace maze
