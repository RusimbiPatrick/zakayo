#include <zakayo/core/row.hpp>

#include <cstddef>

namespace zakayo {

void Row::addCell(const Cell& cell) {
    cells_.push_back(cell);
}

void Row::setCell(int index, const Cell& cell) {
    cells_.at(index) = cell;
}

const Cell& Row::cellAt(int index) const {
    return cells_.at(index);
}

int Row::cellCount() const noexcept {
    return static_cast<int>(cells_.size());
}

void Row::removeCell(int index) {
    cells_.erase(cells_.begin() + index);
}

std::string Row::toString() const {
    std::string result;

    for (std::size_t cellIndex = 0; cellIndex < cells_.size(); ++cellIndex) {
        result += cells_[cellIndex].toString();

        if (cellIndex != cells_.size() - 1)
            result += " | ";
    }

    return result;
}

} // namespace zakayo
