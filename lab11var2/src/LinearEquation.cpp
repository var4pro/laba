module equations.linear;

import std;

namespace equations {

LinearEquation::LinearEquation(const Complex& a, const Complex& b)
    : a_(a), b_(b) {
    if (a_.isZero()) {
        throw std::invalid_argument(
            "Коэффициент 'a' линейного уравнения не может быть равен нулю"
        );
    }
}

const Complex& LinearEquation::a() const noexcept {
    return a_;
}

const Complex& LinearEquation::b() const noexcept {
    return b_;
}

Complex LinearEquation::operator()(const Complex& x) const {
    return a_ * x + b_;
}

std::vector<Complex> LinearEquation::solve() const {
    return { -b_ / a_ };
}

} // namespace equations
