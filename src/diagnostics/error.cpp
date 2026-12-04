#include <zakayo/diagnostics/error.hpp>

#include <format>
#include <utility>

namespace zakayo {

namespace {

constexpr std::string_view kDivider =
    "============================================================\n";

std::string formatError(std::string_view category, std::string_view title, std::string_view code,
                        std::string_view message, int line, int column,
                        bool includeLocation = true) {
    const std::string location =
        includeLocation ? std::format("LINE: {}, COLUMN: {}\n", line, column) : std::string{};

    return std::format("\n{}{} ERROR: {}\nCODE: {}\nMESSAGE: {}\n{}{}", kDivider, category, title,
                       code, message, location, kDivider);
}

} // namespace

namespace detail {

const char* errorCodeName(SyntaxError code) noexcept {
    switch (code) {
        case SyntaxError::UnexpectedToken: return "UNEXPECTED_TOKEN";
        case SyntaxError::UnrecognizedDataType: return "UNRECOGNIZED_DATA_TYPE";
        case SyntaxError::UnrecognizedValue: return "UNRECOGNIZED_VALUE";
        case SyntaxError::InvalidLikePattern: return "INVALID_LIKE_PATTERN";
        case SyntaxError::ExpectedStringAfterLike: return "EXPECTED_STRING_AFTER_LIKE";
        case SyntaxError::UnknownCreateKeyword: return "UNKNOWN_CREATE_KEYWORD";
        case SyntaxError::UnknownDropKeyword: return "UNKNOWN_DROP_KEYWORD";
        case SyntaxError::UnknownShowKeyword: return "UNKNOWN_SHOW_KEYWORD";
        case SyntaxError::ExpectedComparisonOperator: return "EXPECTED_COMPARISON_OPERATOR";
        case SyntaxError::UnknownCommand: return "UNKNOWN_COMMAND";
        default: return "UNKNOWN";
    }
}

const char* errorCodeName(TypeError code) noexcept {
    switch (code) {
        case TypeError::LimitNotInt: return "LIMIT_NOT_INT";
        case TypeError::LikeRequiresString: return "LIKE_REQUIRES_STRING";
        case TypeError::InvalidNumericLiteral: return "INVALID_NUMERIC_LITERAL";
        case TypeError::NegativeLimit: return "NEGATIVE_LIMIT";
        default: return "UNKNOWN";
    }
}

const char* errorCodeName(RuntimeError code) noexcept {
    switch (code) {
        case RuntimeError::InvalidFileExtension: return "INVALID_FILE_EXTENSION";
        case RuntimeError::FileNotProvided: return "FILE_NOT_PROVIDED";
        case RuntimeError::FileNotFound: return "FILE_NOT_FOUND";
        case RuntimeError::ColumnNotFound: return "COLUMN_NOT_FOUND";
        case RuntimeError::TableNotFound: return "TABLE_NOT_FOUND";
        case RuntimeError::NoDatabases: return "NO_DATABASES";
        case RuntimeError::ColumnCountMismatch: return "COLUMN_COUNT_MISMATCH";
        case RuntimeError::LikePatternTooShort: return "LIKE_PATTERN_TOO_SHORT";
        case RuntimeError::InsertTypeMismatch: return "INSERT_TYPE_MISMATCH";
        case RuntimeError::TableAlreadyExists: return "TABLE_ALREADY_EXISTS";
        case RuntimeError::DuplicateColumnName: return "DUPLICATE_COLUMN_NAME";
        case RuntimeError::NoDatabaseSelected: return "NO_DATABASE_SELECTED";
        case RuntimeError::TransactionAlreadyActive: return "TRANSACTION_ALREADY_ACTIVE";
        case RuntimeError::NoActiveTransaction: return "NO_ACTIVE_TRANSACTION";
        case RuntimeError::TransactionRestricted: return "TRANSACTION_RESTRICTED";
        case RuntimeError::PersistenceFailure: return "PERSISTENCE_FAILURE";
        default: return "UNKNOWN";
    }
}

} // namespace detail

ZakayoException::ZakayoException(int lineNumber, int columnNumber, std::string_view actualLexeme,
                                 std::string_view expectedLexeme)
    : line_(lineNumber), column_(columnNumber), actualLexeme_(actualLexeme),
      expectedLexeme_(expectedLexeme) {}

const char* ZakayoException::what() const noexcept {
    return message_.c_str();
}

void ZakayoException::setMessage(std::string message) {
    message_ = std::move(message);
}

SyntaxException::SyntaxException(SyntaxError code, int lineNumber, int columnNumber,
                                 std::string_view actualLexeme, std::string_view expectedLexeme)
    : ZakayoException(lineNumber, columnNumber, actualLexeme, expectedLexeme) {
    const std::string codeText = std::format("E-SYNTAX-{}", detail::errorCodeName(code));

    switch (code) {
        case SyntaxError::UnexpectedToken: {
            setMessage(formatError("SYNTAX", "Unexpected token", codeText,
                                   std::format("Unexpected token '{}', expected '{}'.",
                                               actualLexeme_, expectedLexeme_),
                                   line_, column_));
            break;
        }
        case SyntaxError::UnrecognizedDataType: {
            setMessage(formatError(
                "SYNTAX", "Unrecognized data type", codeText,
                std::format(
                    "'{}' is not a recognized data type. Expected INT, STRING, DOUBLE or BOOL.",
                    actualLexeme_),
                line_, column_));
            break;
        }
        case SyntaxError::UnrecognizedValue: {
            setMessage(formatError("SYNTAX", "Unrecognized value token", codeText,
                                   std::format("'{}' is not a valid value token.", actualLexeme_),
                                   line_, column_));
            break;
        }
        case SyntaxError::InvalidLikePattern: {
            setMessage(formatError(
                "SYNTAX", "Invalid LIKE pattern", codeText,
                std::format("Invalid LIKE pattern '{}'. Pattern must be a string literal.",
                            actualLexeme_),
                line_, column_));
            break;
        }
        case SyntaxError::ExpectedStringAfterLike: {
            setMessage(formatError(
                "SYNTAX", "Expected string after LIKE", codeText,
                std::format("Expected a string literal after LIKE, got '{}'.", actualLexeme_),
                line_, column_));
            break;
        }
        case SyntaxError::UnknownCreateKeyword: {
            setMessage(formatError(
                "SYNTAX", "Unknown keyword after CREATE", codeText,
                std::format("Unexpected token '{}' after CREATE. Expected TABLE or DATABASE.",
                            actualLexeme_),
                line_, column_));
            break;
        }
        case SyntaxError::UnknownDropKeyword: {
            setMessage(formatError(
                "SYNTAX", "Unknown keyword after DROP", codeText,
                std::format("Unexpected token '{}' after DROP. Expected TABLE or DATABASE.",
                            actualLexeme_),
                line_, column_));
            break;
        }
        case SyntaxError::UnknownShowKeyword: {
            setMessage(formatError(
                "SYNTAX", "Unknown keyword after SHOW", codeText,
                std::format(
                    "Unexpected token '{}' after SHOW. Expected TABLES, DATABASES or COLUMNS.",
                    actualLexeme_),
                line_, column_));
            break;
        }
        case SyntaxError::ExpectedComparisonOperator: {
            setMessage(formatError(
                "SYNTAX", "Expected comparison operator", codeText,
                std::format("Expected a comparison operator (==, !=, >=, <=, >, <) but got '{}'.",
                            actualLexeme_),
                line_, column_));
            break;
        }
        case SyntaxError::UnknownCommand: {
            setMessage(formatError("SYNTAX", "Unknown command", codeText,
                                   std::format("'{}' is not a recognized command.", actualLexeme_),
                                   line_, column_));
            break;
        }
        default: {
            setMessage(formatError("SYNTAX", "Unknown", "E-SYNTAX-UNKNOWN",
                                   "An unknown syntax error occurred.", line_, column_));
            break;
        }
    }
}

TypeException::TypeException(TypeError code, int lineNumber, int columnNumber,
                             std::string_view actualLexeme, std::string_view expectedLexeme)
    : ZakayoException(lineNumber, columnNumber, actualLexeme, expectedLexeme) {
    const std::string codeText = std::format("E-TYPE-{}", detail::errorCodeName(code));

    switch (code) {
        case TypeError::LimitNotInt: {
            setMessage(formatError(
                "TYPE", "Invalid LIMIT value", codeText,
                std::format("LIMIT value '{}' is not valid. LIMIT requires an INT.", actualLexeme_),
                line_, column_));
            break;
        }
        case TypeError::NegativeLimit: {
            setMessage(
                formatError("TYPE", "NEGATIVE LIMIT", codeText,
                            std::format("LIMIT value '{}' should not be negative.", actualLexeme_),
                            line_, column_));
            break;
        }
        case TypeError::LikeRequiresString: {
            setMessage(formatError(
                "TYPE", "LIKE requires a STRING column", codeText,
                std::format(
                    "Column '{}' is not of type STRING. LIKE can only be used on STRING columns.",
                    actualLexeme_),
                line_, column_));
            break;
        }
        case TypeError::InvalidNumericLiteral: {
            setMessage(formatError(
                "TYPE", "Invalid numeric literal", codeText,
                std::format(
                    "'{}' is not a valid numeric literal. Expected a valid INT or FLOAT value.",
                    actualLexeme_),
                line_, column_));
            break;
        }
        default: {
            setMessage(formatError("TYPE", "Unknown", "E-TYPE-UNKNOWN",
                                   "An unknown type error occurred.", line_, column_));
            break;
        }
    }
}

RuntimeException::RuntimeException(RuntimeError code, int lineNumber, int columnNumber,
                                   std::string_view actualLexeme, std::string_view expectedLexeme)
    : ZakayoException(lineNumber, columnNumber, actualLexeme, expectedLexeme) {
    const std::string codeText = std::format("E-RUNTIME-{}", detail::errorCodeName(code));

    switch (code) {
        case RuntimeError::InvalidFileExtension: {
            setMessage(
                formatError("RUNTIME", "Invalid file extension", codeText,
                            std::format("File '{}' must have a '.zk' extension.", actualLexeme_),
                            line_, column_));
            break;
        }
        case RuntimeError::FileNotProvided: {
            setMessage(formatError("RUNTIME", "No input file provided", codeText,
                                   "No input file specified. Usage: zakayo <script>.zk", line_,
                                   column_));
            break;
        }
        case RuntimeError::FileNotFound: {
            setMessage(formatError(
                "RUNTIME", "File not found", codeText,
                std::format("Failed to open file '{}'. Ensure the file exists and path is correct.",
                            actualLexeme_),
                line_, column_));
            break;
        }
        case RuntimeError::ColumnNotFound: {
            setMessage(formatError("RUNTIME", "Column not found", codeText,
                                   std::format("Column '{}' does not exist in Table '{}'. ",
                                               actualLexeme_, expectedLexeme_),
                                   line_, column_));
            break;
        }
        case RuntimeError::TableNotFound: {
            setMessage(formatError("RUNTIME", "Table not found", codeText,
                                   std::format("Table '{}' does not exist in Database '{}'. ",
                                               actualLexeme_, expectedLexeme_),
                                   line_, column_));
            break;
        }
        case RuntimeError::NoDatabases: {
            setMessage(
                formatError("RUNTIME", "No databases found", codeText,
                            "No databases exist. Create a database first using CREATE DATABASE.",
                            line_, column_));
            break;
        }
        case RuntimeError::ColumnCountMismatch: {
            setMessage(formatError(
                "RUNTIME", "Column count mismatch", codeText,
                std::format(
                    "INSERT value count does not match column count. Got '{}', expected '{}'.",
                    actualLexeme_, expectedLexeme_),
                line_, column_));
            break;
        }
        case RuntimeError::InsertTypeMismatch: {
            setMessage(formatError(
                "RUNTIME", "Type mismatch on insert", codeText,
                std::format("One or more values do not match the column types of Table '{}'.",
                            actualLexeme_),
                line_, column_));
            break;
        }
        case RuntimeError::LikePatternTooShort: {
            setMessage(formatError("RUNTIME", "LIKE pattern too short", codeText,
                                   std::format("The LIKE pattern '{}' is too short. Pattern must "
                                               "be at least 2 characters long (e.g. 'A%').",
                                               actualLexeme_),
                                   line_, column_, false));
            break;
        }
        case RuntimeError::TableAlreadyExists: {
            setMessage(formatError(
                "RUNTIME", "Table already exists", codeText,
                std::format(
                    "Table '{}' already exists in database '{}' either in memory or on disk.",
                    actualLexeme_, expectedLexeme_),
                line_, column_));
            break;
        }
        case RuntimeError::DuplicateColumnName: {
            setMessage(formatError("RUNTIME", "Duplicate column name", codeText,
                                   std::format("Column '{}' already exists in table '{}'.",
                                               actualLexeme_, expectedLexeme_),
                                   line_, column_));
            break;
        }
        case RuntimeError::NoDatabaseSelected: {
            setMessage(formatError("RUNTIME", "No database selected", codeText,
                                   std::format("No database is currently selected. Use 'USE "
                                               "<database_name>' before running '{}'.",
                                               actualLexeme_),
                                   line_, column_));
            break;
        }
        case RuntimeError::TransactionAlreadyActive: {
            setMessage(formatError(
                "RUNTIME", "Transaction already active", codeText,
                "A transaction is already active. Commit or roll back the current transaction "
                "before starting a new one.",
                line_, column_));
            break;
        }
        case RuntimeError::NoActiveTransaction: {
            setMessage(formatError(
                "RUNTIME", "No active transaction", codeText,
                std::format("No transaction is active. Use 'BEGIN' or 'START TRANSACTION' before "
                            "running '{}'.",
                            actualLexeme_),
                line_, column_));
            break;
        }
        case RuntimeError::TransactionRestricted: {
            setMessage(formatError(
                "RUNTIME", "Operation restricted during transaction", codeText,
                std::format("'{}' is not allowed while a transaction is active. Commit or roll "
                            "back the transaction first.",
                            actualLexeme_),
                line_, column_));
            break;
        }
        case RuntimeError::PersistenceFailure: {
            setMessage(formatError(
                "RUNTIME", "Durable persistence failed", codeText,
                std::format("Could not durably persist data for '{}' ({}). The previously "
                            "committed state remains intact.",
                            actualLexeme_, expectedLexeme_),
                line_, column_, false));
            break;
        }
        default: {
            setMessage(formatError("RUNTIME", "Unknown", "E-RUNTIME-UNKNOWN",
                                   "An unknown runtime error occurred.", line_, column_));
            break;
        }
    }
}

} // namespace zakayo
