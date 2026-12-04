#include <zakayo/output/console.hpp>
#include <zakayo/output/table_printer.hpp>

#include <algorithm>
#include <format>
#include <iostream>
#include <set>
#include <string_view>

namespace zakayo {

std::string padRight(std::string_view text, int width) {
    // std::format's field width is display-width aware, which would change the
    // layout of multi-byte UTF-8 values. Pad by byte count to preserve the
    // engine's historical output exactly.
    const int padding = std::max(0, width - static_cast<int>(text.size()));
    return std::format("{}{}", text, std::string(static_cast<std::size_t>(padding), ' '));
}

void printPaddedCell(std::string_view text, int width) {
    zakayo::out() << std::format(" {} |", padRight(text, width));
}

void printBorder(std::span<const int> columnWidths) {
    for (const int width : columnWidths) {
        zakayo::out() << std::format("+{}-", std::string(width + 1, '-'));
    }

    zakayo::out() << "+\n";
}

std::vector<int> computeColumnWidths(const Table& table, std::span<const int> columnIndexes,
                                     std::span<const std::string> columnAliases) {
    std::vector<int> columnWidths(columnIndexes.size());

    for (std::size_t position = 0; position < columnIndexes.size(); ++position) {
        const std::string& headerName =
            (position < columnAliases.size() && !columnAliases[position].empty())
                ? columnAliases[position]
                : table.columnName(columnIndexes[position]);

        columnWidths[position] = static_cast<int>(headerName.length());
    }

    for (const Row& row : table.rows()) {
        for (std::size_t position = 0; position < columnIndexes.size(); ++position) {
            const int cellWidth =
                static_cast<int>(row.cellAt(columnIndexes[position]).toString().length());

            columnWidths[position] = std::max(cellWidth, columnWidths[position]);
        }
    }

    return columnWidths;
}

void printTable(const Table& table, std::span<const int> columnIndexes,
                std::span<const int> rowIndexes, std::span<const std::string> columnAliases,
                bool distinct) {
    const std::vector<int> columnWidths = computeColumnWidths(table, columnIndexes, columnAliases);

    printBorder(columnWidths);

    zakayo::out() << "|";
    for (std::size_t position = 0; position < columnIndexes.size(); ++position) {
        const std::string& columnName =
            (position < columnAliases.size() && !columnAliases[position].empty())
                ? columnAliases[position]
                : table.columnName(columnIndexes[position]);

        printPaddedCell(columnName, columnWidths[position]);
    }

    zakayo::out() << "\n";

    printBorder(columnWidths);

    const auto& allRows = table.rows();

    std::vector<int> rowOrder(rowIndexes.begin(), rowIndexes.end());

    std::set<std::vector<Cell>> seenRows;

    for (const int rowIndex : rowOrder) {
        const Row& row = allRows.at(rowIndex);

        if (distinct) {
            std::vector<Cell> rowValues;
            rowValues.reserve(columnIndexes.size());

            for (const int columnIndex : columnIndexes) {
                rowValues.push_back(row.cellAt(columnIndex));
            }

            if (!seenRows.insert(std::move(rowValues)).second)
                continue;
        }

        zakayo::out() << "|";

        for (std::size_t position = 0; position < columnIndexes.size(); ++position) {
            printPaddedCell(row.cellAt(columnIndexes[position]).toString(), columnWidths[position]);
        }

        zakayo::out() << "\n";
    }

    printBorder(columnWidths);
}

void printAggregate(std::string_view label, std::string_view value) {
    const int width = static_cast<int>(std::max(label.length(), value.length()));
    const std::string border = std::format("+{}+\n", std::string(width + 2, '-'));

    zakayo::out() << border;
    zakayo::out() << std::format("| {} |\n", padRight(label, width));
    zakayo::out() << border;
    zakayo::out() << std::format("| {} |\n", padRight(value, width));
    zakayo::out() << border;
}

} // namespace zakayo
