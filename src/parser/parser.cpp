#include <zakayo/output/console.hpp>
#include <zakayo/diagnostics/error.hpp>
#include <zakayo/output/table_printer.hpp>
#include <zakayo/parser/parser.hpp>
#include <zakayo/query/evaluator.hpp>

#include <algorithm>
#include <format>
#include <iostream>
#include <iterator>
#include <map>
#include <numeric>
#include <optional>
#include <ranges>
#include <string_view>

namespace zakayo {

namespace {

[[nodiscard]] bool isAggregateFunction(TokenType type) noexcept {
    return type == TokenType::Count || type == TokenType::Avg || type == TokenType::Sum ||
           type == TokenType::Min || type == TokenType::Max;
}

[[nodiscard]] std::vector<int> allRowIndexes(const Table& table) {
    std::vector<int> rowIndexes(static_cast<std::size_t>(table.rowCount()));
    std::iota(rowIndexes.begin(), rowIndexes.end(), 0);
    return rowIndexes;
}

[[nodiscard]] std::vector<int> applyLimit(std::vector<int> rowIndexes, std::optional<int> limit) {
    if (limit && *limit >= 0 && static_cast<std::size_t>(*limit) < rowIndexes.size()) {
        rowIndexes.resize(static_cast<std::size_t>(*limit));
    }

    return rowIndexes;
}

struct GroupKeyLess {
    [[nodiscard]] bool operator()(const std::vector<Cell>& left,
                                  const std::vector<Cell>& right) const {
        return std::lexicographical_compare(left.begin(), left.end(), right.begin(), right.end(),
                                            [](const Cell& leftCell, const Cell& rightCell) {
                                                if (leftCell.isNull() != rightCell.isNull())
                                                    return leftCell.isNull();

                                                if (leftCell.isNull())
                                                    return false;

                                                if (leftCell.type() != rightCell.type())
                                                    return leftCell.type() < rightCell.type();

                                                return leftCell < rightCell;
                                            });
    }
};

} // namespace

Parser::Parser(std::string_view input, int startLine) : tokenizer_(input, startLine) {
    currentToken_ = tokenizer_.nextToken();
}

void Parser::advance() {
    if (hasBufferedToken_) {
        currentToken_ = std::move(bufferedToken_);
        hasBufferedToken_ = false;
        return;
    }

    currentToken_ = tokenizer_.nextToken();
}

Token Parser::peekToken() {
    if (!hasBufferedToken_) {
        bufferedToken_ = tokenizer_.nextToken();
        hasBufferedToken_ = true;
    }

    return bufferedToken_;
}

bool Parser::match(TokenType type) const noexcept {
    return currentToken_.type() == type;
}

void Parser::consume(TokenType expected) {
    if (!match(expected)) {
        throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                              currentToken_.column(), currentToken_.lexeme(),
                              tokenTypeName(expected));
    }

    advance();
}

DataType Parser::parseDataType() {
    if (match(TokenType::Int)) {
        advance();
        return DataType::Int;
    }

    if (match(TokenType::Double)) {
        advance();
        return DataType::Double;
    }

    if (match(TokenType::StringType)) {
        advance();
        return DataType::String;
    }

    if (match(TokenType::Bool)) {
        advance();
        return DataType::Bool;
    }

    throw SyntaxException(SyntaxError::UnrecognizedDataType, currentToken_.line(),
                          currentToken_.column(), currentToken_.lexeme(), "");
}

Cell Parser::parseValue() {
    if (match(TokenType::Number)) {
        const std::string numberText = currentToken_.lexeme();
        const int line = currentToken_.line();
        const int column = currentToken_.column();
        advance();

        try {
            if (numberText.find('.') != std::string::npos)
                return Cell(std::stod(numberText));
            return Cell(std::stoi(numberText));
        }
        catch (const std::exception&) {
            throw TypeException(TypeError::InvalidNumericLiteral, line, column, numberText, "");
        }
    }

    if (match(TokenType::String)) {
        const std::string stringValue = currentToken_.lexeme();
        advance();

        return Cell(stringValue);
    }

    if (match(TokenType::True)) {
        advance();
        return Cell(true);
    }

    if (match(TokenType::False)) {
        advance();
        return Cell(false);
    }

    if (match(TokenType::Null)) {
        advance();
        return Cell();
    }

    throw SyntaxException(SyntaxError::UnrecognizedValue, currentToken_.line(),
                          currentToken_.column(), currentToken_.lexeme(), "");
}

int Parser::parseLimitValue() {
    consume(TokenType::Limit);
    const Cell limitCell = parseValue();

    if (!limitCell.isInt()) {
        throw TypeException(TypeError::LimitNotInt, currentToken_.line(), currentToken_.column(),
                            currentToken_.lexeme(), "");
    }

    const int limit = limitCell.asInt();

    if (limit < 0) {
        throw TypeException(TypeError::NegativeLimit, currentToken_.line(), currentToken_.column(),
                            currentToken_.lexeme(), "");
    }

    return limit;
}

std::vector<int> Parser::parseLikeMatches(Table* table, int columnIndex) {
    if (table->columnType(columnIndex) != DataType::String) {
        throw TypeException(TypeError::LikeRequiresString, currentToken_.line(),
                            currentToken_.column(), table->columnName(columnIndex), "");
    }

    consume(TokenType::Like);

    if (!match(TokenType::String)) {
        throw SyntaxException(SyntaxError::ExpectedStringAfterLike, currentToken_.line(),
                              currentToken_.column(), currentToken_.lexeme(), "");
    }

    const std::string likePattern = currentToken_.lexeme();
    consume(TokenType::String);

    std::vector<int> result;

    if (likePattern.length() < 2) {
        throw RuntimeException(RuntimeError::LikePatternTooShort, currentToken_.line(),
                               currentToken_.column(), currentToken_.lexeme(), "");
    }

    const auto& rows = table->rows();

    if (likePattern.length() == 2) {
        if (likePattern.starts_with('%')) {
            const char boundaryCharacter = likePattern[1];

            for (int rowIndex = 0; rowIndex < std::ssize(rows); ++rowIndex) {
                const std::string value = rows.at(rowIndex).cellAt(columnIndex).asString();

                if (!value.empty() && boundaryCharacter == value.back())
                    result.push_back(rowIndex);
            }
        }
        else if (likePattern.ends_with('%')) {
            const char boundaryCharacter = likePattern[0];

            for (int rowIndex = 0; rowIndex < std::ssize(rows); ++rowIndex) {
                const std::string value = rows.at(rowIndex).cellAt(columnIndex).asString();

                if (!value.empty() && boundaryCharacter == value.front())
                    result.push_back(rowIndex);
            }
        }
        else {
            throw SyntaxException(SyntaxError::InvalidLikePattern, currentToken_.line(),
                                  currentToken_.column(), currentToken_.lexeme(), "");
        }
    }
    else if (likePattern.starts_with('%') && likePattern.ends_with('%')) {
        const std::string searchText = likePattern.substr(1, likePattern.length() - 2);

        for (int rowIndex = 0; rowIndex < std::ssize(rows); ++rowIndex) {
            const std::string value = rows.at(rowIndex).cellAt(columnIndex).asString();

            if (value.find(searchText) != std::string::npos)
                result.push_back(rowIndex);
        }
    }
    else {
        throw SyntaxException(SyntaxError::InvalidLikePattern, currentToken_.line(),
                              currentToken_.column(), currentToken_.lexeme(), "");
    }

    return result;
}

