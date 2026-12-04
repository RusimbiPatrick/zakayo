#pragma once

#include <zakayo/core/cell.hpp>
#include <zakayo/core/table.hpp>
#include <zakayo/parser/token.hpp>

#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace zakayo {

enum class ConditionKind {
    Comparison,
    Membership,
    Existence,
};

struct Condition {
    ConditionKind kind{ConditionKind::Comparison};
    int columnIndex{-1};
    TokenType comparison{TokenType::Unknown};
    Cell value;
    std::vector<Cell> values;
    bool negated{false};
    bool exists{false};
};

[[nodiscard]] bool evaluateCondition(const Cell& left, TokenType comparison, const Cell& right);

[[nodiscard]] bool evaluateCondition(const Row& row, const Condition& condition);

[[nodiscard]] bool evaluateConditions(const Row& row, std::span<const Condition> conditions,
                                      std::span<const TokenType> logicalOperators);

[[nodiscard]] std::vector<int> findMatchingRows(const Table& table, int columnIndex,
                                                TokenType comparison, const Cell& value);

[[nodiscard]] Cell computeAggregate(TokenType function, const Table& table,
                                    std::span<const int> rowIndexes, int columnIndex,
                                    bool countAll);

[[nodiscard]] std::optional<int> findColumnIndex(const Table& table, std::string_view columnName);

void requireTable(const Table* table, std::string_view tableName,
                  std::string_view databaseName = "");

} // namespace zakayo
