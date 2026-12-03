#pragma once

#include <zakayo/core/column.hpp>
#include <zakayo/core/data_type.hpp>
#include <zakayo/core/row.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace zakayo {

enum class ValidationResult {
    Ok,
    CountMismatch,
    TypeMismatch,
};

class Table {
  public:
    explicit Table(std::string_view name);
    Table(std::string_view name, std::filesystem::path structurePath,
          std::filesystem::path dataPath);

    [[nodiscard]] const std::string& name() const noexcept;
    void rename(std::string_view newName);

    void addColumn(const Column& column);
    [[nodiscard]] Column& columnAt(int index);
    [[nodiscard]] const Column& columnAt(int index) const;
    [[nodiscard]] int columnCount() const noexcept;
    [[nodiscard]] const std::string& columnName(int index) const;
    [[nodiscard]] DataType columnType(int index) const;
    void removeColumn(int index);

    [[nodiscard]] int rowCount() const noexcept;
    [[nodiscard]] const std::vector<Row>& rows() const noexcept;

    [[nodiscard]] ValidationResult insertRow(const Row& row);
    void updateCell(int rowIndex, int columnIndex, const Cell& newValue);
    [[nodiscard]] Row* rowAt(int rowIndex);
    [[nodiscard]] const Row* rowAt(int rowIndex) const;
    void removeRow(int rowIndex);
    void clearRows() noexcept;

    void setStructurePath(std::filesystem::path path);
    void setDataPath(std::filesystem::path path);

    bool saveStructure() const;
    bool loadStructure();
    bool saveData() const;
    bool loadData();

  private:
    [[nodiscard]] ValidationResult validateRow(const Row& row) const;

    std::string name_;
    std::vector<Column> columns_;
    std::vector<Row> rows_;
    std::filesystem::path structurePath_;
    std::filesystem::path dataPath_;
};

} // namespace zakayo