std::vector<int> Parser::parseWhereClause(Table* table) {
    consume(TokenType::Where);

    std::vector<Condition> conditions;
    std::vector<TokenType> logicalOperators;

    while (true) {
        bool negated = false;

        if (match(TokenType::Not)) {
            consume(TokenType::Not);
            negated = true;
        }

        if (match(TokenType::Exists)) {
            Condition condition;
            condition.kind = ConditionKind::Existence;
            condition.negated = negated;
            condition.exists = parseExistsSubquery();
            conditions.push_back(std::move(condition));
        }
        else {
            const std::string columnName = currentToken_.lexeme();
            consume(TokenType::Identifier);

            const auto columnIndex = findColumnIndex(*table, columnName);

            if (!columnIndex) {
                throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                       currentToken_.column(), columnName, table->name());
            }

            bool columnNegated = false;

            if (match(TokenType::Not)) {
                consume(TokenType::Not);
                columnNegated = true;
            }

            if (match(TokenType::Like)) {
                if (negated || columnNegated) {
                    throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                          currentToken_.column(), currentToken_.lexeme(), "");
                }

                return parseLikeMatches(table, *columnIndex);
            }

            if (match(TokenType::In)) {
                consume(TokenType::In);
                consume(TokenType::LeftParen);

                Condition condition;
                condition.kind = ConditionKind::Membership;
                condition.columnIndex = *columnIndex;
                condition.negated = negated || columnNegated;

                if (match(TokenType::Select)) {
                    condition.values = parseSubqueryBody(false).values;
                }
                else {
                    while (true) {
                        condition.values.push_back(parseValue());

                        if (!match(TokenType::Comma))
                            break;

                        consume(TokenType::Comma);
                    }
                }

                consume(TokenType::RightParen);
                conditions.push_back(std::move(condition));
            }
            else {
                if (negated || columnNegated) {
                    throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                          currentToken_.column(), currentToken_.lexeme(),
                                          tokenTypeName(TokenType::In));
                }

                const bool matched = match(TokenType::EqualEqual) || match(TokenType::NotEqual) ||
                                     match(TokenType::GreaterEqual) ||
                                     match(TokenType::LessEqual) || match(TokenType::Greater) ||
                                     match(TokenType::Less);

                if (!matched) {
                    throw SyntaxException(SyntaxError::ExpectedComparisonOperator,
                                          currentToken_.line(), currentToken_.column(),
                                          currentToken_.lexeme(), "");
                }

                const TokenType comparison = currentToken_.type();
                consume(comparison);

                Cell comparisonValue;

                if (match(TokenType::LeftParen)) {
                    consume(TokenType::LeftParen);

                    if (!match(TokenType::Select)) {
                        throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                              currentToken_.column(), currentToken_.lexeme(),
                                              tokenTypeName(TokenType::Select));
                    }

                    const SubqueryResult subquery = parseSubqueryBody(false);
                    consume(TokenType::RightParen);

                    comparisonValue = subquery.values.empty() ? Cell() : subquery.values.front();
                }
                else {
                    comparisonValue = parseValue();
                }

                Condition condition;
                condition.columnIndex = *columnIndex;
                condition.comparison = comparison;
                condition.value = std::move(comparisonValue);
                conditions.push_back(std::move(condition));
            }
        }

        if (match(TokenType::And) || match(TokenType::Or)) {
            logicalOperators.push_back(currentToken_.type());
            consume(currentToken_.type());
            continue;
        }

        break;
    }

    std::vector<int> result;
    const auto& rows = table->rows();

    for (int rowIndex = 0; rowIndex < std::ssize(rows); ++rowIndex) {
        if (evaluateConditions(rows.at(rowIndex), conditions, logicalOperators)) {
            result.push_back(rowIndex);
        }
    }

    return result;
}

DatabaseManager::StatementMode Parser::statementMode() {
    switch (currentToken_.type()) {
        case TokenType::Create:
        case TokenType::Drop: return peekToken().type() == TokenType::Table
                                       ? DatabaseManager::StatementMode::Write
                                       : DatabaseManager::StatementMode::Control;

        case TokenType::Show: {
            const TokenType shown = peekToken().type();

            if (shown == TokenType::Tables || shown == TokenType::Columns)
                return DatabaseManager::StatementMode::Read;

            return DatabaseManager::StatementMode::Control;
        }

        case TokenType::Select:
        case TokenType::Count:
        case TokenType::Avg:
        case TokenType::Sum:
        case TokenType::Min:
        case TokenType::Max: return DatabaseManager::StatementMode::Read;

        case TokenType::Alter:
        case TokenType::Insert:
        case TokenType::Update:
        case TokenType::Delete:
        case TokenType::Truncate:
        case TokenType::Rename: return DatabaseManager::StatementMode::Write;

        default: return DatabaseManager::StatementMode::Control;
    }
}

void Parser::parseTransactionCommand(DatabaseManager& databaseManager) {
    const int line = currentToken_.line();
    const int column = currentToken_.column();

    if (match(TokenType::Begin)) {
        consume(TokenType::Begin);

        if (match(TokenType::Transaction))
            consume(TokenType::Transaction);

        consume(TokenType::Semicolon);
        databaseManager.beginTransaction(line, column);
        return;
    }

    if (match(TokenType::Start)) {
        consume(TokenType::Start);
        consume(TokenType::Transaction);
        consume(TokenType::Semicolon);
        databaseManager.beginTransaction(line, column);
        return;
    }

    if (match(TokenType::Commit)) {
        consume(TokenType::Commit);
        consume(TokenType::Semicolon);
        databaseManager.commitTransaction(line, column);
        return;
    }

    consume(TokenType::Rollback);
    consume(TokenType::Semicolon);
    databaseManager.rollbackTransaction(line, column);
}

void Parser::parse(DatabaseManager& databaseManager) {
    const int line = currentToken_.line();
    const int column = currentToken_.column();
    const DatabaseManager::StatementMode mode = statementMode();
    DatabaseManager::StatementGuard guard = databaseManager.beginStatement(mode, line, column);

    database_ = guard.database();

    if (mode != DatabaseManager::StatementMode::Control && database_ == nullptr) {
        zakayo::err() << "No database selected.\n";
    }

    try {
        switch (currentToken_.type()) {
            case TokenType::Create: parseCreate(databaseManager); break;
            case TokenType::Drop: parseDrop(databaseManager); break;
            case TokenType::Use: parseUse(databaseManager); break;
            case TokenType::Show: parseShow(databaseManager); break;
            case TokenType::Alter: parseAlter(); break;
            case TokenType::Insert: parseInsert(); break;
            case TokenType::Select: parseSelect(); break;
            case TokenType::Count:
            case TokenType::Avg:
            case TokenType::Sum:
            case TokenType::Min:
            case TokenType::Max: parseStandaloneAggregate(); break;
            case TokenType::Update: parseUpdate(); break;
            case TokenType::Delete: parseDelete(); break;
            case TokenType::Truncate: parseTruncate(); break;
            case TokenType::Rename: parseRename(); break;

            case TokenType::Begin:
            case TokenType::Start:
            case TokenType::Commit:
            case TokenType::Rollback: parseTransactionCommand(databaseManager); break;

            case TokenType::Save:
                consume(TokenType::Save);
                consume(TokenType::Semicolon);
                databaseManager.saveActiveDatabase(line, column);
                break;

            case TokenType::Load:
                consume(TokenType::Load);
                consume(TokenType::Semicolon);
                databaseManager.loadActiveDatabase(line, column);
                break;

            default:
                throw SyntaxException(SyntaxError::UnknownCommand, currentToken_.line(),
                                      currentToken_.column(), currentToken_.lexeme(), "");
        }

        guard.commit();
    }
    catch (...) {
        guard.rollback();
        database_ = nullptr;
        throw;
    }

    database_ = nullptr;
}

