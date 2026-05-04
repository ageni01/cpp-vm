#pragma once

#include <string>
#include <string_view>

enum class TokenKind {
  LeftParen,
  RightParen,
  LeftBrace,
  RightBrace,
  Comma,
  Semicolon,
  Plus,
  Minus,
  Star,
  Slash,
  Bang,
  BangEqual,
  Equal,
  EqualEqual,
  Greater,
  GreaterEqual,
  Less,
  LessEqual,
  AndAnd,
  OrOr,
  Identifier,
  String,
  Number,
  Let,
  Func,
  If,
  Else,
  While,
  Return,
  Print,
  True,
  False,
  Nil,
  End,
  Error,
};

struct Token {
  TokenKind kind{TokenKind::Error};
  std::string_view lexeme{};
  int line{1};
};

class Lexer {
 public:
  explicit Lexer(std::string source);

  Token next_token();

 private:
  char advance();
  char peek() const;
  char peek_next() const;
  bool match(char expected);
  void skip_whitespace();
  Token make_token(TokenKind kind);
  Token error_token(std::string_view message);
  Token string();
  Token number();
  Token identifier();

  std::string source_;
  std::size_t start_{0};
  std::size_t current_{0};
  int line_{1};
};
