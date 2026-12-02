module equations.collection;

import std;

namespace equations {

void EquationCollection::add(std::unique_ptr<Equation> equation) {
    if (!equation) {
        throw std::invalid_argument("Нельзя добавить пустой указатель (nullptr) в коллекцию уравнений");
    }
    equations_.push_back(std::move(equation));
}

std::vector<std::vector<Complex>> EquationCollection::solveAll() const {
    std::vector<std::vector<Complex>> allRoots;
    allRoots.reserve(equations_.size());
    for (const auto& equation : equations_) {
        allRoots.push_back(equation->solve());
    }
    return allRoots;
}

std::vector<Complex> EquationCollection::evaluateAll(const Complex& x) const {
    std::vector<Complex> values;
    values.reserve(equations_.size());
    for (const auto& equation : equations_) {
        values.push_back((*equation)(x));
    }
    return values;
}

std::vector<const Equation*> EquationCollection::findByRoot(const Complex& x) const {
    std::vector<const Equation*> matching;
    for (const auto& equation : equations_) {
        if (equation->isRoot(x)) {
            matching.push_back(equation.get());
        }
    }
    return matching;
}

std::size_t EquationCollection::size() const noexcept {
    return equations_.size();
}

bool EquationCollection::empty() const noexcept {
    return equations_.empty();
}

const Equation& EquationCollection::at(std::size_t index) const {
    if (index >= equations_.size()) {
        throw std::out_of_range("Индекс уравнения выходит за пределы коллекции");
    }
    return *equations_[index];
}

} // namespace equations
