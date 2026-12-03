#include <zakayo/core/column.hpp>

namespace zakayo {

Column::Column(std::string_view name, DataType type) : name_(name), type_(type) {}

const std::string& Column::name() const noexcept {
    return name_;
}

void Column::rename(std::string_view newName) {
    name_ = newName;
}

DataType Column::type() const noexcept {
    return type_;
}

} // namespace zakayo
