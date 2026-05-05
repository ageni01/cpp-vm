#pragma once

// =============================================================================
// 词法分析（Lexer）：把源代码字符流切成 Token 序列，供语法分析使用。
// =============================================================================

#include <string>
#include <string_view>

/// 词法单元种类：标点、运算符、字面量、关键字、文件结束、错误等。
enum class TokenKind
{
  LeftParen,
  RightParen,
  LeftBrace,
  RightBrace,
  LeftBracket,
  RightBracket,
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
  For,
  If,
  Else,
  While,
  Return,
  Print,
  Async,
  Await,
  True,
  False,
  Nil,
  End,
  Error,
};

/// 单个 Token：种类 + 原文切片 + 起始行号/列号（用于报错定位）。
struct Token
{
  TokenKind kind{TokenKind::Error};
  std::string_view lexeme{};
  int line{1};
  int column{1};
};

/// 扫描器：维护当前读入位置，每次 `next_token()` 返回下一个 Token。
class Lexer
{
public:
  explicit Lexer(std::string source);

  Token next_token();

private:
  char advance();    // 读入并前进一个字符，更新行列
  char peek() const; // 偷看当前字符不前进
  char peek_next() const;
  bool match(char expected); // 若当前字符为 expected 则消费并返回 true
  void skip_whitespace();    // 跳过空白与 // 行注释
  Token make_token(TokenKind kind);
  Token error_token(std::string_view message);
  Token string();     // 已读到 opening "，扫描到闭合 "
  Token number();     // 整数或小数
  Token identifier(); // 标识符或关键字

  std::string source_;
  std::size_t start_{0};   // 当前词素在 source_ 中的起点
  std::size_t current_{0}; // 下一个待读位置
  int line_{1};
  int column_{1};
  int token_line_{1};   // 当前词素起始行（make_token 用）
  int token_column_{1}; // 当前词素起始列
};
