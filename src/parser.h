#pragma once

// =============================================================================
// 语法分析（Parser）：递归下降，把 Token 流变成 AST（抽象语法树）。
// =============================================================================

#include "ast.h"
#include "lexer.h"
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

/// 解析阶段错误（带消息，消息里可含行:列，见 parser.cpp）。
class ParseError : public std::runtime_error {
 public:
  explicit ParseError(std::string msg) : std::runtime_error(std::move(msg)) {}
};

class Parser {
 public:
  explicit Parser(std::string source);

  /// 解析整个程序：若干顶层 declaration，直到 End。
  std::vector<std::unique_ptr<Stmt>> parse();

 private:
  Token advance();  // 消费当前 Token，读入下一个
  bool check(TokenKind kind) const;
  bool match(TokenKind kind);  // 若当前为 kind 则 advance 并 true
  Token consume(TokenKind kind, std::string_view message);  // 否则抛 ParseError
  Token peek() const;
  Token previous() const;
  bool is_at_end() const;

  std::unique_ptr<Stmt> declaration();  // func / let / statement
  std::unique_ptr<Stmt> func_declaration(bool is_async);
  std::unique_ptr<Stmt> var_declaration();
  std::unique_ptr<Stmt> statement();
  std::unique_ptr<Stmt> print_statement();
  std::unique_ptr<Stmt> if_statement();
  std::unique_ptr<Stmt> while_statement();
  std::unique_ptr<Stmt> for_statement();
  std::unique_ptr<Stmt> return_statement();
  std::unique_ptr<Stmt> block_statement();

  /// 表达式入口：从最低优先级 assignment 开始。
  std::unique_ptr<Expr> expression();
  std::unique_ptr<Expr> assignment();  // = 右结合
  std::unique_ptr<Expr> logic_or();
  std::unique_ptr<Expr> logic_and();
  std::unique_ptr<Expr> equality();
  std::unique_ptr<Expr> comparison();
  std::unique_ptr<Expr> term();
  std::unique_ptr<Expr> factor();
  std::unique_ptr<Expr> unary();
  /// 后缀：函数调用 ()、下标 []，可链式。
  std::unique_ptr<Expr> postfix();
  std::unique_ptr<Expr> primary();

  Lexer lexer_;
  Token current_{};
  Token previous_{};
};
