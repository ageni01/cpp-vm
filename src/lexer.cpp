// 词法分析器实现：字符流 → Token。

#include "lexer.h"
#include <cctype>
#include <unordered_map>

namespace {

/// 标识符子串到关键字种类；非关键字则仍为 Identifier。
TokenKind keyword_type(std::string_view text) {
  static const std::unordered_map<std::string_view, TokenKind> kKeywords = {
      {"let", TokenKind::Let},     {"func", TokenKind::Func},   {"for", TokenKind::For},
      {"if", TokenKind::If},       {"else", TokenKind::Else},   {"while", TokenKind::While},
      {"return", TokenKind::Return}, {"print", TokenKind::Print}, {"async", TokenKind::Async},
      {"await", TokenKind::Await},     {"true", TokenKind::True},
      {"false", TokenKind::False}, {"nil", TokenKind::Nil},
  };
  auto it = kKeywords.find(text);
  if (it != kKeywords.end()) return it->second;
  return TokenKind::Identifier;
}

}  // namespace

Lexer::Lexer(std::string source) : source_(std::move(source)) {}

char Lexer::advance() {
  if (current_ >= source_.size()) return '\0';
  char c = source_[current_++];
  if (c == '\n') {
    line_++;
    column_ = 1;
  } else if (c != '\0') {
    column_++;
  }
  return c;
}

char Lexer::peek() const {
  if (current_ >= source_.size()) return '\0';
  return source_[current_];
}

char Lexer::peek_next() const {
  if (current_ + 1 >= source_.size()) return '\0';
  return source_[current_ + 1];
}

bool Lexer::match(char expected) {
  if (peek() != expected) return false;
  advance();
  return true;
}

void Lexer::skip_whitespace() {
  for (;;) {
    char c = peek();
    switch (c) {
      case ' ':
      case '\r':
      case '\t':
        advance();
        break;
      case '\n':
        advance();
        break;
      case '/':
        if (peek_next() == '/') {
          while (peek() != '\n' && peek() != '\0') advance();
        } else {
          return;
        }
        break;
      default:
        return;
    }
  }
}

Token Lexer::make_token(TokenKind kind) {
  return Token{kind, std::string_view(source_.data() + start_, current_ - start_), token_line_, token_column_};
}

Token Lexer::error_token(std::string_view message) {
  (void)message;
  return Token{TokenKind::Error, std::string_view(source_.data() + start_, current_ - start_), token_line_,
               token_column_};
}

/// 字符串字面量：假定开引号已消费，读到下一个 " 为止（支持换行符在串内前进）。
Token Lexer::string() {
  while (peek() != '"' && peek() != '\0') {
    if (peek() == '\n') advance();
    else
      advance();
  }
  if (peek() == '\0') return error_token("unterminated string");
  advance();
  return make_token(TokenKind::String);
}

Token Lexer::number() {
  while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
  if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek_next()))) {
    advance();
    while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
  }
  return make_token(TokenKind::Number);
}

Token Lexer::identifier() {
  while (std::isalnum(static_cast<unsigned char>(peek())) || peek() == '_') advance();
  return make_token(keyword_type(std::string_view(source_.data() + start_, current_ - start_)));
}

Token Lexer::next_token() {
  skip_whitespace();
  start_ = current_;
  token_line_ = line_;
  token_column_ = column_;
  char c = advance();
  if (c == '\0') return make_token(TokenKind::End);

  if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') return identifier();
  if (std::isdigit(static_cast<unsigned char>(c))) return number();

  switch (c) {
    case '(':
      return make_token(TokenKind::LeftParen);
    case ')':
      return make_token(TokenKind::RightParen);
    case '{':
      return make_token(TokenKind::LeftBrace);
    case '}':
      return make_token(TokenKind::RightBrace);
    case '[':
      return make_token(TokenKind::LeftBracket);
    case ']':
      return make_token(TokenKind::RightBracket);
    case ',':
      return make_token(TokenKind::Comma);
    case ';':
      return make_token(TokenKind::Semicolon);
    case '+':
      return make_token(TokenKind::Plus);
    case '-':
      return make_token(TokenKind::Minus);
    case '*':
      return make_token(TokenKind::Star);
    case '!':
      return make_token(match('=') ? TokenKind::BangEqual : TokenKind::Bang);
    case '=':
      return make_token(match('=') ? TokenKind::EqualEqual : TokenKind::Equal);
    case '<':
      return make_token(match('=') ? TokenKind::LessEqual : TokenKind::Less);
    case '>':
      return make_token(match('=') ? TokenKind::GreaterEqual : TokenKind::Greater);
    case '/':
      return make_token(TokenKind::Slash);
    case '"':
      return string();
    case '&':
      if (match('&')) return make_token(TokenKind::AndAnd);
      break;
    case '|':
      if (match('|')) return make_token(TokenKind::OrOr);
      break;
    default:
      break;
  }
  return error_token("unexpected character");
}