void Parser::parseCreate(DatabaseManager& databaseManager) {
    const int line = currentToken_.line();
    const int column = currentToken_.column();
    consume(TokenType::Create);

    if (match(TokenType::Database)) {
        consume(TokenType::Database);

        const std::string dbName = currentToken_.lexeme();
        consume(TokenType::Identifier);
        consume(TokenType::Semicolon);

        databaseManager.createDatabase(dbName, line, column);
        return;
    }

    if (match(TokenType::Table)) {
        consume(TokenType::Table);

        Database* database = database_;
        if (!database)
            return;

        const std::string tableName = currentToken_.lexeme();
        consume(TokenType::Identifier);

        const bool created = database->createTable(tableName);
        if (!created)
            throw RuntimeException(RuntimeError::TableAlreadyExists, currentToken_.line(),
                                   currentToken_.column(), tableName, database->name());

        Table* table = database->table(tableName);

        consume(TokenType::LeftParen);

        std::vector<std::string> columnNames;
        while (!match(TokenType::RightParen)) {
            const std::string columnName = currentToken_.lexeme();

            for (std::size_t existingIndex = 0; existingIndex < columnNames.size();
                 ++existingIndex) {
                if (columnName == columnNames[existingIndex]) {
                    throw RuntimeException(RuntimeError::DuplicateColumnName, currentToken_.line(),
                                           currentToken_.column(), columnName, tableName);
                }
            }

            columnNames.push_back(columnName);

            consume(TokenType::Identifier);

            const DataType type = parseDataType();
            table->addColumn(Column(columnName, type));

            if (match(TokenType::Comma))
                consume(TokenType::Comma);
        }

        consume(TokenType::RightParen);
        consume(TokenType::Semicolon);
    }
    else {
        throw SyntaxException(SyntaxError::UnknownCreateKeyword, currentToken_.line(),
                              currentToken_.column(), currentToken_.lexeme(), "");
    }
}

void Parser::parseDrop(DatabaseManager& databaseManager) {
    const int line = currentToken_.line();
    const int column = currentToken_.column();
    consume(TokenType::Drop);

    if (match(TokenType::Database)) {
        consume(TokenType::Database);

        const std::string dbName = currentToken_.lexeme();
        consume(TokenType::Identifier);
        consume(TokenType::Semicolon);

        databaseManager.dropDatabase(dbName, line, column);
        return;
    }

    if (match(TokenType::Table)) {
        consume(TokenType::Table);

        Database* database = database_;
        if (!database)
            return;

        const std::string tableName = currentToken_.lexeme();
        consume(TokenType::Identifier);
        consume(TokenType::Semicolon);

        database->dropTable(tableName);
    }
    else {
        throw SyntaxException(SyntaxError::UnknownDropKeyword, currentToken_.line(),
                              currentToken_.column(), currentToken_.lexeme(), "");
    }
}

void Parser::parseUse(DatabaseManager& databaseManager) {
    const int line = currentToken_.line();
    const int column = currentToken_.column();
    consume(TokenType::Use);

    const std::string dbName = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Semicolon);

    databaseManager.useDatabase(dbName, line, column);
}

void Parser::parseShow(DatabaseManager& databaseManager) {
    consume(TokenType::Show);

    if (match(TokenType::Tables)) {
        parseShowTables();
    }
    else if (match(TokenType::Databases)) {
        parseShowDatabases(databaseManager);
    }
    else if (match(TokenType::Columns)) {
        parseShowColumns();
    }
    else {
        throw SyntaxException(SyntaxError::UnknownShowKeyword, currentToken_.line(),
                              currentToken_.column(), currentToken_.lexeme(), "");
    }
}

void Parser::parseShowTables() {
    consume(TokenType::Tables);
    consume(TokenType::Semicolon);

    Database* database = database_;
    if (!database)
        return;

    const std::vector<std::string> tables = database->listTables();

    for (const auto& name : tables)
        zakayo::out() << name << "\n";
}

void Parser::parseShowDatabases(DatabaseManager& databaseManager) {
    consume(TokenType::Databases);
    consume(TokenType::Semicolon);

    const auto& databases = databaseManager.databaseNames();

    if (databases.empty()) {
        zakayo::err() << "There is no database in the disk or memory.\n";
        return;
    }

    for (const auto& name : databases)
        zakayo::out() << name << "\n";
}

void Parser::parseShowColumns() {
    consume(TokenType::Columns);
    consume(TokenType::From);

    Database* database = database_;
    if (!database)
        return;

    const std::string tableName = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Semicolon);

    Table* table = database->table(tableName);
    if (!table) {
        throw RuntimeException(RuntimeError::TableNotFound, currentToken_.line(),
                               currentToken_.column(), tableName, database->name());
    }

    std::vector<int> columnIndexes;
    for (int columnIndex = 0; columnIndex < table->columnCount(); ++columnIndex) {
        columnIndexes.push_back(columnIndex);
    }

    std::vector<int> columnWidths = computeColumnWidths(*table, columnIndexes);

    for (std::size_t position = 0; position < columnIndexes.size(); ++position) {
        const int typeWidth =
            static_cast<int>(dataTypeName(table->columnType(columnIndexes[position])).size());
        columnWidths[position] = std::max(columnWidths[position], typeWidth);
    }

    printBorder(columnWidths);

    zakayo::out() << "|";
    for (std::size_t position = 0; position < columnIndexes.size(); ++position) {
        const std::string& columnName = table->columnName(columnIndexes[position]);
        printPaddedCell(columnName, columnWidths[position]);
    }

    zakayo::out() << "\n";

    printBorder(columnWidths);

    zakayo::out() << "|";
    for (std::size_t position = 0; position < columnIndexes.size(); ++position) {
        const std::string_view typeName = dataTypeName(table->columnType(columnIndexes[position]));
        printPaddedCell(typeName, columnWidths[position]);
    }
    zakayo::out() << "\n";

    printBorder(columnWidths);
}

void Parser::parseOrderBy(Table* table, std::vector<int> matchingRowIndexes,
                          std::span<const int> columnIndexes,
                          std::span<const std::string> columnAliases, bool distinct,
                          bool restrictToMatchingRows) {
    consume(TokenType::By);

    const std::string columnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    const auto sortColumnIndex = findColumnIndex(*table, columnName);

    if (!sortColumnIndex) {
        throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                               currentToken_.column(), columnName, table->name());
    }

    TokenType order = TokenType::Asc;
    if (match(TokenType::Asc) || match(TokenType::Desc)) {
        order = currentToken_.type();
        consume(order);
    }

    std::vector<int> sortedRowIndexes;
    if (restrictToMatchingRows) {
        sortedRowIndexes = std::move(matchingRowIndexes);
    }
    else {
        sortedRowIndexes = allRowIndexes(*table);
    }

    const auto& rows = table->rows();

    if (order == TokenType::Asc) {
        std::ranges::stable_sort(sortedRowIndexes, [&](int leftIndex, int rightIndex) {
            return rows.at(leftIndex).cellAt(*sortColumnIndex) <
                   rows.at(rightIndex).cellAt(*sortColumnIndex);
        });
    }
    else if (order == TokenType::Desc) {
        std::ranges::stable_sort(sortedRowIndexes, [&](int leftIndex, int rightIndex) {
            return rows.at(leftIndex).cellAt(*sortColumnIndex) >
                   rows.at(rightIndex).cellAt(*sortColumnIndex);
        });
    }

    std::vector<int> selectedColumnIndexes(columnIndexes.begin(), columnIndexes.end());

    if (selectedColumnIndexes.empty()) {
        selectedColumnIndexes.resize(table->columnCount());
        std::iota(selectedColumnIndexes.begin(), selectedColumnIndexes.end(), 0);
    }

    if (match(TokenType::Limit)) {
        const int limit = parseLimitValue();

        if (static_cast<std::size_t>(limit) < sortedRowIndexes.size())
            sortedRowIndexes.resize(static_cast<std::size_t>(limit));
    }

    printTable(*table, selectedColumnIndexes, sortedRowIndexes, columnAliases, distinct);

    consume(TokenType::Semicolon);
}

