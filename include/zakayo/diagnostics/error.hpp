#pragma once

#include <exception>
#include <string>
#include <string_view>

namespace zakayo {

enum class SyntaxError {
    UnexpectedToken,
    UnrecognizedDataType,
    UnrecognizedValue,
    InvalidLikePattern,
    ExpectedStringAfterLike,
    UnknownCreateKeyword,
    UnknownDropKeyword,
    UnknownShowKeyword,
    ExpectedComparisonOperator,
    UnknownCommand,
};

enum class TypeError {
    LimitNotInt,
    LikeRequiresString,
    InvalidNumericLiteral,
    NegativeLimit,
};

enum class RuntimeError {
    InvalidFileExtension,
    FileNotProvided,
    FileNotFound,
    ColumnNotFound,
    InsertTypeMismatch,
    TableNotFound,
    NoDatabases,
    ColumnCountMismatch,
    LikePatternTooShort,
    TableAlreadyExists,
    DuplicateColumnName,
    NoDatabaseSelected,
    TransactionAlreadyActive,
    NoActiveTransaction,
    TransactionRestricted,
    PersistenceFailure,
};

namespace detail {

[[nodiscard]] const char* errorCodeName(SyntaxError code) noexcept;
[[nodiscard]] const char* errorCodeName(TypeError code) noexcept;
[[nodiscard]] const char* errorCodeName(RuntimeError code) noexcept;

} // namespace detail

class ZakayoException : public std::exception {
  public:
    [[nodiscard]] const char* what() const noexcept override;

  protected:
    ZakayoException(int lineNumber, int columnNumber, std::string_view actualLexeme,
                    std::string_view expectedLexeme);

    void setMessage(std::string message);

    int line_;
    int column_;
    std::string actualLexeme_;
    std::string expectedLexeme_;

  private:
    std::string message_;
};

class SyntaxException : public ZakayoException {
  public:
    SyntaxException(SyntaxError code, int lineNumber, int columnNumber,
                    std::string_view actualLexeme, std::string_view expectedLexeme);
};

class TypeException : public ZakayoException {
  public:
    TypeException(TypeError code, int lineNumber, int columnNumber, std::string_view actualLexeme,
                  std::string_view expectedLexeme);
};

class RuntimeException : public ZakayoException {
  public:
    RuntimeException(RuntimeError code, int lineNumber, int columnNumber,
                     std::string_view actualLexeme, std::string_view expectedLexeme);
};

} // namespace zakayo
