#pragma once

#include <zakayo/core/cell.hpp>
#include <zakayo/core/data_type.hpp>
#include <zakayo/core/table.hpp>
#include <zakayo/database/database.hpp>
#include <zakayo/database/database_manager.hpp>
#include <zakayo/parser/token.hpp>
#include <zakayo/parser/tokenizer.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace zakayo {

class Parser {
  public:
    Parser(std::string_view input, int startLine);

    void parse(DatabaseManager& databaseManager);

  private:
    struct SelectItem {
        enum class Kind {
            Star,
            Column,
            Aggregate,
        };

        Kind kind{Kind::Column};
        std::string columnName;
        std::string alias;
        TokenType aggregateFunction{TokenType::Unknown};
        bool countAll{false};
    };

    struct SubqueryResult {
        std::vector<Cell> values;
        bool hasRows{false};
    };

    void advance();
    [[nodiscard]] Token peekToken();
    [[nodiscard]] bool match(TokenType type) const noexcept;
    void consume(TokenType expected);

    [[nodiscard]] DatabaseManager::StatementMode statementMode();
    void parseTransactionCommand(DatabaseManager& databaseManager);

    void parseUse(DatabaseManager& databaseManager);
    void parseCreate(DatabaseManager& databaseManager);
    void parseDrop(DatabaseManager& databaseManager);
    void parseShow(DatabaseManager& databaseManager);
    void parseInsert();
    void parseAlter();
    void parseSelect();
    void parseStandaloneAggregate();
    void parseUpdate();
    void parseDelete();
    void parseTruncate();

    void parseInnerJoin(Database* database, Table* leftTable,
                        std::span<const std::string> selectedColumns, bool selectAll);
    void parseLeftJoin(Database* database, Table* leftTable,
                       std::span<const std::string> selectedColumns, bool selectAll);
    void parseRightJoin(Database* database, Table* leftTable,
                        std::span<const std::string> selectedColumns, bool selectAll);
    void parseOuterJoin(Database* database, Table* leftTable,
                        std::span<const std::string> selectedColumns, bool selectAll);

    void parseRename();
    void parseShowTables();
    void parseShowDatabases(DatabaseManager& databaseManager);
    void parseShowColumns();

    [[nodiscard]] DataType parseDataType();
    [[nodiscard]] Cell parseValue();
    [[nodiscard]] int parseLimitValue();

    [[nodiscard]] SelectItem parseSelectItem();
    [[nodiscard]] SelectItem parseAggregateItem();
    [[nodiscard]] std::string aggregateLabel(const SelectItem& item) const;
    [[nodiscard]] std::string selectItemHeader(const SelectItem& item, const Table& table) const;
    [[nodiscard]] DataType selectItemType(const SelectItem& item, const Table& table) const;

    void executeAggregateQuery(Table* table, const std::vector<SelectItem>& items, bool hasWhere,
                               const std::vector<int>& matchingRowIndexes,
                               std::span<const int> groupColumnIndexes, std::optional<int> limit);

    [[nodiscard]] SubqueryResult parseSubqueryBody(bool allowStar);
    [[nodiscard]] bool parseExistsSubquery();
    [[nodiscard]] Table* resolveTable(std::string_view tableName);

    void parseOrderBy(Table* table, std::vector<int> matchingRowIndexes,
                      std::span<const int> columnIndexes,
                      std::span<const std::string> columnAliases, bool distinct = false,
                      bool restrictToMatchingRows = false);

    [[nodiscard]] std::vector<int> parseLikeMatches(Table* table, int columnIndex);
    [[nodiscard]] std::vector<int> parseWhereClause(Table* table);

    Tokenizer tokenizer_;
    Token currentToken_;
    Token bufferedToken_;
    bool hasBufferedToken_{false};
    Database* database_{nullptr};
};

} // namespace zakayo
