module equations.complex;

import std;

namespace equations {

namespace {

double normalizeZero(double value) noexcept {
    return value == 0.0 ? 0.0 : value;
}

} // namespace

Complex::Complex(double real, double imag)
    : real_(normalizeZero(real)), imag_(normalizeZero(imag)) {
    if (!std::isfinite(real_) || !std::isfinite(imag_)) {
        throw std::invalid_argument(
            "Действительная и мнимая части комплексного числа должны быть конечными числами"
        );
    }
}

double Complex::real() const noexcept {
    return real_;
}

double Complex::imag() const noexcept {
    return imag_;
}

double Complex::abs() const {
    return std::hypot(real_, imag_);
}

Complex Complex::sqrt() const {
    const double r = abs();
    if (r == 0.0) {
        return Complex(0.0, 0.0);
    }

    // Численно устойчивая формула главного квадратного корня в C.
    if (real_ >= 0.0) {
        const double u = std::sqrt((r + real_) / 2.0);
        return Complex(u, imag_ / (2.0 * u));
    }

    const double absV = std::sqrt((r - real_) / 2.0);
    const double v = imag_ < 0.0 ? -absV : absV;
    return Complex(std::abs(imag_) / (2.0 * absV), v);
}

bool Complex::isZero() const {
    return *this == Complex(0.0, 0.0);
}

Complex Complex::operator-() const {
    return Complex(-real_, -imag_);
}

Complex operator+(const Complex& lhs, const Complex& rhs) {
    return Complex(lhs.real() + rhs.real(), lhs.imag() + rhs.imag());
}

Complex operator-(const Complex& lhs, const Complex& rhs) {
    return Complex(lhs.real() - rhs.real(), lhs.imag() - rhs.imag());
}

Complex operator*(const Complex& lhs, const Complex& rhs) {
    return Complex(
        lhs.real() * rhs.real() - lhs.imag() * rhs.imag(),
        lhs.real() * rhs.imag() + lhs.imag() * rhs.real()
    );
}

Complex operator/(const Complex& lhs, const Complex& rhs) {
    if (rhs.isZero()) {
        throw std::domain_error("Деление на ноль в комплексных числах недопустимо");
    }

    const double denom = rhs.real() * rhs.real() + rhs.imag() * rhs.imag();
    return Complex(
        (lhs.real() * rhs.real() + lhs.imag() * rhs.imag()) / denom,
        (lhs.imag() * rhs.real() - lhs.real() * rhs.imag()) / denom
    );
}

bool operator==(const Complex& lhs, const Complex& rhs) {
    const double diff = std::hypot(lhs.real() - rhs.real(), lhs.imag() - rhs.imag());
    const double scale = std::max(lhs.abs(), rhs.abs());
    return diff <= Complex::kAbsEpsilon + Complex::kRelEpsilon * scale;
}

bool operator!=(const Complex& lhs, const Complex& rhs) {
    return !(lhs == rhs);
}

std::ostream& operator<<(std::ostream& os, const Complex& value) {
    return os << '(' << value.real() << ", " << value.imag() << "i)";
}

} // namespace equations
