export module equations.linear;

import std;
export import equations.equation;

export namespace equations {

// Линейное уравнение вида ax + b = 0, где a != 0.
class LinearEquation final : public Equation {
public:
    LinearEquation(const Complex& a, const Complex& b);

    [[nodiscard]] const Complex& a() const noexcept;
    [[nodiscard]] const Complex& b() const noexcept;

    [[nodiscard]] Complex operator()(const Complex& x) const override;
    [[nodiscard]] std::vector<Complex> solve() const override;

private:
    const Complex a_;
    const Complex b_;
};

} // namespace equations
