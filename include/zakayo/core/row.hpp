#pragma once

#include <zakayo/core/cell.hpp>

#include <string>
#include <vector>

namespace zakayo {

class Row {
  public:
    void addCell(const Cell& cell);
    void setCell(int index, const Cell& cell);
    [[nodiscard]] const Cell& cellAt(int index) const;
    [[nodiscard]] int cellCount() const noexcept;
    void removeCell(int index);
    [[nodiscard]] std::string toString() const;

  private:
    std::vector<Cell> cells_;
};

} // namespace zakayo
