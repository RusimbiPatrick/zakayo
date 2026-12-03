#pragma once

#include <string_view>

namespace zakayo {

enum class DataType {
    None,
    Int,
    Double,
    String,
    Bool,
};

[[nodiscard]] constexpr std::string_view dataTypeName(DataType type) noexcept {
    switch (type) {
        case DataType::None: return "NONE";
        case DataType::Int: return "INT";
        case DataType::Double: return "DOUBLE";
        case DataType::String: return "STRING";
        case DataType::Bool: return "BOOL";
    }

    return "NONE";
}

} // namespace zakayo
