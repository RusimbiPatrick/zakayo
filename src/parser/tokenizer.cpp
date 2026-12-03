#include <zakayo/parser/tokenizer.hpp>

#include <algorithm>
#include <cctype>
#include <ranges>
#include <utility>

namespace zakayo {

namespace {

constexpr Keyword kKeywords[] = {
    {"CREATE", TokenType::Create},
    {"DROP", TokenType::Drop},
    {"SHOW", TokenType::Show},
    {"SAVE", TokenType::Save},
    {"LOAD", TokenType::Load},
    {"TABLE", TokenType::Table},
    {"TABLES", TokenType::Tables},
    {"RENAME", TokenType::Rename},
    {"COLUMN", TokenType::Column},
    {"COLUMNS", TokenType::Columns},
    {"DATABASE", TokenType::Database},
    {"DATABASES", TokenType::Databases},
    {"USE", TokenType::Use},
    {"BEGIN", TokenType::Begin},
    {"COMMIT", TokenType::Commit},
    {"ROLLBACK", TokenType::Rollback},
    {"START", TokenType::Start},
    {"TRANSACTION", TokenType::Transaction},
    {"INSERT", TokenType::Insert},
    {"INTO", TokenType::Into},
    {"VALUES", TokenType::Values},
    {"SELECT", TokenType::Select},
    {"FROM", TokenType::From},
    {"DELETE", TokenType::Delete},
    {"TRUNCATE", TokenType::Truncate},
    {"UPDATE", TokenType::Update},
    {"AS", TokenType::As},
    {"DISTINCT", TokenType::Distinct},
    {"SET", TokenType::Set},
    {"WHERE", TokenType::Where},
    {"LIMIT", TokenType::Limit},
    {"LIKE", TokenType::Like},
    {"IN", TokenType::In},
    {"EXISTS", TokenType::Exists},
    {"GROUP", TokenType::Group},
    {"HAVING", TokenType::Having},
    {"ORDER", TokenType::Order},
    {"BY", TokenType::By},
    {"TO", TokenType::To},
    {"JOIN", TokenType::Join},
    {"INNER", TokenType::Inner},
    {"LEFT", TokenType::Left},
    {"RIGHT", TokenType::Right},
    {"FULL", TokenType::Full},
    {"OUTER", TokenType::Outer},
    {"ALTER", TokenType::Alter},
    {"ADD", TokenType::Add},
    {"ON", TokenType::On},
    {"ASC", TokenType::Asc},
    {"DESC", TokenType::Desc},
    {"COUNT", TokenType::Count},
    {"SUM", TokenType::Sum},
    {"AVG", TokenType::Avg},
    {"MIN", TokenType::Min},
    {"MAX", TokenType::Max},
    {"INT", TokenType::Int},
    {"DOUBLE", TokenType::Double},
    {"STRING", TokenType::StringType},
    {"BOOL", TokenType::Bool},
    {"AND", TokenType::And},
    {"OR", TokenType::Or},
    {"NOT", TokenType::Not},
    {"TRUE", TokenType::True},
    {"FALSE", TokenType::False},
    {"NULL", TokenType::Null},
};

TokenType keywordType(std::string_view text) {
    const auto iterator = std::ranges::find(kKeywords, text, &Keyword::text);
    return iterator != std::ranges::end(kKeywords) ? iterator->type : TokenType::Identifier;
}

} // namespace

Tokenizer::Tokenizer(std::string_view text, int startLine)
    : input_(text), position_(0), line_(startLine), column_(1) {}

char Tokenizer::currentCharacter() const noexcept {
    if (position_ >= input_.size())
        return '\0';

    return input_[position_];
}

void Tokenizer::advance() {
    if (currentCharacter() == '\n') {
        ++line_;
        column_ = 1;
    }
    else {
        ++column_;
    }

    ++position_;
}

void Tokenizer::skipWhitespace() {
    while (std::isspace(static_cast<unsigned char>(currentCharacter())) != 0) {
        advance();
    }
}

Token Tokenizer::nextToken() {
    skipWhitespace();

    const int tokenLine = line_;
    const int tokenColumn = column_;
    const char character = currentCharacter();

    if (character == '\0') {
        return Token(TokenType::EndOfFile, "", tokenLine, tokenColumn);
    }

    if (std::isalpha(static_cast<unsigned char>(character)) != 0 || character == '_') {
        std::string identifier;

        while (std::isalnum(static_cast<unsigned char>(currentCharacter())) != 0 ||
               currentCharacter() == '_') {
            identifier +=
                static_cast<char>(std::toupper(static_cast<unsigned char>(currentCharacter())));
            advance();
        }

        return Token(keywordType(identifier), std::move(identifier), tokenLine, tokenColumn);
    }

    if (std::isdigit(static_cast<unsigned char>(character)) != 0 ||
        (character == '-' && position_ + 1 < input_.size() &&
         std::isdigit(static_cast<unsigned char>(input_[position_ + 1])) != 0)) {
        std::string number;

        if (character == '-') {
            number += character;
            advance();
        }

        while (std::isdigit(static_cast<unsigned char>(currentCharacter())) != 0) {
            number += currentCharacter();
            advance();
        }

        if (currentCharacter() == '.') {
            number += '.';
            advance();

            while (std::isdigit(static_cast<unsigned char>(currentCharacter())) != 0) {
                number += currentCharacter();
                advance();
            }
        }

        return Token(TokenType::Number, std::move(number), tokenLine, tokenColumn);
    }

    if (character == '"') {
        advance();

        std::string stringValue;
        while (currentCharacter() != '"' && currentCharacter() != '\0') {
            stringValue += currentCharacter();
            advance();
        }

        if (currentCharacter() == '"')
            advance();

        return Token(TokenType::String, std::move(stringValue), tokenLine, tokenColumn);
    }

    const auto startsWith = [this](std::string_view text) {
        return position_ + text.size() <= input_.size() &&
               input_.compare(position_, text.size(), text) == 0;
    };

    if (startsWith("==")) {
        advance();
        advance();
        return Token(TokenType::EqualEqual, "==", tokenLine, tokenColumn);
    }

    if (startsWith("!=")) {
        advance();
        advance();
        return Token(TokenType::NotEqual, "!=", tokenLine, tokenColumn);
    }

    if (startsWith(">=")) {
        advance();
        advance();
        return Token(TokenType::GreaterEqual, ">=", tokenLine, tokenColumn);
    }

    if (startsWith("<=")) {
        advance();
        advance();
        return Token(TokenType::LessEqual, "<=", tokenLine, tokenColumn);
    }

    advance();

    switch (character) {
        case '=': return Token(TokenType::Equal, "=", tokenLine, tokenColumn);
        case '>': return Token(TokenType::Greater, ">", tokenLine, tokenColumn);
        case '<': return Token(TokenType::Less, "<", tokenLine, tokenColumn);
        case '(': return Token(TokenType::LeftParen, "(", tokenLine, tokenColumn);
        case ')': return Token(TokenType::RightParen, ")", tokenLine, tokenColumn);
        case ',': return Token(TokenType::Comma, ",", tokenLine, tokenColumn);
        case '*': return Token(TokenType::Star, "*", tokenLine, tokenColumn);
        case ':': return Token(TokenType::Colon, ":", tokenLine, tokenColumn);
        case ';': return Token(TokenType::Semicolon, ";", tokenLine, tokenColumn);
        case '.': return Token(TokenType::Dot, ".", tokenLine, tokenColumn);
        default:
            return Token(TokenType::Unknown, std::string(1, character), tokenLine, tokenColumn);
    }
}

} // namespace zakayo
