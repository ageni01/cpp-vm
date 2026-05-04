#pragma once

#include "ast.h"
#include "lexer.h"
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

class ParseError : public std::runtime_error {
 public:
  explicit ParseError(std::string msg) : std::runtime_error(std::move(msg)) {}
};

class Parser {
 public:
  explicit Parser(std::string source);

  std::vector<std::unique_ptr<Stmt>> parse();

 private:
  Token advance();
  bool check(TokenKind kind) const;
  bool match(TokenKind kind);
  Token consume(TokenKind kind, std::string_view message);
  Token peek() const;
  Token previous() const;
  bool is_at_end() const;

  std::unique_ptr<Stmt> declaration();
  std::unique_ptr<Stmt> func_declaration();
  std::unique_ptr<Stmt> var_declaration();
  std::unique_ptr<Stmt> statement();
  std::unique_ptr<Stmt> print_statement();
  std::unique_ptr<Stmt> if_statement();
  std::unique_ptr<Stmt> while_statement();
  std::unique_ptr<Stmt> return_statement();
  std::unique_ptr<Stmt> block_statement();
  std::unique_ptr<Expr> expression();
  std::unique_ptr<Expr> assignment();
  std::unique_ptr<Expr> logic_or();
  std::unique_ptr<Expr> logic_and();
  std::unique_ptr<Expr> equality();
  std::unique_ptr<Expr> comparison();
  std::unique_ptr<Expr> term();
  std::unique_ptr<Expr> factor();
  std::unique_ptr<Expr> unary();
  std::unique_ptr<Expr> call();
  std::unique_ptr<Expr> primary();

  Lexer lexer_;
  Token current_{};
  Token previous_{};
};
