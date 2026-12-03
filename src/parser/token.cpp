#include <zakayo/parser/token.hpp>

#include <string_view>
#include <utility>

namespace zakayo {

Token::Token() : type_(TokenType::Unknown), line_(0), column_(0) {}

Token::Token(TokenType type, std::string lexeme, int line, int column)
    : type_(type), lexeme_(std::move(lexeme)), line_(line), column_(column) {}

TokenType Token::type() const noexcept {
    return type_;
}

const std::string& Token::lexeme() const noexcept {
    return lexeme_;
}

int Token::line() const noexcept {
    return line_;
}

int Token::column() const noexcept {
    return column_;
}

std::string_view tokenTypeName(TokenType type) {
    switch (type) {
        case TokenType::Create: return "CREATE";
        case TokenType::Drop: return "DROP";
        case TokenType::Show: return "SHOW";
        case TokenType::Save: return "SAVE";
        case TokenType::Load: return "LOAD";
        case TokenType::Table: return "TABLE";
        case TokenType::Tables: return "TABLES";
        case TokenType::Column: return "COLUMN";
        case TokenType::Columns: return "COLUMNS";
        case TokenType::Database: return "DATABASE";
        case TokenType::Databases: return "DATABASES";
        case TokenType::Use: return "USE";
        case TokenType::Begin: return "BEGIN";
        case TokenType::Commit: return "COMMIT";
        case TokenType::Rollback: return "ROLLBACK";
        case TokenType::Start: return "START";
        case TokenType::Transaction: return "TRANSACTION";
        case TokenType::Insert: return "INSERT";
        case TokenType::Into: return "INTO";
        case TokenType::Values: return "VALUES";
        case TokenType::Select: return "SELECT";
        case TokenType::From: return "FROM";
        case TokenType::Delete: return "DELETE";
        case TokenType::Update: return "UPDATE";
        case TokenType::Set: return "SET";
        case TokenType::Where: return "WHERE";
        case TokenType::Limit: return "LIMIT";
        case TokenType::Like: return "LIKE";
        case TokenType::In: return "IN";
        case TokenType::Exists: return "EXISTS";
        case TokenType::Group: return "GROUP";
        case TokenType::Having: return "HAVING";
        case TokenType::Order: return "ORDER";
        case TokenType::By: return "BY";
        case TokenType::Asc: return "ASC";
        case TokenType::Desc: return "DESC";
        case TokenType::Count: return "COUNT";
        case TokenType::Avg: return "AVG";
        case TokenType::Sum: return "SUM";
        case TokenType::Min: return "MIN";
        case TokenType::Max: return "MAX";
        case TokenType::Int: return "INT";
        case TokenType::Double: return "DOUBLE";
        case TokenType::StringType: return "STRING";
        case TokenType::Bool: return "BOOL";
        case TokenType::And: return "AND";
        case TokenType::Or: return "OR";
        case TokenType::Not: return "NOT";
        case TokenType::True: return "TRUE";
        case TokenType::False: return "FALSE";
        case TokenType::Null: return "NULL";
        case TokenType::Equal: return "'='";
        case TokenType::EqualEqual: return "'=='";
        case TokenType::NotEqual: return "'!='";
        case TokenType::Greater: return "'>'";
        case TokenType::GreaterEqual: return "'>='";
        case TokenType::Less: return "'<'";
        case TokenType::LessEqual: return "'<='";
        case TokenType::LeftParen: return "'('";
        case TokenType::RightParen: return "')'";
        case TokenType::Comma: return "','";
        case TokenType::Star: return "'*'";
        case TokenType::Semicolon: return "';'";
        case TokenType::Number: return "NUMBER";
        case TokenType::String: return "STRING";
        case TokenType::Identifier: return "IDENTIFIER";
        case TokenType::EndOfFile: return "END OF FILE";
        default: return "UNKNOWN";
    }
}

} // namespace zakayo
