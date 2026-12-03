#pragma once

#include <string>
#include <string_view>

namespace zakayo {

enum class TokenType {
    // ----- Literals & Identifiers -----
    Identifier,
    Number,
    String,
    True,
    False,
    Null,

    // ----- Database Commands -----
    Create,
    Drop,
    Show,
    Save,
    Load,
    Database,
    Databases,
    Use,
    Begin,
    Commit,
    Rollback,
    Start,
    Transaction,

    // ----- Table Keywords -----
    Table,
    Tables,
    Rename,
    Column,
    Columns,

    // ----- Data Operations -----
    Insert,
    Into,
    Values,
    Select,
    From,
    Delete,
    Truncate,
    Update,
    As,
    Distinct,
    Set,
    Where,
    Limit,
    Like,
    In,
    Exists,
    Group,
    Having,
    Order,
    By,
    To,
    Asc,
    Desc,
    Join,
    Inner,
    Left,
    Right,
    Full,
    Outer,
    Alter,
    Add,
    On,

    // ----- Aggregate Functions -----
    Count,
    Avg,
    Sum,
    Min,
    Max,

    // ----- Data Types -----
    Int,
    Double,
    StringType,
    Bool,

    // ----- Logical Operators -----
    EqualEqual,
    NotEqual,
    Equal,
    Greater,
    Less,
    GreaterEqual,
    LessEqual,
    And,
    Or,
    Not,

    // ----- Symbols -----
    LeftParen,
    RightParen,
    Comma,
    Star,
    Colon,
    Semicolon,
    Dot,

    // ----- End of tokens -----
    EndOfFile,
    Unknown,
};

struct Keyword {
    std::string_view text;
    TokenType type;
};

class Token {
  public:
    Token();
    Token(TokenType type, std::string lexeme, int line, int column);

    [[nodiscard]] TokenType type() const noexcept;
    [[nodiscard]] const std::string& lexeme() const noexcept;
    [[nodiscard]] int line() const noexcept;
    [[nodiscard]] int column() const noexcept;

  private:
    TokenType type_;
    std::string lexeme_;
    int line_;
    int column_;
};

[[nodiscard]] std::string_view tokenTypeName(TokenType type);

} // namespace zakayo
