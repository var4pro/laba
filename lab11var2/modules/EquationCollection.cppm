export module equations.collection;

import std;
export import equations.equation;

export namespace equations {

// Коллекция уравнений, работающая со всеми производными типами через общий контракт Equation.
// Единоличное владение через std::unique_ptr<Equation> (move-only).
class EquationCollection {
public:
    EquationCollection() = default;
    EquationCollection(const EquationCollection&) = delete;
    EquationCollection& operator=(const EquationCollection&) = delete;
    EquationCollection(EquationCollection&&) noexcept = default;
    EquationCollection& operator=(EquationCollection&&) noexcept = default;
    ~EquationCollection() = default;

    void add(std::unique_ptr<Equation> equation);

    [[nodiscard]] std::vector<std::vector<Complex>> solveAll() const;
    [[nodiscard]] std::vector<Complex> evaluateAll(const Complex& x) const;
    [[nodiscard]] std::vector<const Equation*> findByRoot(const Complex& x) const;

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] const Equation& at(std::size_t index) const;

private:
    std::vector<std::unique_ptr<Equation>> equations_;
};

} // namespace equations
