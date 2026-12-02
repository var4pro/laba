module equations.quadratic;

import std;

namespace equations {

QuadraticEquation::QuadraticEquation(const Complex& a, const Complex& b, const Complex& c)
    : a_(a), b_(b), c_(c) {
    if (a_.isZero()) {
        throw std::invalid_argument(
            "Коэффициент 'a' квадратного уравнения не может быть равен нулю"
        );
    }
}

const Complex& QuadraticEquation::a() const noexcept {
    return a_;
}

const Complex& QuadraticEquation::b() const noexcept {
    return b_;
}

const Complex& QuadraticEquation::c() const noexcept {
    return c_;
}

Complex QuadraticEquation::operator()(const Complex& x) const {
    return (a_ * x + b_) * x + c_;
}

std::vector<Complex> QuadraticEquation::solve() const {
    const Complex bSquared = b_ * b_;
    const Complex fourAC = Complex(4.0) * a_ * c_;
    const Complex discriminant = bSquared - fourAC;
    const Complex twoA = Complex(2.0) * a_;

    const double discScale = std::max(bSquared.abs(), fourAC.abs());
    if (discriminant.abs() <= Complex::kRelEpsilon * discScale) {
        return { -b_ / twoA };
    }

    const Complex sqrtD = discriminant.sqrt();
    const Complex root1 = (-b_ + sqrtD) / twoA;
    const Complex root2 = (-b_ - sqrtD) / twoA;

    if (root1 == root2) {
        return { -b_ / twoA };
    }
    return { root1, root2 };
}

} // namespace equations
