#include <zakayo/output/console.hpp>
#include <zakayo/core/table.hpp>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <utility>

namespace zakayo {

Table::Table(std::string_view name) : name_(name) {}

Table::Table(std::string_view name, std::filesystem::path structurePath,
             std::filesystem::path dataPath)
    : name_(name), structurePath_(std::move(structurePath)), dataPath_(std::move(dataPath)) {}

const std::string& Table::name() const noexcept {
    return name_;
}

void Table::rename(std::string_view newName) {
    name_ = newName;
}

void Table::addColumn(const Column& column) {
    columns_.push_back(column);
}

Column& Table::columnAt(int index) {
    return columns_.at(index);
}

const Column& Table::columnAt(int index) const {
    return columns_.at(index);
}

int Table::columnCount() const noexcept {
    return static_cast<int>(columns_.size());
}

const std::string& Table::columnName(int index) const {
    return columns_.at(index).name();
}

DataType Table::columnType(int index) const {
    return columns_.at(index).type();
}

void Table::removeColumn(int index) {
    columns_.erase(columns_.begin() + index);
}

int Table::rowCount() const noexcept {
    return static_cast<int>(rows_.size());
}

const std::vector<Row>& Table::rows() const noexcept {
    return rows_;
}

ValidationResult Table::validateRow(const Row& row) const {
    if (row.cellCount() != columnCount())
        return ValidationResult::CountMismatch;

    for (int columnIndex = 0; columnIndex < columnCount(); ++columnIndex) {
        const Cell& cell = row.cellAt(columnIndex);

        if (cell.isNull())
            continue;

        if (cell.type() != columns_.at(columnIndex).type()) {
            return ValidationResult::TypeMismatch;
        }
    }

    return ValidationResult::Ok;
}

ValidationResult Table::insertRow(const Row& row) {
    const ValidationResult result = validateRow(row);
    if (result != ValidationResult::Ok)
        return result;

    rows_.push_back(row);
    return ValidationResult::Ok;
}

Row* Table::rowAt(int rowIndex) {
    if (rowIndex >= 0 && std::cmp_less(rowIndex, rows_.size())) {
        return &rows_.at(rowIndex);
    }

    return nullptr;
}

const Row* Table::rowAt(int rowIndex) const {
    if (rowIndex >= 0 && std::cmp_less(rowIndex, rows_.size())) {
        return &rows_.at(rowIndex);
    }

    return nullptr;
}

void Table::removeRow(int rowIndex) {
    if (rowIndex < 0 || std::cmp_greater_equal(rowIndex, rows_.size())) {
        zakayo::out() << "Invalid row Index\n";
        return;
    }

    rows_.erase(rows_.begin() + rowIndex);
}

void Table::clearRows() noexcept {
    rows_.clear();
}

void Table::updateCell(int rowIndex, int columnIndex, const Cell& newValue) {
    if (rowIndex < 0 || std::cmp_greater_equal(rowIndex, rows_.size())) {
        zakayo::err() << "Invalid Row Index.\n";
        return;
    }

    if (columnIndex < 0 || std::cmp_greater_equal(columnIndex, columns_.size())) {
        zakayo::err() << "Invalid Column Index.\n";
        return;
    }

    // NULL is valid in every column, just as it is on INSERT.
    if (!newValue.isNull() && newValue.type() != columns_.at(columnIndex).type()) {
        zakayo::err() << "Type mismatch. Update Failed.\n";
        return;
    }

    rows_.at(rowIndex).setCell(columnIndex, newValue);

    zakayo::out() << "Cell update successfully.\n";
}

void Table::setStructurePath(std::filesystem::path path) {
    structurePath_ = std::move(path);
}

void Table::setDataPath(std::filesystem::path path) {
    dataPath_ = std::move(path);
}

bool Table::saveStructure() const {
    std::ofstream output(structurePath_);
    if (!output) {
        zakayo::err() << "Failed to open structure file.\n";
        return false;
    }

    output << name_ << "\n";

    for (const Column& column : columns_) {
        output << column.name() << " " << dataTypeName(column.type()) << "\n";
    }

    return true;
}

bool Table::loadStructure() {
    std::ifstream input(structurePath_);

    if (!input) {
        zakayo::err() << "Failed to open structure file.\n";
        return false;
    }

    columns_.clear();

    std::getline(input, name_);

    std::string columnName;
    std::string typeName;

    while (input >> columnName >> typeName) {
        DataType type;

        if (typeName == "INT")
            type = DataType::Int;
        else if (typeName == "DOUBLE")
            type = DataType::Double;
        else if (typeName == "STRING")
            type = DataType::String;
        else if (typeName == "BOOL")
            type = DataType::Bool;
        else if (typeName == "NULL")
            type = DataType::None;
        else {
            zakayo::err() << "Unknown data type: " << typeName << '\n';
            return false;
        }

        columns_.emplace_back(columnName, type);
    }

    return true;
}

bool Table::saveData() const {
    std::ofstream output(dataPath_);

    if (!output) {
        zakayo::err() << "Failed to open data file.\n";
        return false;
    }

    for (const Row& row : rows_) {
        for (int cellIndex = 0; cellIndex < row.cellCount(); ++cellIndex) {
            const Cell& cell = row.cellAt(cellIndex);

            if (cell.isString())
                output << "\"" << cell.asString() << "\"";
            else
                output << cell.toString();

            if (cellIndex != row.cellCount() - 1)
                output << ",";
        }

        output << "\n";
    }

    return true;
}

bool Table::loadData() {
    std::ifstream input(dataPath_);

    if (!input) {
        zakayo::err() << "Failed to open data file.\n";
        return false;
    }

    rows_.clear();

    std::string line;

    while (std::getline(input, line)) {
        std::stringstream lineStream(line);
        std::string value;

        Row row;
        int columnIndex = 0;

        while (std::getline(lineStream, value, ',') &&
               std::cmp_less(columnIndex, columns_.size())) {
            const DataType type = columns_.at(columnIndex).type();

            if (value == "NULL") {
                row.addCell(Cell());
                ++columnIndex;
                continue;
            }

            switch (type) {
                case DataType::Int: {
                    try {
                        row.addCell(Cell(std::stoi(value)));
                    }
                    catch (const std::exception&) {
                        zakayo::err() << "Invalid integer in legacy data file.\n";
                        return false;
                    }
                    break;
                }
                case DataType::Double: {
                    try {
                        row.addCell(Cell(std::stod(value)));
                    }
                    catch (const std::exception&) {
                        zakayo::err() << "Invalid floating-point value in legacy data file.\n";
                        return false;
                    }
                    break;
                }
                case DataType::String: {
                    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
                        value = value.substr(1, value.size() - 2);
                    }

                    row.addCell(Cell(value));
                    break;
                }
                case DataType::Bool: {
                    row.addCell(Cell(value == "1" || value == "true"));
                    break;
                }
                case DataType::None:
                default: break;
            }

            ++columnIndex;
        }

        if (validateRow(row) == ValidationResult::Ok)
            rows_.push_back(row);
    }

    return true;
}

} // namespace zakayo