void Parser::parseInsert() {
    consume(TokenType::Insert);
    consume(TokenType::Into);

    Database* database = database_;
    if (!database)
        return;

    const std::string tableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* table = database->table(tableName);
    requireTable(table, tableName, database_ ? database_->name() : "");

    consume(TokenType::Values);

    while (!match(TokenType::Semicolon)) {
        consume(TokenType::LeftParen);

        Row row;
        while (!match(TokenType::RightParen)) {
            row.addCell(parseValue());

            if (match(TokenType::Comma))
                consume(TokenType::Comma);
        }

        consume(TokenType::RightParen);

        const ValidationResult result = table->insertRow(row);

        if (result == ValidationResult::CountMismatch) {
            throw RuntimeException(RuntimeError::ColumnCountMismatch, currentToken_.line(),
                                   currentToken_.column(), std::to_string(row.cellCount()),
                                   std::to_string(table->columnCount()));
        }
        else if (result == ValidationResult::TypeMismatch) {
            throw RuntimeException(RuntimeError::InsertTypeMismatch, currentToken_.line(),
                                   currentToken_.column(), tableName, "");
        }

        if (match(TokenType::Comma))
            consume(TokenType::Comma);
        else
            break;
    }

    consume(TokenType::Semicolon);
}

void Parser::parseAlter() {
    consume(TokenType::Alter);
    consume(TokenType::Table);

    const std::string tableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Database* database = database_;
    if (!database)
        return;

    Table* table = database->table(tableName);
    requireTable(table, tableName, database_ ? database_->name() : "");

    if (match(TokenType::Add)) {
        while (!match(TokenType::Semicolon)) {
            consume(TokenType::Add);

            if (match(TokenType::Column))
                consume(TokenType::Column);
            else if (match(TokenType::Columns))
                consume(TokenType::Columns);
            else
                throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                      currentToken_.column(), currentToken_.lexeme(),
                                      "COLUMN or COLUMNS");

            const std::string columnName = currentToken_.lexeme();
            const int line = currentToken_.line();
            const int column = currentToken_.column();
            consume(TokenType::Identifier);

            if (findColumnIndex(*table, columnName)) {
                throw RuntimeException(RuntimeError::DuplicateColumnName, line, column,
                                       columnName, tableName);
            }

            const DataType type = parseDataType();
            table->addColumn(Column(columnName, type));

            for (int rowIndex = 0; rowIndex < table->rowCount(); ++rowIndex) {
                table->rowAt(rowIndex)->addCell(Cell());
            }

            if (match(TokenType::Comma))
                consume(TokenType::Comma);
        }
    }
    else if (match(TokenType::Drop)) {
        while (!match(TokenType::Semicolon)) {
            consume(TokenType::Drop);

            if (match(TokenType::Column))
                consume(TokenType::Column);
            else if (match(TokenType::Columns))
                consume(TokenType::Columns);
            else
                throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                      currentToken_.column(), currentToken_.lexeme(),
                                      "COLUMN or COLUMNS");

            const std::string columnName = currentToken_.lexeme();
            consume(TokenType::Identifier);

            const auto columnIndex = findColumnIndex(*table, columnName);
            if (!columnIndex)
                throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                       currentToken_.column(), columnName, table->name());

            for (int rowIndex = 0; rowIndex < table->rowCount(); ++rowIndex) {
                table->rowAt(rowIndex)->removeCell(*columnIndex);
            }

            table->removeColumn(*columnIndex);

            if (match(TokenType::Comma))
                consume(TokenType::Comma);
        }
    }
    else {
        throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                              currentToken_.column(), currentToken_.lexeme(), "ADD or DROP");
    }

    consume(TokenType::Semicolon);
}

Parser::SelectItem Parser::parseSelectItem() {
    if (match(TokenType::Star)) {
        consume(TokenType::Star);

        SelectItem item;
        item.kind = SelectItem::Kind::Star;
        return item;
    }

    if (isAggregateFunction(currentToken_.type()))
        return parseAggregateItem();

    SelectItem item;
    item.kind = SelectItem::Kind::Column;
    item.columnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    if (match(TokenType::As)) {
        consume(TokenType::As);
        item.alias = currentToken_.lexeme();
        consume(TokenType::Identifier);
    }

    return item;
}

Parser::SelectItem Parser::parseAggregateItem() {
    SelectItem item;
    item.kind = SelectItem::Kind::Aggregate;
    item.aggregateFunction = currentToken_.type();
    consume(item.aggregateFunction);

    consume(TokenType::LeftParen);

    if (match(TokenType::Star)) {
        if (item.aggregateFunction != TokenType::Count) {
            throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                  currentToken_.column(), currentToken_.lexeme(),
                                  tokenTypeName(TokenType::Identifier));
        }

        item.countAll = true;
        consume(TokenType::Star);
    }
    else {
        item.columnName = currentToken_.lexeme();
        consume(TokenType::Identifier);
    }

    consume(TokenType::RightParen);

    if (match(TokenType::As)) {
        consume(TokenType::As);
        item.alias = currentToken_.lexeme();
        consume(TokenType::Identifier);
    }

    return item;
}

std::string Parser::aggregateLabel(const SelectItem& item) const {
    if (item.countAll)
        return "COUNT(*)";

    return std::format("{}({})", tokenTypeName(item.aggregateFunction), item.columnName);
}

std::string Parser::selectItemHeader(const SelectItem& item, const Table& table) const {
    if (!item.alias.empty())
        return item.alias;

    if (item.kind == SelectItem::Kind::Aggregate)
        return aggregateLabel(item);

    const auto columnIndex = findColumnIndex(table, item.columnName);
    return columnIndex ? table.columnName(*columnIndex) : item.columnName;
}

DataType Parser::selectItemType(const SelectItem& item, const Table& table) const {
    switch (item.kind) {
        case SelectItem::Kind::Star: return DataType::None;
        case SelectItem::Kind::Column: {
            const auto columnIndex = findColumnIndex(table, item.columnName);
            return columnIndex ? table.columnType(*columnIndex) : DataType::None;
        }
        case SelectItem::Kind::Aggregate: {
            if (item.aggregateFunction == TokenType::Count)
                return DataType::Int;

            if (item.aggregateFunction == TokenType::Sum ||
                item.aggregateFunction == TokenType::Avg) {
                return DataType::Double;
            }

            const auto columnIndex = findColumnIndex(table, item.columnName);
            return columnIndex ? table.columnType(*columnIndex) : DataType::None;
        }
    }

    return DataType::None;
}

