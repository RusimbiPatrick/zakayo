#include <zakayo/core/cell.hpp>

#include <string>
#include <type_traits>
#include <variant>

namespace zakayo {

Cell::Cell(int value) : value_(value) {}

Cell::Cell(double value) : value_(value) {}

Cell::Cell(const char* value) : value_(value != nullptr ? std::string(value) : std::string{}) {}

Cell::Cell(std::string_view value) : value_(std::string(value)) {}

Cell::Cell(bool value) : value_(value) {}

DataType Cell::type() const noexcept {
    return std::visit(
        [](const auto& stored) -> DataType {
            using Stored = std::decay_t<decltype(stored)>;

            if constexpr (std::is_same_v<Stored, std::monostate>) {
                return DataType::None;
            }
            else if constexpr (std::is_same_v<Stored, int>) {
                return DataType::Int;
            }
            else if constexpr (std::is_same_v<Stored, double>) {
                return DataType::Double;
            }
            else if constexpr (std::is_same_v<Stored, std::string>) {
                return DataType::String;
            }
            else {
                return DataType::Bool;
            }
        },
        value_);
}

bool Cell::isNull() const noexcept {
    return std::holds_alternative<std::monostate>(value_);
}

int Cell::asInt() const noexcept {
    const auto* stored = std::get_if<int>(&value_);
    return stored != nullptr ? *stored : 0;
}

double Cell::asDouble() const noexcept {
    const auto* stored = std::get_if<double>(&value_);
    return stored != nullptr ? *stored : 0.0;
}

std::string Cell::asString() const {
    const auto* stored = std::get_if<std::string>(&value_);
    return stored != nullptr ? *stored : std::string{};
}

bool Cell::asBool() const noexcept {
    const auto* stored = std::get_if<bool>(&value_);
    return stored != nullptr ? *stored : false;
}

bool Cell::isInt() const noexcept {
    return std::holds_alternative<int>(value_);
}

bool Cell::isDouble() const noexcept {
    return std::holds_alternative<double>(value_);
}

bool Cell::isString() const noexcept {
    return std::holds_alternative<std::string>(value_);
}

bool Cell::isBool() const noexcept {
    return std::holds_alternative<bool>(value_);
}

void Cell::setInt(int value) {
    value_ = value;
}

void Cell::setDouble(double value) {
    value_ = value;
}

void Cell::setString(std::string_view value) {
    value_ = std::string(value);
}

void Cell::setBool(bool value) {
    value_ = value;
}

void Cell::setNull() {
    value_ = std::monostate{};
}

std::string Cell::toString() const {
    return std::visit(
        [](const auto& stored) -> std::string {
            using Stored = std::decay_t<decltype(stored)>;

            if constexpr (std::is_same_v<Stored, std::monostate>) {
                return "NULL";
            }
            else if constexpr (std::is_same_v<Stored, int>) {
                return std::to_string(stored);
            }
            else if constexpr (std::is_same_v<Stored, double>) {
                return std::to_string(stored);
            }
            else if constexpr (std::is_same_v<Stored, std::string>) {
                return stored;
            }
            else {
                return stored ? "true" : "false";
            }
        },
        value_);
}

bool Cell::operator==(const Cell& other) const {
    if (isNull() || other.isNull())
        return false;

    return value_ == other.value_;
}

bool Cell::operator!=(const Cell& other) const {
    if (isNull() || other.isNull())
        return false;

    return !(*this == other);
}

bool Cell::operator<(const Cell& other) const {
    if (isNull() || other.isNull())
        return false;

    if (value_.index() != other.value_.index()) {
        return type() < other.type();
    }

    return value_ < other.value_;
}

bool Cell::operator>(const Cell& other) const {
    return other < *this;
}

bool Cell::operator<=(const Cell& other) const {
    if (isNull() || other.isNull())
        return false;

    return !(other < *this);
}

bool Cell::operator>=(const Cell& other) const {
    if (isNull() || other.isNull())
        return false;

    return !(*this < other);
}

} // namespace zakayo
