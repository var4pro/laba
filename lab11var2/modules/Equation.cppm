export module equations.equation;

import std;
export import equations.complex;

export namespace equations {

// Абстрактный базовый класс математического уравнения f(x) = 0.
class Equation {
public:
    virtual ~Equation() = default;

    // Вычисляет значение функции f(x) в комплексной точке x (объект является функтором).
    [[nodiscard]] virtual Complex operator()(const Complex& x) const = 0;

    // Решает уравнение f(x) = 0 и возвращает множество его комплексных корней.
    [[nodiscard]] virtual std::vector<Complex> solve() const = 0;

    // Проверяет, является ли x корнем уравнения через условие f(x) == 0 с вызовом operator().
    [[nodiscard]] bool isRoot(const Complex& x) const {
        return (*this)(x) == Complex(0.0, 0.0);
    }

protected:
    Equation() = default;
    Equation(const Equation&) = default;
    Equation(Equation&&) noexcept = default;

    // Запрещаем присваивание по базовому типу для предотвращения срезки (object slicing).
    Equation& operator=(const Equation&) = delete;
    Equation& operator=(Equation&&) = delete;
};

} // namespace equations
