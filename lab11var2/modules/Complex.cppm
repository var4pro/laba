export module equations.complex;

import std;

export namespace equations {

// Иммутабельный класс комплексного числа (значение предметной области).
class Complex {
public:
    static constexpr double kAbsEpsilon = 1e-9;
    static constexpr double kRelEpsilon = 1e-12;

    // Допускает неявное преобразование из вещественного числа (R ⊂ C).
    Complex(double real = 0.0, double imag = 0.0);

    Complex(const Complex&) = default;
    Complex(Complex&&) noexcept = default;

    // Запрещаем присваивание для гарантии иммутабельности экземпляра на уровне компилятора.
    Complex& operator=(const Complex&) = delete;
    Complex& operator=(Complex&&) = delete;

    ~Complex() = default;

    [[nodiscard]] double real() const noexcept;
    [[nodiscard]] double imag() const noexcept;
    [[nodiscard]] double abs() const;
    [[nodiscard]] Complex sqrt() const;
    [[nodiscard]] bool isZero() const;

    [[nodiscard]] Complex operator-() const;

private:
    const double real_;
    const double imag_;
};

// Свободные операторы обеспечивают симметричность при смешанных операциях с double (например, 2.0 + z).
[[nodiscard]] Complex operator+(const Complex& lhs, const Complex& rhs);
[[nodiscard]] Complex operator-(const Complex& lhs, const Complex& rhs);
[[nodiscard]] Complex operator*(const Complex& lhs, const Complex& rhs);
[[nodiscard]] Complex operator/(const Complex& lhs, const Complex& rhs);

[[nodiscard]] bool operator==(const Complex& lhs, const Complex& rhs);
[[nodiscard]] bool operator!=(const Complex& lhs, const Complex& rhs);

std::ostream& operator<<(std::ostream& os, const Complex& value);

} // namespace equations