void Parser::executeAggregateQuery(Table* table, const std::vector<SelectItem>& items,
                                   bool hasWhere, const std::vector<int>& matchingRowIndexes,
                                   std::span<const int> groupColumnIndexes,
                                   std::optional<int> limit) {
    struct ResolvedItem {
        const SelectItem* item;
        int columnIndex{-1};
        std::string header;
        DataType type{DataType::None};
    };

    std::vector<ResolvedItem> resolvedItems;
    resolvedItems.reserve(items.size());

    for (const SelectItem& item : items) {
        ResolvedItem resolved;
        resolved.item = &item;

        if (item.kind == SelectItem::Kind::Star) {
            throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                  currentToken_.column(), currentToken_.lexeme(),
                                  tokenTypeName(TokenType::Identifier));
        }

        if (item.kind == SelectItem::Kind::Column || !item.countAll) {
            const auto columnIndex = findColumnIndex(*table, item.columnName);

            if (!columnIndex) {
                throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                       currentToken_.column(), item.columnName, table->name());
            }

            resolved.columnIndex = *columnIndex;
        }

        if (item.kind == SelectItem::Kind::Column && groupColumnIndexes.empty()) {
            throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                  currentToken_.column(), item.columnName,
                                  tokenTypeName(TokenType::Group));
        }

        if (item.kind == SelectItem::Kind::Column &&
            std::ranges::find(groupColumnIndexes, resolved.columnIndex) ==
                groupColumnIndexes.end()) {
            throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                  currentToken_.column(), item.columnName,
                                  tokenTypeName(TokenType::Group));
        }

        resolved.header = selectItemHeader(item, *table);
        resolved.type = selectItemType(item, *table);
        resolvedItems.push_back(std::move(resolved));
    }

    std::vector<int> selectedRowIndexes = hasWhere ? matchingRowIndexes : allRowIndexes(*table);

    std::vector<std::vector<int>> groups;

    if (groupColumnIndexes.empty()) {
        groups.push_back(std::move(selectedRowIndexes));
    }
    else {
        std::map<std::vector<Cell>, std::size_t, GroupKeyLess> groupLookup;

        for (const int rowIndex : selectedRowIndexes) {
            std::vector<Cell> key;
            key.reserve(groupColumnIndexes.size());

            for (const int groupColumnIndex : groupColumnIndexes) {
                key.push_back(table->rows().at(rowIndex).cellAt(groupColumnIndex));
            }

            auto [iterator, inserted] = groupLookup.try_emplace(key, groups.size());

            if (inserted)
                groups.emplace_back();

            groups[iterator->second].push_back(rowIndex);
        }
    }

    if (limit && *limit >= 0 && static_cast<std::size_t>(*limit) < groups.size()) {
        groups.resize(static_cast<std::size_t>(*limit));
    }

    const bool canPrintVertically = groupColumnIndexes.empty() && items.size() == 1 &&
                                    items.front().kind == SelectItem::Kind::Aggregate;

    if (canPrintVertically) {
        const ResolvedItem& resolved = resolvedItems.front();
        const std::span<const int> rowIndexes =
            groups.empty() ? std::span<const int>{} : std::span<const int>(groups.front());
        const Cell value = computeAggregate(resolved.item->aggregateFunction, *table, rowIndexes,
                                            resolved.columnIndex, resolved.item->countAll);
        printAggregate(resolved.header, value.toString());
        return;
    }

    Table result("result");

    for (const ResolvedItem& resolved : resolvedItems) {
        result.addColumn(Column(resolved.header, resolved.type));
    }

    for (const std::vector<int>& group : groups) {
        Row row;

        for (const ResolvedItem& resolved : resolvedItems) {
            if (resolved.item->kind == SelectItem::Kind::Column) {
                row.addCell(table->rows().at(group.front()).cellAt(resolved.columnIndex));
            }
            else {
                row.addCell(computeAggregate(resolved.item->aggregateFunction, *table, group,
                                             resolved.columnIndex, resolved.item->countAll));
            }
        }

        (void)result.insertRow(row);
    }

    std::vector<int> columnIndexes(result.columnCount());
    std::iota(columnIndexes.begin(), columnIndexes.end(), 0);
    printTable(result, columnIndexes, allRowIndexes(result));
}

void Parser::parseStandaloneAggregate() {
    const SelectItem item = parseAggregateItem();

    consume(TokenType::From);

    Database* database = database_;
    if (!database)
        return;

    const std::string tableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* table = database->table(tableName);
    requireTable(table, tableName, database_ ? database_->name() : "");

    const bool hasWhere = match(TokenType::Where);
    std::vector<int> matchingRowIndexes;
    if (hasWhere)
        matchingRowIndexes = parseWhereClause(table);

    std::optional<int> limit;
    if (match(TokenType::Limit))
        limit = parseLimitValue();

    executeAggregateQuery(table, {item}, hasWhere, matchingRowIndexes, {}, limit);

    consume(TokenType::Semicolon);
}

Parser::SubqueryResult Parser::parseSubqueryBody(bool allowStar) {
    consume(TokenType::Select);

    SubqueryResult result;

    if (isAggregateFunction(currentToken_.type())) {
        const SelectItem item = parseAggregateItem();

        consume(TokenType::From);

        const std::string tableName = currentToken_.lexeme();
        consume(TokenType::Identifier);

        Table* table = resolveTable(tableName);

        const bool hasWhere = match(TokenType::Where);
        std::vector<int> matchingRowIndexes;
        if (hasWhere)
            matchingRowIndexes = parseWhereClause(table);

        if (match(TokenType::Limit))
            (void)parseLimitValue();

        std::vector<int> selectedRowIndexes = hasWhere ? matchingRowIndexes : allRowIndexes(*table);

        int columnIndex = -1;

        if (!item.countAll) {
            const auto foundColumnIndex = findColumnIndex(*table, item.columnName);

            if (!foundColumnIndex) {
                throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                       currentToken_.column(), item.columnName, table->name());
            }

            columnIndex = *foundColumnIndex;
        }

        result.values.push_back(computeAggregate(item.aggregateFunction, *table, selectedRowIndexes,
                                                 columnIndex, item.countAll));
        result.hasRows = true;
        return result;
    }

    bool selectAll = false;
    std::string columnName;

    if (match(TokenType::Star)) {
        if (!allowStar) {
            throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                  currentToken_.column(), currentToken_.lexeme(),
                                  tokenTypeName(TokenType::Identifier));
        }

        selectAll = true;
        consume(TokenType::Star);
    }
    else {
        columnName = currentToken_.lexeme();
        consume(TokenType::Identifier);
    }

    consume(TokenType::From);

    const std::string tableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* table = resolveTable(tableName);

    int columnIndex = -1;

    if (!selectAll) {
        const auto foundColumnIndex = findColumnIndex(*table, columnName);

        if (!foundColumnIndex) {
            throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                   currentToken_.column(), columnName, table->name());
        }

        columnIndex = *foundColumnIndex;
    }

    const bool hasWhere = match(TokenType::Where);
    std::vector<int> matchingRowIndexes;
    if (hasWhere)
        matchingRowIndexes = parseWhereClause(table);

    std::optional<int> limit;
    if (match(TokenType::Limit))
        limit = parseLimitValue();

    std::vector<int> selectedRowIndexes = hasWhere ? matchingRowIndexes : allRowIndexes(*table);
    selectedRowIndexes = applyLimit(std::move(selectedRowIndexes), limit);

    result.hasRows = !selectedRowIndexes.empty();

    if (!selectAll) {
        result.values.reserve(selectedRowIndexes.size());

        for (const int rowIndex : selectedRowIndexes) {
            result.values.push_back(table->rows().at(rowIndex).cellAt(columnIndex));
        }
    }

    return result;
}

bool Parser::parseExistsSubquery() {
    consume(TokenType::Exists);
    consume(TokenType::LeftParen);

    if (!match(TokenType::Select)) {
        throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                              currentToken_.column(), currentToken_.lexeme(),
                              tokenTypeName(TokenType::Select));
    }

    const SubqueryResult result = parseSubqueryBody(true);

    consume(TokenType::RightParen);

    return result.hasRows;
}

Table* Parser::resolveTable(std::string_view tableName) {
    Database* database = database_;

    if (database == nullptr) {
        throw RuntimeException(RuntimeError::NoDatabaseSelected, currentToken_.line(),
                               currentToken_.column(), tableName, "");
    }

    Table* table = database->table(tableName);
    requireTable(table, tableName, database_ ? database_->name() : "");

    return table;
}

