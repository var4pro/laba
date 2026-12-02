export module equations.quadratic;

import std;
export import equations.equation;

export namespace equations {

// Квадратное уравнение вида ax^2 + bx + c = 0, где a != 0.
class QuadraticEquation final : public Equation {
public:
    QuadraticEquation(const Complex& a, const Complex& b, const Complex& c);

    [[nodiscard]] const Complex& a() const noexcept;
    [[nodiscard]] const Complex& b() const noexcept;
    [[nodiscard]] const Complex& c() const noexcept;

    [[nodiscard]] Complex operator()(const Complex& x) const override;
    [[nodiscard]] std::vector<Complex> solve() const override;

private:
    const Complex a_;
    const Complex b_;
    const Complex c_;
};

} // namespace equations
