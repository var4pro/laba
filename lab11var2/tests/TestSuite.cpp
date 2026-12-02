module equations.tests;

import std;
import equations;

namespace equations::tests {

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

bool rootSetsEqual(const std::vector<Complex>& actual, const std::vector<Complex>& expected) {
    if (actual.size() != expected.size()) {
        return false;
    }
    std::vector<bool> matched(expected.size(), false);
    for (const Complex& root : actual) {
        bool found = false;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (!matched[i] && root == expected[i]) {
                matched[i] = true;
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

void verifyRoots(const Equation& eq, const std::vector<Complex>& roots) {
    for (const Complex& root : roots) {
        expectEq(eq(root), Complex(0.0, 0.0));
        expect(eq.isRoot(root), "eq.isRoot(root)");
    }
}

// Тестовый класс для проверки OCP: добавляется без модификации Equation и EquationCollection.
class FactoredCubicEquation final : public Equation {
public:
    FactoredCubicEquation(Complex r1, Complex r2, Complex r3)
        : r1_(r1), r2_(r2), r3_(r3) {}

    Complex operator()(const Complex& x) const override {
        return (x - r1_) * (x - r2_) * (x - r3_);
    }

    std::vector<Complex> solve() const override {
        return { r1_, r2_, r3_ };
    }

private:
    const Complex r1_;
    const Complex r2_;
    const Complex r3_;
};

// Шпион для проверки, что findByRoot использует operator(), а не solve().
class SpyEquation final : public Equation {
public:
    explicit SpyEquation(const Complex& root) : root_(root) {}

    Complex operator()(const Complex& x) const override {
        ++evalCalls_;
        return x - root_;
    }

    std::vector<Complex> solve() const override {
        ++solveCalls_;
        return { root_ };
    }

    [[nodiscard]] std::size_t evalCalls() const noexcept { return evalCalls_; }
    [[nodiscard]] std::size_t solveCalls() const noexcept { return solveCalls_; }

private:
    const Complex root_;
    mutable std::size_t evalCalls_ = 0;
    mutable std::size_t solveCalls_ = 0;
};

void testComplexCreationAndImmutability() {
    static_assert(!std::is_copy_assignable_v<Complex>);
    static_assert(!std::is_move_assignable_v<Complex>);
    static_assert(std::is_copy_constructible_v<Complex>);
    static_assert(!std::is_copy_assignable_v<Equation>);
    static_assert(!std::is_move_assignable_v<Equation>);

    const Complex zero;
    expectEq(zero.real(), 0.0);
    expectEq(zero.imag(), 0.0);
    expect(zero.isZero(), "zero.isZero()");

    const Complex realOnly = 4.5;
    expectEq(realOnly.real(), 4.5);
    expectEq(realOnly.imag(), 0.0);

    const Complex negZero(-0.0, -0.0);
    expect(!std::signbit(negZero.real()) && !std::signbit(negZero.imag()), "нормализация -0.0");

    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    expectThrows<std::invalid_argument>([nan] { (void)Complex(nan, 0.0); }, "NaN в real");
    expectThrows<std::invalid_argument>([nan] { (void)Complex(0.0, nan); }, "NaN в imag");
    expectThrows<std::invalid_argument>([inf] { (void)Complex(inf, 1.0); }, "+Inf в real");
    expectThrows<std::invalid_argument>([inf] { (void)Complex(1.0, -inf); }, "-Inf в imag");

    const Complex maxVal(1e308, 0.0);
    expectThrows<std::invalid_argument>([maxVal] { (void)(maxVal + maxVal); }, "переполнение +");
    const Complex bigVal(1e200, 0.0);
    expectThrows<std::invalid_argument>([bigVal] { (void)(bigVal * bigVal); }, "переполнение *");
}

void testComplexOperatorsAndMath() {
    const Complex a(3.0, 4.0);
    const Complex b(1.0, -2.0);

    expectEq(a + b, Complex(4.0, 2.0));
    expectEq(a - b, Complex(2.0, 6.0));
    expectEq(a * b, Complex(11.0, -2.0));
    expectEq(a / b, Complex(-1.0, 2.0));
    expectEq(-a, Complex(-3.0, -4.0));

    // Исходные иммутабельные объекты не изменились; симметричные операции с double.
    expectEq(a.real(), 3.0);
    expectEq(a.imag(), 4.0);
    expectEq(2.0 + a, Complex(5.0, 4.0));
    expectEq(2.0 - a, Complex(-1.0, -4.0));
    expectEq(2.0 * a, Complex(6.0, 8.0));
    expectEq(25.0 / a, Complex(3.0, -4.0));

    expectThrows<std::domain_error>([a] { (void)(a / Complex(0.0, 0.0)); }, "деление на 0+0i");
    expectThrows<std::domain_error>([a] { (void)(a / 0.0); }, "деление на 0.0");
    expectThrows<std::domain_error>([a] { (void)(a / Complex(1e-12, -1e-12)); }, "деление на ~0");

    // Сравнение с учётом погрешности.
    const Complex almostA(3.0 + 1e-12, 4.0 - 1e-12);
    expect(a == almostA && !(a != almostA), "a == almostA");
    expect(a != b && !(a == b), "a != b");
    expect(Complex(1e-12, -1e-12).isZero() && !Complex(1e-6, 0.0).isZero(), "isZero граница");

    // abs() и sqrt() во всех квадрантах.
    expect(std::abs(a.abs() - 5.0) < 1e-12, "|3 + 4i| == 5");
    expectEq(Complex(0.0, 0.0).sqrt(), Complex(0.0, 0.0));
    expectEq(Complex(-4.0, 0.0).sqrt(), Complex(0.0, 2.0));
    for (const Complex& z : { Complex(3.0, 4.0), Complex(-3.0, 4.0), Complex(-3.0, -4.0), Complex(3.0, -4.0) }) {
        const Complex root = z.sqrt();
        expectEq(root * root, z);
        expect(root.real() >= 0.0, "главная ветвь sqrt");
    }
}

void testLinearEquation() {
    expectThrows<std::invalid_argument>([] { (void)LinearEquation(0.0, 5.0); }, "a = 0");
    expectThrows<std::invalid_argument>([] { (void)LinearEquation(Complex(1e-12, 1e-12), 1.0); }, "a ~ 0");

    const LinearEquation eq1(2.0, -4.0);
    expectEq(eq1.a(), Complex(2.0));
    expectEq(eq1.b(), Complex(-4.0));
    expect(rootSetsEqual(eq1.solve(), { Complex(2.0) }), "2x - 4 = 0");
    verifyRoots(eq1, eq1.solve());
    expectEq(eq1(Complex(1.0, 2.0)), Complex(-2.0, 4.0));
    expect(!eq1.isRoot(Complex(3.0)), "3 не корень");

    const LinearEquation eqZeroB(3.0, 0.0);
    expect(rootSetsEqual(eqZeroB.solve(), { Complex(0.0) }), "3x = 0");

    const LinearEquation eqFrac(3.0, -1.0);
    verifyRoots(eqFrac, eqFrac.solve());

    // Комплексные коэффициенты: (1 + i)x + (2 - 4i) = 0 => x = 1 + 3i.
    const LinearEquation eqComplex(Complex(1.0, 1.0), Complex(2.0, -4.0));
    expect(rootSetsEqual(eqComplex.solve(), { Complex(1.0, 3.0) }), "комплексное линейное");
    verifyRoots(eqComplex, eqComplex.solve());
}

void testQuadraticEquation() {
    expectThrows<std::invalid_argument>([] { (void)QuadraticEquation(0.0, 2.0, 1.0); }, "a = 0");
    expectThrows<std::invalid_argument>([] { (void)QuadraticEquation(Complex(1e-12, 0.0), 2.0, 1.0); }, "a ~ 0");

    // D > 0: x^2 - 5x + 6 = 0 => {2, 3}.
    const QuadraticEquation eqTwoReal(1.0, -5.0, 6.0);
    expectEq(eqTwoReal.a(), Complex(1.0));
    expectEq(eqTwoReal.b(), Complex(-5.0));
    expectEq(eqTwoReal.c(), Complex(6.0));
    expect(rootSetsEqual(eqTwoReal.solve(), { Complex(2.0), Complex(3.0) }), "D > 0");
    verifyRoots(eqTwoReal, eqTwoReal.solve());
    expectEq(eqTwoReal(Complex(1.0, 1.0)), Complex(1.0, -3.0));
    expect(!eqTwoReal.isRoot(Complex(4.0)), "4 не корень");

    // Иррациональные корни: x^2 - 2 = 0.
    const QuadraticEquation eqIrrational(1.0, 0.0, -2.0);
    expect(rootSetsEqual(eqIrrational.solve(), { Complex(std::sqrt(2.0)), Complex(-std::sqrt(2.0)) }), "sqrt(2)");
    verifyRoots(eqIrrational, eqIrrational.solve());

    // D == 0 (точный и с погрешностью double).
    const QuadraticEquation eqRepeated(1.0, -4.0, 4.0);
    expectEq(eqRepeated.solve().size(), 1uz);
    expect(rootSetsEqual(eqRepeated.solve(), { Complex(2.0) }), "D == 0");

    const QuadraticEquation eqRepeatedFloat(0.1, -0.2, 0.1);
    expectEq(eqRepeatedFloat.solve().size(), 1uz);
    expect(rootSetsEqual(eqRepeatedFloat.solve(), { Complex(1.0) }), "D == 0 float");

    // D < 0: x^2 + 1 = 0 и x^2 + 2x + 5 = 0.
    const QuadraticEquation eqImag(1.0, 0.0, 1.0);
    expect(rootSetsEqual(eqImag.solve(), { Complex(0.0, 1.0), Complex(0.0, -1.0) }), "x^2 + 1 = 0");
    verifyRoots(eqImag, eqImag.solve());

    const QuadraticEquation eqConj(1.0, 2.0, 5.0);
    expect(rootSetsEqual(eqConj.solve(), { Complex(-1.0, 2.0), Complex(-1.0, -2.0) }), "x^2 + 2x + 5 = 0");

    // Пограничные: 5x^2 = 0, малый различимый дискриминант, кратный и общий комплексные случаи.
    const QuadraticEquation eqZero(5.0, 0.0, 0.0);
    expect(rootSetsEqual(eqZero.solve(), { Complex(0.0) }), "5x^2 = 0");

    const QuadraticEquation eqSmall(1.0, 0.0, 1e-10);
    expect(rootSetsEqual(eqSmall.solve(), { Complex(0.0, 1e-5), Complex(0.0, -1e-5) }), "x^2 + 1e-10 = 0");

    const QuadraticEquation eqRepComplex(1.0, Complex(-2.0, -4.0), Complex(-3.0, 4.0));
    expectEq(eqRepComplex.solve().size(), 1uz);
    expect(rootSetsEqual(eqRepComplex.solve(), { Complex(1.0, 2.0) }), "кратный комплексный корень");

    const Complex a(1.0, 1.0);
    const Complex b(-2.0, 3.0);
    const Complex c(1.0, -4.0);
    const QuadraticEquation eqGeneral(a, b, c);
    const auto roots = eqGeneral.solve();
    expectEq(roots.size(), 2uz);
    verifyRoots(eqGeneral, roots);
    expectEq(roots[0] + roots[1], -b / a);
    expectEq(roots[0] * roots[1], c / a);
}

void testCollectionPolymorphismAndErrors() {
    static_assert(!std::is_copy_constructible_v<EquationCollection>);
    static_assert(std::is_move_constructible_v<EquationCollection>);

    EquationCollection collection;
    expect(collection.empty() && collection.size() == 0uz, "пустая коллекция");
    expect(collection.solveAll().empty(), "solveAll пустой");
    expect(collection.evaluateAll(Complex(1.0, 2.0)).empty(), "evaluateAll пустой");
    expect(collection.findByRoot(Complex(0.0)).empty(), "findByRoot пустой");
    expectThrows<std::invalid_argument>([&collection] { collection.add(nullptr); }, "add(nullptr)");
    expectThrows<std::out_of_range>([&collection] { (void)collection.at(0); }, "at(0) пустой");

    collection.add(std::make_unique<LinearEquation>(1.0, -2.0));                // корень: 2
    collection.add(std::make_unique<QuadraticEquation>(1.0, -5.0, 6.0));        // корни: 2, 3
    collection.add(std::make_unique<QuadraticEquation>(1.0, 0.0, 1.0));         // корни: i, -i
    collection.add(std::make_unique<LinearEquation>(1.0, Complex(0.0, -1.0)));  // корень: i

    expect(!collection.empty() && collection.size() == 4uz, "размер 4");
    expectThrows<std::out_of_range>([&collection] { (void)collection.at(4); }, "at(4) вне границ");

    const auto solutions = collection.solveAll();
    expectEq(solutions.size(), 4uz);
    expect(rootSetsEqual(solutions[0], { Complex(2.0) }), "solveAll[0]");
    expect(rootSetsEqual(solutions[1], { Complex(2.0), Complex(3.0) }), "solveAll[1]");
    expect(rootSetsEqual(solutions[2], { Complex(0.0, 1.0), Complex(0.0, -1.0) }), "solveAll[2]");
    expect(rootSetsEqual(solutions[3], { Complex(0.0, 1.0) }), "solveAll[3]");
    for (std::size_t i = 0; i < collection.size(); ++i) {
        verifyRoots(collection.at(i), solutions[i]);
    }

    const auto vals = collection.evaluateAll(Complex(1.0, 1.0));
    expectEq(vals[0], Complex(-1.0, 1.0));
    expectEq(vals[1], Complex(1.0, -3.0));
    expectEq(vals[2], Complex(1.0, 2.0));
    expectEq(vals[3], Complex(1.0, 0.0));

    const auto withRoot2 = collection.findByRoot(Complex(2.0));
    expectEq(withRoot2.size(), 2uz);
    expectEq(withRoot2[0], &collection.at(0));
    expectEq(withRoot2[1], &collection.at(1));

    const auto withRootI = collection.findByRoot(Complex(0.0, 1.0));
    expectEq(withRootI.size(), 2uz);
    expectEq(withRootI[0], &collection.at(2));
    expectEq(withRootI[1], &collection.at(3));

    expect(collection.findByRoot(Complex(42.0, -7.0)).empty(), "нет совпадений");

    EquationCollection moved(std::move(collection));
    expectEq(moved.size(), 4uz);
    expectEq(moved.findByRoot(Complex(3.0)).size(), 1uz);
}

void testFindByRootUsesFunctorAndOcp() {
    auto spy = std::make_unique<SpyEquation>(Complex(2.0, -1.0));
    const SpyEquation* spyPtr = spy.get();

    EquationCollection spyCollection;
    spyCollection.add(std::move(spy));
    expectEq(spyCollection.findByRoot(Complex(2.0, -1.0)).size(), 1uz);
    expect(spyCollection.findByRoot(Complex(0.0)).empty(), "не корень SpyEquation");
    expectEq(spyPtr->evalCalls(), 2uz);
    expectEq(spyPtr->solveCalls(), 0uz);

    // OCP: новый тип уравнения работает с EquationCollection без модификации базовых классов.
    EquationCollection ocpCollection;
    ocpCollection.add(std::make_unique<LinearEquation>(1.0, -2.0));
    ocpCollection.add(std::make_unique<QuadraticEquation>(1.0, -5.0, 6.0));
    ocpCollection.add(std::make_unique<FactoredCubicEquation>(2.0, Complex(-1.0, 1.0), Complex(-1.0, -1.0)));

    const auto allRoots = ocpCollection.solveAll();
    expectEq(allRoots[2].size(), 3uz);
    verifyRoots(ocpCollection.at(2), allRoots[2]);
    expectEq(ocpCollection.findByRoot(Complex(2.0)).size(), 3uz);
    expectEq(ocpCollection.findByRoot(Complex(-1.0, 1.0)).size(), 1uz);
    expectEq(ocpCollection.findByRoot(Complex(-1.0, 1.0))[0], &ocpCollection.at(2));
}

} // namespace

int runAllTests() {
    const std::array<std::pair<std::string_view, void (*)()>, 6> tests{{
        { "Complex: создание, иммутабельность, NaN/Inf и переполнение", testComplexCreationAndImmutability },
        { "Complex: операторы (+, -, *, /, ==, !=, -z), abs и sqrt", testComplexOperatorsAndMath },
        { "LinearEquation: инвариант a != 0, решение, функтор () и isRoot", testLinearEquation },
        { "QuadraticEquation: a != 0, D > 0 / D == 0 / D < 0 и комплексные коэффициенты", testQuadraticEquation },
        { "EquationCollection: полиморфизм, пустая коллекция, ошибки и перемещение", testCollectionPolymorphismAndErrors },
        { "EquationCollection: контракт findByRoot (Spy) и расширение по OCP", testFindByRootUsesFunctorAndOcp },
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

} // namespace equations::tests