void Parser::parseSelect() {
    consume(TokenType::Select);

    bool distinct = false;
    if (match(TokenType::Distinct)) {
        consume(TokenType::Distinct);
        distinct = true;
    }

    std::vector<SelectItem> items;
    items.push_back(parseSelectItem());

    bool selectAll = items.front().kind == SelectItem::Kind::Star;

    while (!selectAll && match(TokenType::Comma)) {
        consume(TokenType::Comma);
        items.push_back(parseSelectItem());

        if (items.back().kind == SelectItem::Kind::Star)
            selectAll = true;
    }

    const bool hasAggregate = std::ranges::any_of(
        items, [](const SelectItem& item) { return item.kind == SelectItem::Kind::Aggregate; });

    consume(TokenType::From);

    Database* database = database_;
    if (!database)
        return;

    const std::string tableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* table = database->table(tableName);
    requireTable(table, tableName, database_ ? database_->name() : "");

    if (match(TokenType::Join) || match(TokenType::Inner) || match(TokenType::Left) ||
        match(TokenType::Right) || match(TokenType::Full)) {
        if (hasAggregate) {
            throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                  currentToken_.column(), currentToken_.lexeme(),
                                  tokenTypeName(TokenType::Group));
        }

        std::vector<std::string> selectedColumns;

        for (const SelectItem& item : items) {
            if (item.kind == SelectItem::Kind::Column) {
                selectedColumns.push_back(item.columnName);
            }
            else if (item.kind != SelectItem::Kind::Star) {
                throw SyntaxException(SyntaxError::UnexpectedToken, currentToken_.line(),
                                      currentToken_.column(), currentToken_.lexeme(),
                                      tokenTypeName(TokenType::Identifier));
            }
        }

        if (match(TokenType::Join) || match(TokenType::Inner)) {
            parseInnerJoin(database, table, selectedColumns, selectAll);
            return;
        }

        if (match(TokenType::Left)) {
            parseLeftJoin(database, table, selectedColumns, selectAll);
            return;
        }

        if (match(TokenType::Right)) {
            parseRightJoin(database, table, selectedColumns, selectAll);
            return;
        }

        parseOuterJoin(database, table, selectedColumns, selectAll);
        return;
    }

    const bool hasWhere = match(TokenType::Where);
    std::vector<int> matchingRowIndexes;
    if (hasWhere)
        matchingRowIndexes = parseWhereClause(table);

    std::vector<int> groupColumnIndexes;
    if (match(TokenType::Group)) {
        consume(TokenType::Group);
        consume(TokenType::By);

        while (true) {
            const std::string groupColumnName = currentToken_.lexeme();
            consume(TokenType::Identifier);

            const auto groupColumnIndex = findColumnIndex(*table, groupColumnName);

            if (!groupColumnIndex) {
                throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                       currentToken_.column(), groupColumnName, table->name());
            }

            groupColumnIndexes.push_back(*groupColumnIndex);

            if (!match(TokenType::Comma))
                break;

            consume(TokenType::Comma);
        }
    }

    if (hasAggregate || !groupColumnIndexes.empty()) {
        std::optional<int> limit;
        if (match(TokenType::Limit))
            limit = parseLimitValue();

        executeAggregateQuery(table, items, hasWhere, matchingRowIndexes, groupColumnIndexes,
                              limit);

        consume(TokenType::Semicolon);
        return;
    }

    std::vector<std::string> selectedColumns;
    std::vector<std::string> columnAliases;

    for (const SelectItem& item : items) {
        if (item.kind == SelectItem::Kind::Column) {
            selectedColumns.push_back(item.columnName);
            columnAliases.push_back(item.alias);
        }
    }

    if (match(TokenType::Order)) {
        consume(TokenType::Order);

        std::vector<int> columnIndexes;

        if (selectAll) {
            for (int columnIndex = 0; columnIndex < table->columnCount(); ++columnIndex) {
                columnIndexes.push_back(columnIndex);
            }
        }
        else {
            for (const std::string& columnName : selectedColumns) {
                const auto columnIndex = findColumnIndex(*table, columnName);

                if (!columnIndex) {
                    throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                           currentToken_.column(), columnName, table->name());
                }

                columnIndexes.push_back(*columnIndex);
            }
        }

        if (match(TokenType::By)) {
            parseOrderBy(table, std::move(matchingRowIndexes), columnIndexes, columnAliases,
                         distinct, hasWhere);
        }

        return;
    }

    std::vector<int> rowIndexes = hasWhere ? matchingRowIndexes : allRowIndexes(*table);

    if (match(TokenType::Limit)) {
        const int limit = parseLimitValue();

        if (static_cast<std::size_t>(limit) < rowIndexes.size())
            rowIndexes.resize(static_cast<std::size_t>(limit));
    }

    consume(TokenType::Semicolon);

    std::vector<int> columnIndexes;

    if (selectAll) {
        for (int columnIndex = 0; columnIndex < table->columnCount(); ++columnIndex) {
            columnIndexes.push_back(columnIndex);
        }
    }
    else {
        for (const std::string& columnName : selectedColumns) {
            const auto columnIndex = findColumnIndex(*table, columnName);

            if (!columnIndex) {
                throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                       currentToken_.column(), columnName, table->name());
            }

            columnIndexes.push_back(*columnIndex);
        }
    }

    printTable(*table, columnIndexes, rowIndexes, columnAliases, distinct);
}

void Parser::parseInnerJoin(Database* database, Table* leftTable,
                            std::span<const std::string> selectedColumns, bool selectAll) {
    if (match(TokenType::Join))
        consume(TokenType::Join);
    else if (match(TokenType::Inner)) {
        consume(TokenType::Inner);
        consume(TokenType::Join);
    }

    const std::string rightTableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* rightTable = database->table(rightTableName);
    requireTable(rightTable, rightTableName, database_ ? database_->name() : "");

    consume(TokenType::On);

    const std::string leftTableQualifier = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Dot);

    const std::string leftColumnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    consume(TokenType::Equal);

    const std::string rightTableQualifier = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Dot);

    const std::string rightColumnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    if (leftTableQualifier != leftTable->name() || rightTableQualifier != rightTable->name()) {
        zakayo::err() << "Table name mismatch in JOIN\n";
        return;
    }

    const auto leftColumnIndex = findColumnIndex(*leftTable, leftColumnName);
    const auto rightColumnIndex = findColumnIndex(*rightTable, rightColumnName);

    if (!leftColumnIndex || !rightColumnIndex) {
        zakayo::err() << "Column not found in JOIN\n";
        return;
    }

    const auto& leftRows = leftTable->rows();
    const auto& rightRows = rightTable->rows();

    Table result("result");

    for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
        result.addColumn(leftTable->columnAt(columnIndex));
    }

    for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
        result.addColumn(rightTable->columnAt(columnIndex));
    }

    const auto appendCombinedRow = [&](const Row& leftRow, const Row& rightRow) {
        Row combinedRow;

        for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(leftRow.cellAt(columnIndex));
        }

        for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(rightRow.cellAt(columnIndex));
        }

        (void)result.insertRow(combinedRow);
    };

    for (int leftRowIndex = 0; leftRowIndex < std::ssize(leftRows); ++leftRowIndex) {
        for (int rightRowIndex = 0; rightRowIndex < std::ssize(rightRows); ++rightRowIndex) {
            if (leftRows.at(leftRowIndex).cellAt(*leftColumnIndex) ==
                rightRows.at(rightRowIndex).cellAt(*rightColumnIndex)) {
                appendCombinedRow(leftRows.at(leftRowIndex), rightRows.at(rightRowIndex));
            }
        }
    }

    std::vector<int> columnIndexes;

    if (selectAll) {
        for (int columnIndex = 0; columnIndex < result.columnCount(); ++columnIndex) {
            columnIndexes.push_back(columnIndex);
        }
    }
    else {
        for (const std::string& columnName : selectedColumns) {
            const auto columnIndex = findColumnIndex(result, columnName);

            if (!columnIndex) {
                zakayo::err() << "Column " << columnName << " not found\n";
                return;
            }

            columnIndexes.push_back(*columnIndex);
        }
    }

    printTable(result, columnIndexes, allRowIndexes(result));
}

