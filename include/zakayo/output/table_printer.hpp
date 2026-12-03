#pragma once

#include <zakayo/core/table.hpp>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace zakayo {

// Pads by byte count to preserve the engine's historical table layout for
// multi-byte UTF-8 values.
[[nodiscard]] std::string padRight(std::string_view text, int width);

void printPaddedCell(std::string_view text, int width);
void printBorder(std::span<const int> columnWidths);

[[nodiscard]] std::vector<int> computeColumnWidths(const Table& table,
                                                   std::span<const int> columnIndexes,
                                                   std::span<const std::string> columnAliases = {});

void printTable(const Table& table, std::span<const int> columnIndexes,
                std::span<const int> rowIndexes = {},
                std::span<const std::string> columnAliases = {}, bool distinct = false);

void printAggregate(std::string_view label, std::string_view value);

} // namespace zakayo
