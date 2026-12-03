#pragma once

#include <zakayo/core/data_type.hpp>

#include <string>
#include <string_view>
#include <variant>

namespace zakayo {

class Cell {
  public:
    Cell() = default;
    Cell(int value);
    Cell(double value);
    Cell(const char* value);
    Cell(std::string_view value);
    Cell(bool value);

    [[nodiscard]] DataType type() const noexcept;
    [[nodiscard]] bool isNull() const noexcept;

    [[nodiscard]] int asInt() const noexcept;
    [[nodiscard]] double asDouble() const noexcept;
    [[nodiscard]] std::string asString() const;
    [[nodiscard]] bool asBool() const noexcept;

    [[nodiscard]] bool isInt() const noexcept;
    [[nodiscard]] bool isDouble() const noexcept;
    [[nodiscard]] bool isString() const noexcept;
    [[nodiscard]] bool isBool() const noexcept;

    void setInt(int value);
    void setDouble(double value);
    void setString(std::string_view value);
    void setBool(bool value);
    void setNull();

    [[nodiscard]] std::string toString() const;

    [[nodiscard]] bool operator==(const Cell& other) const;
    [[nodiscard]] bool operator!=(const Cell& other) const;
    [[nodiscard]] bool operator<(const Cell& other) const;
    [[nodiscard]] bool operator>(const Cell& other) const;
    [[nodiscard]] bool operator<=(const Cell& other) const;
    [[nodiscard]] bool operator>=(const Cell& other) const;

  private:
    using Value = std::variant<std::monostate, int, double, std::string, bool>;

    Value value_{};
};

} // namespace zakayo
