#pragma once

// =============================================================================
// 抽象语法树（AST）：Expr = 表达式节点，Stmt = 语句节点。
// 编译器遍历这些结构生成字节码；不含行号（需要可后续扩展带 Token 位置）。
// =============================================================================

#include "lexer.h"
#include <memory>
#include <string>
#include <vector>

/// 所有表达式节点的公共基类。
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

/// await expr：对 Task 开始调用；非 Task 则原样传递（便于混用同步值）。
struct AwaitExpr : Expr {
  std::unique_ptr<Expr> inner;
};

struct BinaryExpr : Expr {
  std::unique_ptr<Expr> left;
  TokenKind op{};
  std::unique_ptr<Expr> right;
};

/// 函数调用：目前 callee 仅为标识符名（与 postfix 解析方式一致）。
struct CallExpr : Expr {
  std::string callee;
  std::vector<std::unique_ptr<Expr>> arguments;
};

/// 对变量的赋值：name = value
struct AssignExpr : Expr {
  std::string name;
  std::unique_ptr<Expr> value;
};

/// 下标访问：object[index]，可作为赋值左值经 parser 转成 AssignIndexExpr。
struct IndexExpr : Expr {
  std::unique_ptr<Expr> object;
  std::unique_ptr<Expr> index;
};

/// 下标赋值：object[index] = value（栈上求值顺序由编译器保证）。
struct AssignIndexExpr : Expr {
  std::unique_ptr<Expr> object;
  std::unique_ptr<Expr> index;
  std::unique_ptr<Expr> value;
};

/// 数组字面量：[ e0, e1, ... ]
struct ArrayExpr : Expr {
  std::vector<std::unique_ptr<Expr>> elements;
};

/// 所有语句节点的公共基类。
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

/// C 风格 for：(init; cond; inc) body，各段可省略。
struct ForStmt : Stmt {
  std::unique_ptr<Stmt> initializer;
  std::unique_ptr<Expr> condition;
  std::unique_ptr<Expr> increment;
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
  bool is_async{false};
};