void Parser::parseLeftJoin(Database* database, Table* leftTable,
                           std::span<const std::string> selectedColumns, bool selectAll) {
    consume(TokenType::Left);
    consume(TokenType::Join);

    const std::string rightTableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* rightTable = database->table(rightTableName);
    requireTable(rightTable, rightTableName, database_ ? database_->name() : "");

    consume(TokenType::On);

    const std::string leftTableQualifier = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Dot);

    const std::string leftColumnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    consume(TokenType::Equal);

    const std::string rightTableQualifier = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Dot);

    const std::string rightColumnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    if (leftTableQualifier != leftTable->name() || rightTableQualifier != rightTable->name()) {
        zakayo::err() << "Table name mismatch in LEFT JOIN\n";
        return;
    }

    const auto leftColumnIndex = findColumnIndex(*leftTable, leftColumnName);
    const auto rightColumnIndex = findColumnIndex(*rightTable, rightColumnName);

    if (!leftColumnIndex || !rightColumnIndex) {
        zakayo::err() << "Column not found in LEFT JOIN\n";
        return;
    }

    const auto& leftRows = leftTable->rows();
    const auto& rightRows = rightTable->rows();

    Table result("result");

    for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
        result.addColumn(leftTable->columnAt(columnIndex));
    }

    for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
        result.addColumn(rightTable->columnAt(columnIndex));
    }

    const auto appendCombinedRow = [&](const Row& leftRow, const Row& rightRow) {
        Row combinedRow;

        for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(leftRow.cellAt(columnIndex));
        }

        for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(rightRow.cellAt(columnIndex));
        }

        (void)result.insertRow(combinedRow);
    };

    for (int leftRowIndex = 0; leftRowIndex < std::ssize(leftRows); ++leftRowIndex) {
        bool matched = false;

        for (int rightRowIndex = 0; rightRowIndex < std::ssize(rightRows); ++rightRowIndex) {
            if (leftRows.at(leftRowIndex).cellAt(*leftColumnIndex) ==
                rightRows.at(rightRowIndex).cellAt(*rightColumnIndex)) {
                appendCombinedRow(leftRows.at(leftRowIndex), rightRows.at(rightRowIndex));
                matched = true;
            }
        }

        if (!matched) {
            Row combinedRow;

            for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
                combinedRow.addCell(leftRows.at(leftRowIndex).cellAt(columnIndex));
            }

            for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
                combinedRow.addCell(Cell());
            }

            (void)result.insertRow(combinedRow);
        }
    }

    std::vector<int> columnIndexes;

    if (selectAll) {
        for (int columnIndex = 0; columnIndex < result.columnCount(); ++columnIndex) {
            columnIndexes.push_back(columnIndex);
        }
    }
    else {
        for (const std::string& columnName : selectedColumns) {
            const auto columnIndex = findColumnIndex(result, columnName);

            if (!columnIndex) {
                zakayo::err() << "Column " << columnName << " not found\n";
                return;
            }

            columnIndexes.push_back(*columnIndex);
        }
    }

    printTable(result, columnIndexes, allRowIndexes(result));
}

void Parser::parseRightJoin(Database* database, Table* leftTable,
                            std::span<const std::string> selectedColumns, bool selectAll) {
    consume(TokenType::Right);
    consume(TokenType::Join);

    const std::string rightTableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* rightTable = database->table(rightTableName);
    requireTable(rightTable, rightTableName, database_ ? database_->name() : "");

    consume(TokenType::On);

    const std::string leftTableQualifier = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Dot);

    const std::string leftColumnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    consume(TokenType::Equal);

    const std::string rightTableQualifier = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Dot);

    const std::string rightColumnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    if (leftTableQualifier != leftTable->name() || rightTableQualifier != rightTable->name()) {
        zakayo::err() << "Table name mismatch in RIGHT JOIN\n";
        return;
    }

    const auto leftColumnIndex = findColumnIndex(*leftTable, leftColumnName);
    const auto rightColumnIndex = findColumnIndex(*rightTable, rightColumnName);

    if (!leftColumnIndex || !rightColumnIndex) {
        zakayo::err() << "Column not found in RIGHT JOIN\n";
        return;
    }

    const auto& leftRows = leftTable->rows();
    const auto& rightRows = rightTable->rows();

    Table result("result");

    for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
        result.addColumn(leftTable->columnAt(columnIndex));
    }

    for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
        result.addColumn(rightTable->columnAt(columnIndex));
    }

    const auto appendCombinedRow = [&](const Row& leftRow, const Row& rightRow) {
        Row combinedRow;

        for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(leftRow.cellAt(columnIndex));
        }

        for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(rightRow.cellAt(columnIndex));
        }

        (void)result.insertRow(combinedRow);
    };

    for (int rightRowIndex = 0; rightRowIndex < std::ssize(rightRows); ++rightRowIndex) {
        bool matched = false;

        for (int leftRowIndex = 0; leftRowIndex < std::ssize(leftRows); ++leftRowIndex) {
            if (leftRows.at(leftRowIndex).cellAt(*leftColumnIndex) ==
                rightRows.at(rightRowIndex).cellAt(*rightColumnIndex)) {
                appendCombinedRow(leftRows.at(leftRowIndex), rightRows.at(rightRowIndex));
                matched = true;
            }
        }

        if (!matched) {
            Row combinedRow;

            for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
                combinedRow.addCell(Cell());
            }

            for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
                combinedRow.addCell(rightRows.at(rightRowIndex).cellAt(columnIndex));
            }

            (void)result.insertRow(combinedRow);
        }
    }

    std::vector<int> columnIndexes;

    if (selectAll) {
        for (int columnIndex = 0; columnIndex < result.columnCount(); ++columnIndex) {
            columnIndexes.push_back(columnIndex);
        }
    }
    else {
        for (const std::string& columnName : selectedColumns) {
            const auto columnIndex = findColumnIndex(result, columnName);

            if (!columnIndex) {
                zakayo::err() << "Column " << columnName << " not found\n";
                return;
            }

            columnIndexes.push_back(*columnIndex);
        }
    }

    printTable(result, columnIndexes, allRowIndexes(result));
}

