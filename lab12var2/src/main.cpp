import std;
import maze.domain;
import maze.structure;
import maze.algorithms;
import maze.renderer;
import maze.tests;

int main() {
    if (const int status = maze::tests::runAllTests(); status != 0) {
        return status;
    }

    // Лабиринт 1 (6 x 10, пользовательский тип RoomInfo): генерация, проверка идеальности, путь и вывод.
    maze::Maze<maze::RoomInfo> smallMaze(6, 10, maze::RoomInfo{ "комната", false });
    maze::generatePerfectMaze(smallMaze);
    const maze::Position start1{ 0, 0 };
    const maze::Position goal1{ smallMaze.rows() - 1, smallMaze.cols() - 1 };
    const auto path1 = maze::findPath(smallMaze, start1, goal1);

    std::cout << "\n[Лабиринт 1] " << smallMaze.rows() << 'x' << smallMaze.cols()
              << " | проходов: " << smallMaze.passageCount()
              << " | идеальный: " << (maze::isPerfectMaze(smallMaze) ? "да" : "нет") << '\n';
    if (path1.has_value()) {
        std::cout << "Маршрут " << start1 << " -> " << goal1
                  << " (длина: " << path1->size() << ", шагов: " << (path1->size() - 1) << ")\n"
                  << "Легенда: S — старт, E — финиш, * — маршрут\n\n"
                  << maze::renderMaze(smallMaze, start1, goal1, *path1);
    }

    // Лабиринт 2 (12 x 18, другой размер и тип данных клетки int).
    maze::Maze<int> largeMaze(12, 18, 0);
    maze::generatePerfectMaze(largeMaze);
    const maze::Position start2{ 0, 0 };
    const maze::Position goal2{ largeMaze.rows() - 1, largeMaze.cols() - 1 };
    const auto path2 = maze::findPath(largeMaze, start2, goal2);

    std::cout << "\n[Лабиринт 2] " << largeMaze.rows() << 'x' << largeMaze.cols()
              << " | проходов: " << largeMaze.passageCount()
              << " | идеальный: " << (maze::isPerfectMaze(largeMaze) ? "да" : "нет");
    if (path2.has_value()) {
        std::cout << " | шагов " << start2 << " -> " << goal2 << ": " << (path2->size() - 1);
    }
    std::cout << '\n';

    return 0;
}
