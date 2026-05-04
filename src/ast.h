#pragma once

#include "lexer.h"
#include <memory>
#include <string>
#include <vector>

struct Expr {
  virtual ~Expr() = default;
};

struct NumberExpr : Expr {
  double value{};
};

struct StringExpr : Expr {
  std::string value;
};

struct BoolExpr : Expr {
  bool value{};
};

struct NilExpr : Expr {};

struct NameExpr : Expr {
  std::string name;
};

struct GroupExpr : Expr {
  std::unique_ptr<Expr> inner;
};

struct UnaryExpr : Expr {
  TokenKind op{};
  std::unique_ptr<Expr> operand;
};

struct BinaryExpr : Expr {
  std::unique_ptr<Expr> left;
  TokenKind op{};
  std::unique_ptr<Expr> right;
};

struct CallExpr : Expr {
  std::string callee;
  std::vector<std::unique_ptr<Expr>> arguments;
};

struct AssignExpr : Expr {
  std::string name;
  std::unique_ptr<Expr> value;
};

struct Stmt {
  virtual ~Stmt() = default;
};

struct ExprStmt : Stmt {
  std::unique_ptr<Expr> expr;
};

struct PrintStmt : Stmt {
  std::unique_ptr<Expr> expr;
};

struct BlockStmt : Stmt {
  std::vector<std::unique_ptr<Stmt>> statements;
};

struct IfStmt : Stmt {
  std::unique_ptr<Expr> condition;
  std::unique_ptr<Stmt> then_branch;
  std::unique_ptr<Stmt> else_branch;
};

struct WhileStmt : Stmt {
  std::unique_ptr<Expr> condition;
  std::unique_ptr<Stmt> body;
};

struct ReturnStmt : Stmt {
  std::unique_ptr<Expr> value;
};

struct VarStmt : Stmt {
  std::string name;
  std::unique_ptr<Expr> initializer;
};

struct FuncStmt : Stmt {
  std::string name;
  std::vector<std::string> params;
  std::unique_ptr<BlockStmt> body;
};
