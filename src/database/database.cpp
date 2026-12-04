#include <zakayo/output/console.hpp>
#include <zakayo/database/database.hpp>

#include <zakayo/diagnostics/error.hpp>
#include <zakayo/storage/atomic_file.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <utility>

namespace zakayo {

namespace {

constexpr std::string_view kTablesDirectory = "tables";
constexpr std::string_view kDataDirectory = "data";
constexpr std::string_view kTableRegistryFile = "tables.meta";
constexpr std::string_view kSnapshotFile = "snapshot.zdb";
constexpr std::string_view kSnapshotHeader = "ZAKAYO-SNAPSHOT 1";
constexpr std::string_view kSnapshotFooter = "ZAKAYO-END";
constexpr std::size_t kMaximumSerializedItems = 100'000'000;

[[nodiscard]] int encodeType(DataType type) noexcept {
    switch (type) {
        case DataType::None: return 0;
        case DataType::Int: return 1;
        case DataType::Double: return 2;
        case DataType::String: return 3;
        case DataType::Bool: return 4;
    }

    return 0;
}

[[nodiscard]] bool decodeType(int code, DataType& type) noexcept {
    switch (code) {
        case 0: type = DataType::None; return true;
        case 1: type = DataType::Int; return true;
        case 2: type = DataType::Double; return true;
        case 3: type = DataType::String; return true;
        case 4: type = DataType::Bool; return true;
        default: return false;
    }
}

void appendLine(std::string& output, std::string_view value) {
    output.append(value);
    output.push_back('\n');
}

void appendLengthPrefixed(std::string& output, std::string_view value) {
    appendLine(output, std::to_string(value.size()));
    output.append(value);
    output.push_back('\n');
}

[[nodiscard]] bool readLine(std::istream& input, std::string& line) {
    if (!std::getline(input, line))
        return false;

    if (!line.empty() && line.back() == '\r')
        line.pop_back();

    return true;
}

[[nodiscard]] bool readCount(std::istream& input, std::size_t& value) {
    std::string line;
    if (!readLine(input, line) || line.empty())
        return false;

    try {
        const unsigned long long parsed = std::stoull(line);
        if (parsed > kMaximumSerializedItems)
            return false;

        value = static_cast<std::size_t>(parsed);
        return true;
    }
    catch (...) {
        return false;
    }
}

[[nodiscard]] bool readLengthPrefixed(std::istream& input, std::string& value) {
    std::size_t length = 0;

    if (!readCount(input, length))
        return false;

    value.resize(length);
    input.read(value.data(), static_cast<std::streamsize>(length));

    if (input.gcount() != static_cast<std::streamsize>(length))
        return false;

    char separator = '\0';
    input.get(separator);

    return separator == '\n';
}

[[nodiscard]] bool parseInteger(const std::string& text, int& value) {
    try {
        const long long parsed = std::stoll(text);
        if (parsed < std::numeric_limits<int>::min() ||
            parsed > std::numeric_limits<int>::max()) {
            return false;
        }

        value = static_cast<int>(parsed);
        return true;
    }
    catch (...) {
        return false;
    }
}

[[nodiscard]] bool parseDouble(const std::string& text, double& value) {
    try {
        value = std::stod(text);
        return true;
    }
    catch (...) {
        return false;
    }
}

} // namespace

Database::Database(std::string_view name, std::filesystem::path folderPath)
    : name_(name), folderPath_(std::move(folderPath)) {
    std::filesystem::create_directories(folderPath_ / kTablesDirectory);
    std::filesystem::create_directories(folderPath_ / kDataDirectory);
}

Database::Database(const Database& other)
    : name_(other.name_), tables_(other.tables_), folderPath_(other.folderPath_) {}

Database& Database::operator=(const Database& other) {
    if (this != &other) {
        name_ = other.name_;
        tables_ = other.tables_;
        folderPath_ = other.folderPath_;
    }

    return *this;
}

Database::Database(Database&& other) noexcept
    : name_(std::move(other.name_)), tables_(std::move(other.tables_)),
      folderPath_(std::move(other.folderPath_)) {}

Database& Database::operator=(Database&& other) noexcept {
    if (this != &other) {
        name_ = std::move(other.name_);
        tables_ = std::move(other.tables_);
        folderPath_ = std::move(other.folderPath_);
    }

    return *this;
}

const std::string& Database::name() const noexcept {
    return name_;
}

const std::filesystem::path& Database::folderPath() const noexcept {
    return folderPath_;
}

Table* Database::table(std::string_view tableName) {
    for (Table& currentTable : tables_) {
        if (std::string_view(currentTable.name()) == tableName) {
            return &currentTable;
        }
    }

    return nullptr;
}

const Table* Database::table(std::string_view tableName) const {
    for (const Table& currentTable : tables_) {
        if (std::string_view(currentTable.name()) == tableName) {
            return &currentTable;
        }
    }

    return nullptr;
}

bool Database::createTable(std::string_view tableName) {
    if (table(tableName) != nullptr)
        return false;

    const auto structurePath = folderPath_ / kTablesDirectory / std::format("{}.tbl", tableName);
    const auto dataPath = folderPath_ / kDataDirectory / std::format("{}.dat", tableName);

    tables_.emplace_back(tableName, structurePath, dataPath);

    return true;
}

void Database::dropTable(std::string_view tableName) {
    const auto tableIterator = std::ranges::find_if(tables_, [tableName](const Table& currentTable) {
        return std::string_view(currentTable.name()) == tableName;
    });

    if (tableIterator == tables_.end()) {
        zakayo::err() << "Table not found.\n";
        return;
    }

    tables_.erase(tableIterator);

    zakayo::out() << "Table dropped: " << tableName << "\n";
}

std::vector<std::string> Database::listTables() const {
    std::vector<std::string> names;
    names.reserve(tables_.size());

    for (const Table& currentTable : tables_) {
        names.push_back(currentTable.name());
    }

    return names;
}

std::shared_lock<std::shared_mutex> Database::readLock() const {
    return std::shared_lock<std::shared_mutex>(mutex_);
}

std::unique_lock<std::shared_mutex> Database::writeLock() {
    return std::unique_lock<std::shared_mutex>(mutex_);
}

void Database::swapState(Database& other) noexcept {
    using std::swap;

    swap(name_, other.name_);
    swap(tables_, other.tables_);
    swap(folderPath_, other.folderPath_);
}

std::string Database::serializeSnapshot() const {
    std::string output;
    output.reserve(256);

    appendLine(output, kSnapshotHeader);
    appendLine(output, name_);
    appendLine(output, std::to_string(tables_.size()));

    for (const Table& currentTable : tables_) {
        appendLine(output, currentTable.name());
        appendLine(output, std::to_string(currentTable.columnCount()));

        for (int columnIndex = 0; columnIndex < currentTable.columnCount(); ++columnIndex) {
            appendLine(output, currentTable.columnName(columnIndex));
            appendLine(output, std::to_string(encodeType(currentTable.columnType(columnIndex))));
        }

        appendLine(output, std::to_string(currentTable.rowCount()));

        for (const Row& row : currentTable.rows()) {
            appendLine(output, std::to_string(row.cellCount()));

            for (int cellIndex = 0; cellIndex < row.cellCount(); ++cellIndex) {
                const Cell& cell = row.cellAt(cellIndex);
                appendLine(output, std::to_string(encodeType(cell.type())));

                switch (cell.type()) {
                    case DataType::String: appendLengthPrefixed(output, cell.asString()); break;
                    case DataType::Int: appendLine(output, std::to_string(cell.asInt())); break;
                    case DataType::Double:
                        appendLine(output, std::format("{}", cell.asDouble()));
                        break;
                    case DataType::Bool: appendLine(output, cell.asBool() ? "1" : "0"); break;
                    case DataType::None: appendLine(output, ""); break;
                }
            }
        }
    }

    appendLine(output, kSnapshotFooter);
    return output;
}

bool Database::loadSnapshot() {
    std::ifstream input(folderPath_ / kSnapshotFile, std::ios::binary);
    if (!input)
        return false;

    std::string line;
    if (!readLine(input, line) || line != kSnapshotHeader)
        return false;

    std::string snapshotName;
    if (!readLine(input, snapshotName))
        return false;

    std::size_t tableCount = 0;
    if (!readCount(input, tableCount))
        return false;

    std::vector<Table> loadedTables;
    loadedTables.reserve(tableCount);

    for (std::size_t tableIndex = 0; tableIndex < tableCount; ++tableIndex) {
        std::string tableName;
        if (!readLine(input, tableName) || tableName.empty())
            return false;

        std::size_t columnCount = 0;
        if (!readCount(input, columnCount))
            return false;

        Table currentTable(tableName,
                           folderPath_ / kTablesDirectory / std::format("{}.tbl", tableName),
                           folderPath_ / kDataDirectory / std::format("{}.dat", tableName));

        for (std::size_t columnIndex = 0; columnIndex < columnCount; ++columnIndex) {
            std::string columnName;
            if (!readLine(input, columnName) || columnName.empty())
                return false;

            std::size_t typeCode = 0;
            if (!readCount(input, typeCode))
                return false;

            DataType type = DataType::None;
            if (!decodeType(static_cast<int>(typeCode), type) || type == DataType::None)
                return false;

            currentTable.addColumn(Column(columnName, type));
        }

        std::size_t rowCount = 0;
        if (!readCount(input, rowCount))
            return false;

        for (std::size_t rowIndex = 0; rowIndex < rowCount; ++rowIndex) {
            std::size_t cellCount = 0;
            if (!readCount(input, cellCount) || cellCount != columnCount)
                return false;

            Row row;

            for (std::size_t columnIndex = 0; columnIndex < columnCount; ++columnIndex) {
                std::size_t typeCode = 0;
                if (!readCount(input, typeCode))
                    return false;

                DataType type = DataType::None;
                if (!decodeType(static_cast<int>(typeCode), type))
                    return false;

                if (type != DataType::None &&
                    type != currentTable.columnType(static_cast<int>(columnIndex))) {
                    return false;
                }

                switch (type) {
                    case DataType::String: {
                        std::string value;
                        if (!readLengthPrefixed(input, value))
                            return false;

                        row.addCell(Cell(value));
                        break;
                    }
                    case DataType::Int: {
                        std::string value;
                        int parsed = 0;
                        if (!readLine(input, value) || !parseInteger(value, parsed))
                            return false;

                        row.addCell(Cell(parsed));
                        break;
                    }
                    case DataType::Double: {
                        std::string value;
                        double parsed = 0.0;
                        if (!readLine(input, value) || !parseDouble(value, parsed))
                            return false;

                        row.addCell(Cell(parsed));
                        break;
                    }
                    case DataType::Bool: {
                        std::string value;
                        if (!readLine(input, value) || (value != "0" && value != "1"))
                            return false;

                        row.addCell(Cell(value == "1"));
                        break;
                    }
                    case DataType::None: {
                        std::string emptyValue;
                        if (!readLine(input, emptyValue) || !emptyValue.empty())
                            return false;

                        row.addCell(Cell());
                        break;
                    }
                }
            }

            if (currentTable.insertRow(row) != ValidationResult::Ok)
                return false;
        }

        loadedTables.push_back(std::move(currentTable));
    }

    if (!readLine(input, line) || line != kSnapshotFooter)
        return false;

    tables_ = std::move(loadedTables);

    if (!snapshotName.empty())
        name_ = std::move(snapshotName);

    return true;
}

bool Database::loadLegacy() {
    const auto registryPath = folderPath_ / kTableRegistryFile;

    if (!std::filesystem::exists(registryPath))
        return false;

    std::ifstream input(registryPath);
    if (!input) {
        zakayo::err() << "Failed to open table registry.\n";
        return false;
    }

    std::vector<Table> loadedTables;
    std::string tableName;

    while (std::getline(input, tableName)) {
        if (tableName.empty())
            continue;

        const auto structurePath =
            folderPath_ / kTablesDirectory / std::format("{}.tbl", tableName);
        const auto dataPath = folderPath_ / kDataDirectory / std::format("{}.dat", tableName);

        Table currentTable(tableName, structurePath, dataPath);

        if (!currentTable.loadStructure() || !currentTable.loadData())
            return false;

        loadedTables.push_back(std::move(currentTable));
    }

    tables_ = std::move(loadedTables);
    return true;
}

void Database::load() {
    tables_.clear();

    const auto snapshotPath = folderPath_ / kSnapshotFile;

    if (std::filesystem::exists(snapshotPath)) {
        if (!loadSnapshot()) {
            throw RuntimeException(RuntimeError::PersistenceFailure, 0, 0, "LOAD",
                                   snapshotPath.string());
        }

        zakayo::out() << "Database loaded.\n";
        return;
    }

    if (!loadLegacy())
        return;

    zakayo::out() << "Database loaded.\n";
}

bool Database::save(bool announce) {
    const std::string snapshot = serializeSnapshot();

    if (!writeFileAtomically(folderPath_ / kSnapshotFile, snapshot))
        return false;

    if (announce)
        zakayo::out() << "Database saved.\n";

    return true;
}

} // namespace zakayo