void Parser::parseOuterJoin(Database* database, Table* leftTable,
                            std::span<const std::string> selectedColumns, bool selectAll) {
    consume(TokenType::Full);
    if (match(TokenType::Outer))
        consume(TokenType::Outer);
    consume(TokenType::Join);

    const std::string rightTableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* rightTable = database->table(rightTableName);
    requireTable(rightTable, rightTableName, database_ ? database_->name() : "");

    consume(TokenType::On);

    const std::string leftTableQualifier = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Dot);

    const std::string leftColumnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    consume(TokenType::Equal);

    const std::string rightTableQualifier = currentToken_.lexeme();
    consume(TokenType::Identifier);
    consume(TokenType::Dot);

    const std::string rightColumnName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    if (leftTableQualifier != leftTable->name() || rightTableQualifier != rightTable->name()) {
        zakayo::err() << "Table name mismatch in RIGHT JOIN\n";
        return;
    }

    const auto leftColumnIndex = findColumnIndex(*leftTable, leftColumnName);
    const auto rightColumnIndex = findColumnIndex(*rightTable, rightColumnName);

    if (!leftColumnIndex || !rightColumnIndex) {
        zakayo::err() << "Column not found in RIGHT JOIN\n";
        return;
    }

    const auto& leftRows = leftTable->rows();
    const auto& rightRows = rightTable->rows();

    Table result("result");

    for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
        result.addColumn(leftTable->columnAt(columnIndex));
    }

    for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
        result.addColumn(rightTable->columnAt(columnIndex));
    }

    const auto appendCombinedRow = [&](const Row& leftRow, const Row& rightRow) {
        Row combinedRow;

        for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(leftRow.cellAt(columnIndex));
        }

        for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(rightRow.cellAt(columnIndex));
        }

        (void)result.insertRow(combinedRow);
    };

    std::vector<bool> leftRowMatched(leftRows.size(), false);

    for (int rightRowIndex = 0; rightRowIndex < std::ssize(rightRows); ++rightRowIndex) {
        bool matched = false;

        for (int leftRowIndex = 0; leftRowIndex < std::ssize(leftRows); ++leftRowIndex) {
            if (leftRows.at(leftRowIndex).cellAt(*leftColumnIndex) ==
                rightRows.at(rightRowIndex).cellAt(*rightColumnIndex)) {
                appendCombinedRow(leftRows.at(leftRowIndex), rightRows.at(rightRowIndex));
                matched = true;
                leftRowMatched[leftRowIndex] = true;
            }
        }

        if (!matched) {
            Row combinedRow;

            for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
                combinedRow.addCell(Cell());
            }

            for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
                combinedRow.addCell(rightRows.at(rightRowIndex).cellAt(columnIndex));
            }

            (void)result.insertRow(combinedRow);
        }
    }

    for (int leftRowIndex = 0; leftRowIndex < std::ssize(leftRows); ++leftRowIndex) {
        if (leftRowMatched[leftRowIndex])
            continue;

        Row combinedRow;

        for (int columnIndex = 0; columnIndex < leftTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(leftRows.at(leftRowIndex).cellAt(columnIndex));
        }

        for (int columnIndex = 0; columnIndex < rightTable->columnCount(); ++columnIndex) {
            combinedRow.addCell(Cell());
        }

        (void)result.insertRow(combinedRow);
    }

    std::vector<int> columnIndexes;

    if (selectAll) {
        for (int columnIndex = 0; columnIndex < result.columnCount(); ++columnIndex) {
            columnIndexes.push_back(columnIndex);
        }
    }
    else {
        for (const std::string& columnName : selectedColumns) {
            const auto columnIndex = findColumnIndex(result, columnName);

            if (!columnIndex) {
                zakayo::err() << "Column " << columnName << " not found\n";
                return;
            }

            columnIndexes.push_back(*columnIndex);
        }
    }

    printTable(result, columnIndexes, allRowIndexes(result));
}

void Parser::parseUpdate() {
    consume(TokenType::Update);

    Database* database = database_;
    if (!database)
        return;

    const std::string tableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* table = database->table(tableName);
    requireTable(table, tableName, database_ ? database_->name() : "");

    consume(TokenType::Set);

    std::vector<int> columnIndexesToUpdate;
    std::vector<Cell> replacementValues;

    while (!(match(TokenType::Where) || match(TokenType::Semicolon))) {
        const std::string columnName = currentToken_.lexeme();
        const auto columnIndex = findColumnIndex(*table, columnName);

        if (!columnIndex) {
            throw RuntimeException(RuntimeError::ColumnNotFound, currentToken_.line(),
                                   currentToken_.column(), columnName, table->name());
        }

        columnIndexesToUpdate.push_back(*columnIndex);

        consume(TokenType::Identifier);
        consume(TokenType::Equal);

        replacementValues.push_back(parseValue());

        if (match(TokenType::Comma))
            consume(TokenType::Comma);
    }

    if (match(TokenType::Semicolon)) {
        consume(TokenType::Semicolon);

        for (int rowIndex = 0; rowIndex < table->rowCount(); ++rowIndex) {
            for (int updateIndex = 0; updateIndex < std::ssize(columnIndexesToUpdate);
                 ++updateIndex) {
                table->updateCell(rowIndex, columnIndexesToUpdate[updateIndex],
                                  replacementValues.at(updateIndex));
            }
        }
    }
    else if (match(TokenType::Where)) {
        const std::vector<int> matchingRowIndexes = parseWhereClause(table);

        std::optional<int> limit;
        if (match(TokenType::Limit)) {
            limit = parseLimitValue();
        }

        int updatedRowCount = 0;
        for (const int rowIndex : matchingRowIndexes) {
            for (int updateIndex = 0; updateIndex < std::ssize(columnIndexesToUpdate);
                 ++updateIndex) {
                table->updateCell(rowIndex, columnIndexesToUpdate[updateIndex],
                                  replacementValues.at(updateIndex));
            }

            ++updatedRowCount;
            if (limit && updatedRowCount == *limit)
                break;
        }

        consume(TokenType::Semicolon);
    }
}

void Parser::parseDelete() {
    consume(TokenType::Delete);
    consume(TokenType::From);

    Database* database = database_;
    if (!database)
        return;

    const std::string tableName = currentToken_.lexeme();
    consume(TokenType::Identifier);

    Table* table = database->table(tableName);
    requireTable(table, tableName, database_ ? database_->name() : "");

    if (match(TokenType::Semicolon)) {
        consume(TokenType::Semicolon);

        table->clearRows();
    }
    else if (match(TokenType::Where)) {
        const std::vector<int> matchingRowIndexes = parseWhereClause(table);

        std::optional<int> limit;
        if (match(TokenType::Limit))
            limit = parseLimitValue();

        int deletedRowCount = 0;
        for (int matchIndex = static_cast<int>(matchingRowIndexes.size()) - 1; matchIndex >= 0;
             --matchIndex) {
            table->removeRow(matchingRowIndexes.at(matchIndex));

            ++deletedRowCount;
            if (limit && deletedRowCount == *limit)
                break;
        }

        consume(TokenType::Semicolon);
    }
}

void Parser::parseTruncate() {
    consume(TokenType::Truncate);

    consume(TokenType::Table);

    const std::string tableName = currentToken_.lexeme();

    consume(TokenType::Identifier);

    Database* database = database_;
    if (!database)
        return;

    Table* table = database->table(tableName);
    requireTable(table, tableName, database_ ? database_->name() : "");

    table->clearRows();

    zakayo::out() << "Cleared All the rows from table " << tableName << "\n";

    consume(TokenType::Semicolon);
}

void Parser::parseRename() {
    consume(TokenType::Rename);

    if (match(TokenType::Table)) {
        consume(TokenType::Table);

        const std::string currentTableName = currentToken_.lexeme();
        consume(TokenType::Identifier);

        consume(TokenType::To);

        const std::string newTableName = currentToken_.lexeme();
        consume(TokenType::Identifier);
        consume(TokenType::Semicolon);

        Database* database = database_;
        if (!database)
            return;

        Table* table = database->table(currentTableName);
        if (!table) {
            zakayo::err() << "Table not found\n";
            return;
        }

        table->rename(newTableName);

        zakayo::out() << "Table renamed successfully\n";
    }
    else if (match(TokenType::Column)) {
        consume(TokenType::Column);

        const std::string currentColumnName = currentToken_.lexeme();
        consume(TokenType::Identifier);

        consume(TokenType::To);

        const std::string newColumnName = currentToken_.lexeme();
        const int newColumnLine = currentToken_.line();
        const int newColumnColumn = currentToken_.column();
        consume(TokenType::Identifier);

        consume(TokenType::From);

        const std::string tableName = currentToken_.lexeme();
        consume(TokenType::Identifier);

        Database* database = database_;
        if (!database)
            return;

        Table* table = database->table(tableName);
        requireTable(table, tableName, database->name());

        const auto columnIndex = findColumnIndex(*table, currentColumnName);
        if (!columnIndex) {
            throw RuntimeException(RuntimeError::ColumnNotFound, newColumnLine, newColumnColumn,
                                   currentColumnName, tableName);
        }

        if (findColumnIndex(*table, newColumnName)) {
            throw RuntimeException(RuntimeError::DuplicateColumnName, newColumnLine,
                                   newColumnColumn, newColumnName, tableName);
        }

        table->columnAt(*columnIndex).rename(newColumnName);

        consume(TokenType::Semicolon);

        zakayo::out() << "Column renamed successfully\n";
    }
}

} // namespace zakayo
