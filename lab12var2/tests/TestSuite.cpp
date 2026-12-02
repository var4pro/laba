module maze.tests;

import std;
import maze.domain;
import maze.structure;
import maze.algorithms;
import maze.renderer;

namespace maze::tests {

namespace {

struct AssertionFailure final : std::runtime_error {
    using std::runtime_error::runtime_error;
};

void expect(
    bool condition,
    std::string_view message = "условие не выполнено",
    std::source_location loc = std::source_location::current()
) {
    if (!condition) {
        std::ostringstream oss;
        oss << loc.file_name() << ':' << loc.line() << ": " << message;
        throw AssertionFailure(oss.str());
    }
}

template <typename T, typename U>
void expectEq(
    const T& actual,
    const U& expected,
    std::source_location loc = std::source_location::current()
) {
    if (!(actual == expected)) {
        std::ostringstream oss;
        oss << loc.file_name() << ':' << loc.line()
            << ": получено " << actual << ", ожидалось " << expected;
        throw AssertionFailure(oss.str());
    }
}

template <typename ExceptionType, typename Callable>
void expectThrows(
    Callable&& fn,
    std::string_view message = "ожидалось исключение",
    std::source_location loc = std::source_location::current()
) {
    try {
        std::forward<Callable>(fn)();
    } catch (const ExceptionType&) {
        return;
    } catch (const std::exception& ex) {
        std::ostringstream oss;
        oss << loc.file_name() << ':' << loc.line() << ": неожиданное исключение: " << ex.what();
        throw AssertionFailure(oss.str());
    }
    expect(false, message, loc);
}

// Проверяет корректность простого пути (границы, старт/финиш, проходы, без повторов, предикат).
template <typename CellData, typename CanTraverse = AllowAllTransitions>
bool isValidPath(
    const Maze<CellData>& maze,
    std::span<const Position> path,
    Position start,
    Position goal,
    CanTraverse&& canTraverse = CanTraverse{}
) {
    if (path.empty() || !maze.inBounds(start) || !maze.inBounds(goal)
        || path.front() != start || path.back() != goal) {
        return false;
    }

    std::vector<bool> seen(maze.cellCount(), false);
    for (std::size_t i = 0; i < path.size(); ++i) {
        const Position cur = path[i];
        if (!maze.inBounds(cur)) {
            return false;
        }
        const std::size_t idx = maze.linearIndex(cur);
        if (seen[idx]) {
            return false;
        }
        seen[idx] = true;

        if (i > 0) {
            const Position prev = path[i - 1];
            if (!maze.hasPassage(prev, cur) || !canTraverse(maze.cell(prev), maze.cell(cur))) {
                return false;
            }
        }
    }
    return true;
}

void testDomainHelpers() {
    expect(opposite(Direction::North) == Direction::South, "opposite N");
    expect(opposite(Direction::South) == Direction::North, "opposite S");
    expect(opposite(Direction::East) == Direction::West, "opposite E");
    expect(opposite(Direction::West) == Direction::East, "opposite W");

    const Position p00{ 0, 0 }, p01{ 0, 1 }, p10{ 1, 0 }, p11{ 1, 1 };
    expect(directionBetween(p00, p01) == Direction::East, "00->01 East");
    expect(directionBetween(p01, p00) == Direction::West, "01->00 West");
    expect(directionBetween(p00, p10) == Direction::South, "00->10 South");
    expect(directionBetween(p10, p00) == Direction::North, "10->00 North");
    expect(!directionBetween(p00, p11).has_value(), "диагональ");
    expect(!directionBetween(p00, p00).has_value(), "сама к себе");

    expect(!tryStep(p00, Direction::North, 3, 3).has_value(), "северная граница");
    expect(!tryStep(p00, Direction::West, 3, 3).has_value(), "западная граница");
    expect(!tryStep(Position{ 2, 2 }, Direction::South, 3, 3).has_value(), "южная граница");
    expect(!tryStep(Position{ 2, 2 }, Direction::East, 3, 3).has_value(), "восточная граница");
    expect(!tryStep(Position{ 5, 5 }, Direction::North, 3, 3).has_value(), "вне границ");
    expectEq(tryStep(p00, Direction::East, 3, 3).value(), p01);

    std::ostringstream oss;
    oss << p10;
    expectEq(oss.str(), std::string("(1, 0)"));
}

void testMazeInvariantsBoundsAndPassages() {
    expectThrows<std::invalid_argument>([] { (void)Maze<>(0, 0); }, "0x0");
    expectThrows<std::invalid_argument>([] { (void)Maze<>(1, 1); }, "1x1");
    expectThrows<std::invalid_argument>([] { (void)Maze<>(1, 5); }, "1x5");
    expectThrows<std::invalid_argument>([] { (void)Maze<>(5, 1); }, "5x1");
    expectThrows<std::invalid_argument>(
        [] { (void)Maze<>(std::numeric_limits<std::size_t>::max(), 2); },
        "переполнение rows * cols"
    );

    Maze<> minMaze(2, 2);
    expectEq(minMaze.rows(), 2uz);
    expectEq(minMaze.cols(), 2uz);
    expectEq(minMaze.cellCount(), 4uz);
    expectEq(minMaze.passageCount(), 0uz);

    const Position oob{ 2, 0 };
    expect(minMaze.inBounds(Position{ 1, 1 }) && !minMaze.inBounds(oob), "inBounds");
    expectThrows<std::out_of_range>([&minMaze, oob] { (void)minMaze.cell(oob); }, "cell(oob)");
    expectThrows<std::out_of_range>([&minMaze, oob] { (void)minMaze.neighbors(oob); }, "neighbors(oob)");
    expectThrows<std::out_of_range>([&minMaze, oob] { (void)minMaze.accessibleNeighbors(oob); }, "accessible(oob)");
    expectThrows<std::out_of_range>([&minMaze, oob] { minMaze.addPassage(Position{ 0, 0 }, oob); }, "add(oob)");
    expectThrows<std::out_of_range>([&minMaze, oob] { minMaze.removePassage(Position{ 0, 0 }, oob); }, "remove(oob)");
    expectThrows<std::out_of_range>([&minMaze, oob] { (void)minMaze.hasPassage(Position{ 0, 0 }, oob); }, "has(oob)");

    Maze<int> m(3, 3, 7);
    expectEq(m.neighbors(Position{ 0, 0 }).size(), 2uz);
    expectEq(m.neighbors(Position{ 0, 1 }).size(), 3uz);
    expectEq(m.neighbors(Position{ 1, 1 }).size(), 4uz);

    expectThrows<std::invalid_argument>([&m] { m.addPassage(Position{ 0, 0 }, Position{ 0, 0 }); }, "петля");
    expectThrows<std::invalid_argument>([&m] { m.addPassage(Position{ 0, 0 }, Position{ 1, 1 }); }, "диагональ");
    expectThrows<std::invalid_argument>([&m] { m.addPassage(Position{ 0, 0 }, Position{ 0, 2 }); }, "через клетку");
    expectThrows<std::invalid_argument>([&m] { m.removePassage(Position{ 0, 0 }, Position{ 1, 1 }); }, "удаление диагонали");
    expect(!m.hasPassage(Position{ 0, 0 }, Position{ 1, 1 }), "нет диагонального прохода");

    // Симметрия и идемпотентность проходов.
    m.addPassage(Position{ 0, 0 }, Position{ 0, 1 });
    m.addPassage(Position{ 0, 1 }, Position{ 0, 0 });
    expectEq(m.passageCount(), 1uz);
    expect(m.hasPassage(Position{ 0, 0 }, Position{ 0, 1 }), "(0,0)-(0,1)");
    expect(m.hasPassage(Position{ 0, 1 }, Position{ 0, 0 }), "(0,1)-(0,0)");
    expectEq(m.cell(Position{ 0, 0 }).neighbor(Direction::East), &m.cell(Position{ 0, 1 }));
    expectEq(m.cell(Position{ 0, 1 }).neighbor(Direction::West), &m.cell(Position{ 0, 0 }));
    expectEq(m.accessibleNeighbors(Position{ 0, 0 }).size(), 1uz);

    m.removePassage(Position{ 0, 0 }, Position{ 0, 1 });
    m.removePassage(Position{ 0, 0 }, Position{ 0, 1 });
    expectEq(m.passageCount(), 0uz);
    expect(!m.hasPassage(Position{ 0, 0 }, Position{ 0, 1 }), "проход удалён");

    m.addPassage(Position{ 0, 0 }, Position{ 0, 1 });
    m.addPassage(Position{ 0, 0 }, Position{ 1, 0 });
    m.clearPassages();
    expectEq(m.passageCount(), 0uz);
    expect(m.accessibleNeighbors(Position{ 0, 0 }).empty(), "clearPassages");
}

void testOwnershipCopyAndMove() {
    static_assert(!std::is_copy_constructible_v<Cell<int>>);
    static_assert(!std::is_copy_assignable_v<Cell<int>>);
    static_assert(!std::is_move_constructible_v<Cell<int>>);
    static_assert(!std::is_move_assignable_v<Cell<int>>);

    Maze<RoomInfo> original(3, 3, RoomInfo{ "зал", false });
    original.addPassage(Position{ 0, 0 }, Position{ 0, 1 });
    original.addPassage(Position{ 0, 1 }, Position{ 1, 1 });
    original.cell(Position{ 1, 1 }).data().label = "сокровищница";

    // Глубокое копирование: независимые адреса и перепривязка Cell*.
    Maze<RoomInfo> copy(original);
    expect(&copy.cell(Position{ 0, 0 }) != &original.cell(Position{ 0, 0 }), "разные адреса в копии");
    expectEq(copy.cell(Position{ 0, 0 }).neighbor(Direction::East), &copy.cell(Position{ 0, 1 }));
    expectEq(copy.cell(Position{ 1, 1 }).data().label, std::string("сокровищница"));
    expectEq(copy.passageCount(), 2uz);

    original.addPassage(Position{ 1, 1 }, Position{ 2, 1 });
    original.cell(Position{ 1, 1 }).data().label = "изменено";
    expectEq(copy.passageCount(), 2uz);
    expectEq(copy.cell(Position{ 1, 1 }).data().label, std::string("сокровищница"));

    // Копирующее присваивание и самоприсваивание.
    Maze<RoomInfo> assigned(2, 2);
    assigned = copy;
    const Maze<RoomInfo>& selfRef = assigned;
    assigned = selfRef;
    expectEq(assigned.rows(), 3uz);
    expectEq(assigned.passageCount(), 2uz);

    // Перемещение сохраняет стабильность адресов Cell* (unique_ptr<Cell>).
    const Cell<RoomInfo>* addrBeforeMove = &copy.cell(Position{ 0, 1 });
    Maze<RoomInfo> moved(std::move(copy));
    expectEq(&moved.cell(Position{ 0, 1 }), addrBeforeMove);
    expectEq(moved.cell(Position{ 0, 0 }).neighbor(Direction::East), addrBeforeMove);
    expectEq(copy.cellCount(), 0uz);

    Maze<RoomInfo> moveAssigned(2, 2);
    moveAssigned = std::move(moved);
    expectEq(&moveAssigned.cell(Position{ 0, 1 }), addrBeforeMove);
    expectEq(moveAssigned.passageCount(), 2uz);
}

void testRdrandAndPerfectMazeGeneration() {
    static_assert(std::uniform_random_bit_generator<Rdrand64Engine>);
    const Rdrand64Engine rng;
    std::set<std::uint64_t> samples;
    for (int i = 0; i < 16; ++i) {
        samples.insert(rng());
    }
    expect(samples.size() >= 14uz, "RDRAND генерирует различные 64-битные числа");

    // Генерация для разных размеров и типов CellData.
    Maze<> m2x2(2, 2);
    generatePerfectMaze(m2x2);
    expect(isPerfectMaze(m2x2), "2x2 идеальный");

    Maze<int> m5x7(5, 7, 42);
    generatePerfectMaze(m5x7, Position{ 2, 3 });
    expect(isPerfectMaze(m5x7), "5x7 идеальный");
    expectEq(m5x7.cell(Position{ 4, 6 }).data(), 42);

    Maze<RoomInfo> m12x16(12, 16, RoomInfo{ "коридор", false });
    generatePerfectMaze(m12x16);
    expect(isPerfectMaze(m12x16), "12x16 идеальный");

    // Конструктивная проверка единственности простого пути:
    // удаление любого ребра найденного маршрута разрывает путь между start и goal.
    Maze<> uniqueMaze(5, 5);
    generatePerfectMaze(uniqueMaze);
    const Position start{ 0, 0 }, goal{ 4, 4 };
    const auto path = findPath(uniqueMaze, start, goal);
    expect(path.has_value() && isValidPath(uniqueMaze, *path, start, goal), "путь в 5x5 валиден");

    for (std::size_t i = 1; i < path->size(); ++i) {
        Maze<> copy(uniqueMaze);
        copy.removePassage((*path)[i - 1], (*path)[i]);
        expect(!findPath(copy, start, goal).has_value(), "удаление ребра пути разрывает маршрут");
    }

    expectThrows<std::out_of_range>(
        [&uniqueMaze] { generatePerfectMaze(uniqueMaze, Position{ 5, 0 }); },
        "старт генерации вне границ"
    );

    // Детерминированная стратегия упорядочивания соседей в генераторе.
    auto reverseOrderer = [](Position, std::vector<Position>& candidates) {
        std::ranges::sort(candidates, std::greater<>{});
    };
    Maze<> d1(5, 5), d2(5, 5);
    generatePerfectMaze(d1, Position{ 0, 0 }, reverseOrderer);
    generatePerfectMaze(d2, Position{ 0, 0 }, reverseOrderer);
    expect(isPerfectMaze(d1), "детерминированный лабиринт идеальный");
    for (std::size_t r = 0; r < 5; ++r) {
        for (std::size_t c = 0; c < 5; ++c) {
            const Position pos{ r, c };
            for (const Direction dir : allDirections()) {
                expectEq(d1.cell(pos).hasPassage(dir), d2.cell(pos).hasPassage(dir));
            }
        }
    }

    // Негативные проверки связности и идеальности.
    Maze<> emptyMaze(3, 3);
    expect(!isConnected(emptyMaze) && !isPerfectMaze(emptyMaze), "пустой несвязный");

    Maze<> braided(4, 4);
    generatePerfectMaze(braided);
    bool addedExtra = false;
    for (std::size_t r = 0; r < braided.rows() && !addedExtra; ++r) {
        for (std::size_t c = 0; c < braided.cols() && !addedExtra; ++c) {
            const Position pos{ r, c };
            for (const Position nb : braided.neighbors(pos)) {
                if (!braided.hasPassage(pos, nb)) {
                    braided.addPassage(pos, nb);
                    addedExtra = true;
                    break;
                }
            }
        }
    }
    expect(addedExtra && isConnected(braided) && !isPerfectMaze(braided), "цикл нарушает идеальность");

    Maze<> broken(4, 4);
    generatePerfectMaze(broken);
    broken.removePassage(Position{ 0, 0 }, broken.accessibleNeighbors(Position{ 0, 0 }).front());
    expect(!isConnected(broken) && !isPerfectMaze(broken), "удаление ребра нарушает связность");
}

void testPathfindingAndPolicies() {
    Maze<> m(3, 3);
    const auto trivial = findPath(m, Position{ 1, 1 }, Position{ 1, 1 });
    expect(trivial.has_value() && trivial->size() == 1uz, "start == goal");
    expect(!findPath(m, Position{ 0, 0 }, Position{ 2, 2 }).has_value(), "цель недостижима");
    expectThrows<std::out_of_range>([&m] { (void)findPath(m, Position{ 3, 0 }, Position{ 0, 0 }); }, "start oob");
    expectThrows<std::out_of_range>([&m] { (void)findPath(m, Position{ 0, 0 }, Position{ 0, 3 }); }, "goal oob");

    // Кратчайший маршрут при наличии длинного обхода.
    m.addPassage(Position{ 0, 0 }, Position{ 0, 1 });
    m.addPassage(Position{ 0, 1 }, Position{ 0, 2 });
    m.addPassage(Position{ 0, 0 }, Position{ 1, 0 });
    m.addPassage(Position{ 1, 0 }, Position{ 1, 1 });
    m.addPassage(Position{ 1, 1 }, Position{ 1, 2 });
    m.addPassage(Position{ 1, 2 }, Position{ 0, 2 });

    const auto shortest = findPath(m, Position{ 0, 0 }, Position{ 0, 2 });
    expect(shortest.has_value() && shortest->size() == 3uz, "кратчайший путь длины 3");
    expectEq((*shortest)[1], Position{ 0, 1 });

    // Параметризация findPath: NeighborOrder и CanTraverse на кольце 2x2.
    Maze<RoomInfo> ring(2, 2, RoomInfo{ "открыто", false });
    ring.addPassage(Position{ 0, 0 }, Position{ 0, 1 });
    ring.addPassage(Position{ 0, 1 }, Position{ 1, 1 });
    ring.addPassage(Position{ 1, 1 }, Position{ 1, 0 });
    ring.addPassage(Position{ 1, 0 }, Position{ 0, 0 });

    auto eastFirst = [](Position) {
        return std::array<Direction, 4>{ Direction::East, Direction::South, Direction::West, Direction::North };
    };
    auto southFirst = [](Position) {
        return std::array<Direction, 4>{ Direction::South, Direction::East, Direction::West, Direction::North };
    };

    const auto pathEast = findPath(ring, Position{ 0, 0 }, Position{ 1, 1 }, AllowAllTransitions{}, eastFirst);
    const auto pathSouth = findPath(ring, Position{ 0, 0 }, Position{ 1, 1 }, AllowAllTransitions{}, southFirst);
    expect(pathEast.has_value() && pathSouth.has_value(), "оба пути найдены");
    expectEq((*pathEast)[1], Position{ 0, 1 });
    expectEq((*pathSouth)[1], Position{ 1, 0 });

    ring.cell(Position{ 0, 1 }).data().blocked = true;
    auto skipBlocked = [](const Cell<RoomInfo>&, const Cell<RoomInfo>& to) {
        return !to.data().blocked;
    };
    const auto avoidBlocked = findPath(ring, Position{ 0, 0 }, Position{ 1, 1 }, skipBlocked, eastFirst);
    expect(avoidBlocked.has_value() && isValidPath(ring, *avoidBlocked, Position{ 0, 0 }, Position{ 1, 1 }, skipBlocked),
           "обход заблокированной клетки");
    expectEq((*avoidBlocked)[1], Position{ 1, 0 });

    ring.cell(Position{ 1, 0 }).data().blocked = true;
    expect(!findPath(ring, Position{ 0, 0 }, Position{ 1, 1 }, skipBlocked, eastFirst).has_value(),
           "все пути заблокированы предикатом");
}

void testRenderer() {
    Maze<> m(2, 2);
    m.addPassage(Position{ 0, 0 }, Position{ 0, 1 });
    m.addPassage(Position{ 0, 1 }, Position{ 1, 1 });
    m.addPassage(Position{ 0, 0 }, Position{ 1, 0 });

    const Position start{ 0, 0 }, goal{ 1, 1 };
    const auto path = findPath(m, start, goal);
    expect(path.has_value(), "путь для рендера");

    const std::string expected =
        "+---+---+\n"
        "| S   * |\n"
        "+   +   +\n"
        "|   | E |\n"
        "+---+---+\n";
    expectEq(renderMaze(m, start, goal, *path), expected);

    expect(renderMaze(m, start, start).find("| X ") != std::string::npos, "маркер X при start == goal");
    expectThrows<std::out_of_range>([&m] { (void)renderMaze(m, Position{ 5, 5 }); }, "start oob");
    expectThrows<std::out_of_range>([&m] { (void)renderMaze(m, std::nullopt, Position{ 5, 5 }); }, "goal oob");
    const std::vector<Position> badPath{ Position{ 0, 0 }, Position{ 9, 9 } };
    expectThrows<std::out_of_range>(
        [&m, &badPath] { (void)renderMaze(m, std::nullopt, std::nullopt, badPath); },
        "path oob"
    );
}

} // namespace

int runAllTests() {
    const std::array<std::pair<std::string_view, void (*)()>, 6> tests{{
        { "Domain: Position, Direction, tryStep и directionBetween", testDomainHelpers },
        { "Maze: инварианты >= 2x2, границы, проходы, симметрия и clearPassages", testMazeInvariantsBoundsAndPassages },
        { "Maze: модель владения, запрет копирования Cell, глубокая копия и перемещение", testOwnershipCopyAndMove },
        { "Algorithms: RDRAND, генерация идеального лабиринта и единственность пути", testRdrandAndPerfectMazeGeneration },
        { "Algorithms: findPath и параметризация правилами CanTraverse и NeighborOrder", testPathfindingAndPolicies },
        { "Renderer: текстовое представление лабиринта (S, E, *, X) и проверка границ", testRenderer },
    }};

    std::size_t passed = 0;
    std::size_t failed = 0;
    for (const auto& [name, fn] : tests) {
        try {
            fn();
            ++passed;
            std::cout << "[  OK  ] " << name << '\n';
        } catch (const std::exception& ex) {
            ++failed;
            std::cout << "[ FAIL ] " << name << "\n         " << ex.what() << '\n';
        }
    }

    std::cout << "Итог: пройдено " << passed << " из " << tests.size() << '\n';
    return failed == 0 ? 0 : 1;
}

} // namespace maze::tests
