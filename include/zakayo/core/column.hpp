#pragma once

#include <zakayo/core/data_type.hpp>

#include <string>
#include <string_view>

namespace zakayo {

class Column {
  public:
    Column(std::string_view name, DataType type);

    [[nodiscard]] const std::string& name() const noexcept;
    void rename(std::string_view newName);
    [[nodiscard]] DataType type() const noexcept;

  private:
    std::string name_;
    DataType type_;
};

} // namespace zakayo
