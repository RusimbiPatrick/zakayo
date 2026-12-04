#include <zakayo/diagnostics/error.hpp>
#include <zakayo/query/evaluator.hpp>

#include <iterator>

namespace zakayo {

bool evaluateCondition(const Cell& left, TokenType comparison, const Cell& right) {
    switch (comparison) {
        case TokenType::EqualEqual: return left == right;
        case TokenType::NotEqual: return left != right;
        case TokenType::Greater: return left > right;
        case TokenType::Less: return left < right;
        case TokenType::GreaterEqual: return left >= right;
        case TokenType::LessEqual: return left <= right;
        default: return false;
    }
}

bool evaluateCondition(const Row& row, const Condition& condition) {
    switch (condition.kind) {
        case ConditionKind::Comparison:
            return evaluateCondition(row.cellAt(condition.columnIndex), condition.comparison,
                                     condition.value);
        case ConditionKind::Membership: {
            const Cell& cell = row.cellAt(condition.columnIndex);
            bool contains = false;

            for (const Cell& candidate : condition.values) {
                if (candidate == cell) {
                    contains = true;
                    break;
                }
            }

            return condition.negated ? !contains : contains;
        }
        case ConditionKind::Existence: return condition.exists != condition.negated;
    }

    return false;
}

bool evaluateConditions(const Row& row, std::span<const Condition> conditions,
                        std::span<const TokenType> logicalOperators) {
    if (conditions.empty())
        return true;

    bool result = evaluateCondition(row, conditions[0]);

    for (std::size_t conditionIndex = 1; conditionIndex < conditions.size(); ++conditionIndex) {
        const bool nextResult = evaluateCondition(row, conditions[conditionIndex]);

        if (logicalOperators[conditionIndex - 1] == TokenType::And) {
            result = result && nextResult;
        }
        else if (logicalOperators[conditionIndex - 1] == TokenType::Or) {
            result = result || nextResult;
        }
    }

    return result;
}

std::vector<int> findMatchingRows(const Table& table, int columnIndex, TokenType comparison,
                                  const Cell& value) {
    std::vector<int> matchingRows;
    const auto& rows = table.rows();

    for (int rowIndex = 0; rowIndex < std::ssize(rows); ++rowIndex) {
        const Cell& cell = rows.at(rowIndex).cellAt(columnIndex);

        if (evaluateCondition(cell, comparison, value)) {
            matchingRows.push_back(rowIndex);
        }
    }

    return matchingRows;
}

Cell computeAggregate(TokenType function, const Table& table, std::span<const int> rowIndexes,
                      int columnIndex, bool countAll) {
    const auto& rows = table.rows();

    switch (function) {
        case TokenType::Count: {
            if (countAll) {
                return Cell(static_cast<int>(rowIndexes.size()));
            }

            int nonNullCount = 0;

            for (const int rowIndex : rowIndexes) {
                if (!rows.at(rowIndex).cellAt(columnIndex).isNull())
                    ++nonNullCount;
            }

            return Cell(nonNullCount);
        }
        case TokenType::Sum: {
            double total = 0.0;

            for (const int rowIndex : rowIndexes) {
                const Cell& cell = rows.at(rowIndex).cellAt(columnIndex);

                if (cell.isNull())
                    continue;

                if (cell.isInt())
                    total += cell.asInt();
                else if (cell.isDouble())
                    total += cell.asDouble();
            }

            return Cell(total);
        }
        case TokenType::Avg: {
            double total = 0.0;
            int nonNullCount = 0;

            for (const int rowIndex : rowIndexes) {
                const Cell& cell = rows.at(rowIndex).cellAt(columnIndex);

                if (cell.isNull())
                    continue;

                if (cell.isInt())
                    total += cell.asInt();
                else if (cell.isDouble())
                    total += cell.asDouble();

                ++nonNullCount;
            }

            return Cell(nonNullCount == 0 ? 0.0 : total / nonNullCount);
        }
        case TokenType::Min:
        case TokenType::Max: {
            bool hasValue = false;
            Cell selectedValue;

            for (const int rowIndex : rowIndexes) {
                const Cell& cell = rows.at(rowIndex).cellAt(columnIndex);

                if (cell.isNull())
                    continue;

                const bool shouldReplace =
                    !hasValue ||
                    (function == TokenType::Min ? cell < selectedValue : cell > selectedValue);

                if (shouldReplace) {
                    selectedValue = cell;
                    hasValue = true;
                }
            }

            return hasValue ? selectedValue : Cell();
        }
        default: return Cell();
    }
}

std::optional<int> findColumnIndex(const Table& table, std::string_view columnName) {
    for (int columnIndex = 0; columnIndex < table.columnCount(); ++columnIndex) {
        if (std::string_view(table.columnName(columnIndex)) == columnName) {
            return columnIndex;
        }
    }

    return std::nullopt;
}

void requireTable(const Table* table, std::string_view tableName,
                  std::string_view databaseName) {
    if (table == nullptr) {
        throw RuntimeException(RuntimeError::TableNotFound, 0, 0, tableName, databaseName);
    }
}

} // namespace zakayo
