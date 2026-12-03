#pragma once

#include <zakayo/parser/token.hpp>

#include <cstddef>
#include <string>
#include <string_view>

namespace zakayo {

class Tokenizer {
  public:
    explicit Tokenizer(std::string_view text, int startLine = 1);

    [[nodiscard]] Token nextToken();

  private:
    [[nodiscard]] char currentCharacter() const noexcept;
    void advance();
    void skipWhitespace();

    std::string input_;
    std::size_t position_;
    int line_;
    int column_;
};

} // namespace zakayo
