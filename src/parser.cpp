// 递归下降语法分析：与 parser.h 中各规则一一对应；优先级越低的规则越先被「包住」（如 assignment 最弱）。

#include "parser.h"
#include "diagnostics.h"
#include <sstream>

Parser::Parser(std::string source) : lexer_(std::move(source)) {
  current_ = lexer_.next_token();
}

Token Parser::advance() {
  previous_ = current_;
  current_ = lexer_.next_token();
  return previous_;
}

bool Parser::check(TokenKind kind) const { return current_.kind == kind; }

bool Parser::match(TokenKind kind) {
  if (!check(kind)) return false;
  advance();
  return true;
}

Token Parser::consume(TokenKind kind, std::string_view message) {
  if (check(kind)) return advance();
  std::ostringstream oss;
  oss << message << " (" << format_token_location(current_) << ")";
  throw ParseError(oss.str());
}

Token Parser::peek() const { return current_; }

Token Parser::previous() const { return previous_; }

bool Parser::is_at_end() const { return peek().kind == TokenKind::End; }

std::vector<std::unique_ptr<Stmt>> Parser::parse() {
  std::vector<std::unique_ptr<Stmt>> stmts;
  while (!is_at_end()) {
    stmts.push_back(declaration());
  }
  return stmts;
}

std::unique_ptr<Stmt> Parser::declaration() {
  if (match(TokenKind::Async)) {
    consume(TokenKind::Func, "expect 'func' after 'async'");
    return func_declaration(true);
  }
  if (match(TokenKind::Func)) return func_declaration(false);
  if (match(TokenKind::Let)) return var_declaration();
  return statement();
}

std::unique_ptr<Stmt> Parser::func_declaration(bool is_async) {
  Token name = consume(TokenKind::Identifier, "expect function name");
  consume(TokenKind::LeftParen, "expect '(' after function name");
  std::vector<std::string> params;
  if (!check(TokenKind::RightParen)) {
    do {
      if (params.size() >= 255) throw ParseError("too many parameters");
      Token param = consume(TokenKind::Identifier, "expect parameter name");
      params.emplace_back(param.lexeme.begin(), param.lexeme.end());
    } while (match(TokenKind::Comma));
  }
  consume(TokenKind::RightParen, "expect ')' after parameters");
  auto body = std::unique_ptr<BlockStmt>(dynamic_cast<BlockStmt*>(block_statement().release()));
  if (!body) throw ParseError("expect '{' before function body");
  auto stmt = std::make_unique<FuncStmt>();
  stmt->name.assign(name.lexeme.begin(), name.lexeme.end());
  stmt->params = std::move(params);
  stmt->body = std::move(body);
  stmt->is_async = is_async;
  return stmt;
}

std::unique_ptr<Stmt> Parser::var_declaration() {
  Token name = consume(TokenKind::Identifier, "expect variable name");
  std::unique_ptr<Expr> init;
  if (match(TokenKind::Equal)) init = expression();
  consume(TokenKind::Semicolon, "expect ';' after variable declaration");
  auto stmt = std::make_unique<VarStmt>();
  stmt->name.assign(name.lexeme.begin(), name.lexeme.end());
  stmt->initializer = std::move(init);
  return stmt;
}

std::unique_ptr<Stmt> Parser::statement() {
  if (match(TokenKind::Print)) return print_statement();
  if (match(TokenKind::If)) return if_statement();
  if (match(TokenKind::For)) return for_statement();
  if (match(TokenKind::While)) return while_statement();
  if (match(TokenKind::Return)) return return_statement();
  if (match(TokenKind::LeftBrace)) {
    auto block = std::make_unique<BlockStmt>();
    while (!check(TokenKind::RightBrace) && !is_at_end()) {
      block->statements.push_back(declaration());
    }
    consume(TokenKind::RightBrace, "expect '}' after block");
    return block;
  }
  auto stmt = std::make_unique<ExprStmt>();
  stmt->expr = expression();
  consume(TokenKind::Semicolon, "expect ';' after expression");
  return stmt;
}

std::unique_ptr<Stmt> Parser::print_statement() {
  auto stmt = std::make_unique<PrintStmt>();
  stmt->expr = expression();
  consume(TokenKind::Semicolon, "expect ';' after value");
  return stmt;
}

std::unique_ptr<Stmt> Parser::if_statement() {
  consume(TokenKind::LeftParen, "expect '(' after 'if'");
  auto stmt = std::make_unique<IfStmt>();
  stmt->condition = expression();
  consume(TokenKind::RightParen, "expect ')' after if condition");
  stmt->then_branch = statement();
  if (match(TokenKind::Else)) stmt->else_branch = statement();
  return stmt;
}

std::unique_ptr<Stmt> Parser::for_statement() {
  consume(TokenKind::LeftParen, "expect '(' after 'for'");
  auto stmt = std::make_unique<ForStmt>();
  if (match(TokenKind::Semicolon)) {
    // no initializer
  } else if (match(TokenKind::Let)) {
    Token name = consume(TokenKind::Identifier, "expect variable name");
    std::unique_ptr<Expr> init;
    if (match(TokenKind::Equal)) init = expression();
    consume(TokenKind::Semicolon, "expect ';' after for-loop variable initializer");
    auto v = std::make_unique<VarStmt>();
    v->name.assign(name.lexeme.begin(), name.lexeme.end());
    v->initializer = std::move(init);
    stmt->initializer = std::move(v);
  } else {
    auto ex = std::make_unique<ExprStmt>();
    ex->expr = expression();
    consume(TokenKind::Semicolon, "expect ';' after for-loop expression");
    stmt->initializer = std::move(ex);
  }
  if (!check(TokenKind::Semicolon)) stmt->condition = expression();
  consume(TokenKind::Semicolon, "expect ';' after for-loop condition");
  if (!check(TokenKind::RightParen)) stmt->increment = expression();
  consume(TokenKind::RightParen, "expect ')' after for clauses");
  stmt->body = statement();
  return stmt;
}

std::unique_ptr<Stmt> Parser::while_statement() {
  consume(TokenKind::LeftParen, "expect '(' after 'while'");
  auto stmt = std::make_unique<WhileStmt>();
  stmt->condition = expression();
  consume(TokenKind::RightParen, "expect ')' after condition");
  stmt->body = statement();
  return stmt;
}

std::unique_ptr<Stmt> Parser::return_statement() {
  auto stmt = std::make_unique<ReturnStmt>();
  if (!check(TokenKind::Semicolon)) stmt->value = expression();
  consume(TokenKind::Semicolon, "expect ';' after return");
  return stmt;
}

std::unique_ptr<Stmt> Parser::block_statement() {
  consume(TokenKind::LeftBrace, "expect '{'");
  auto block = std::make_unique<BlockStmt>();
  while (!check(TokenKind::RightBrace) && !is_at_end()) {
    block->statements.push_back(declaration());
  }
  consume(TokenKind::RightBrace, "expect '}' after block");
  return block;
}

std::unique_ptr<Expr> Parser::expression() { return assignment(); }

/// 赋值右结合；左值只能是标识符或下标表达式。
std::unique_ptr<Expr> Parser::assignment() {
  auto expr = logic_or();
  if (match(TokenKind::Equal)) {
    if (auto* name = dynamic_cast<NameExpr*>(expr.get())) {
      std::string n = name->name;
      auto val = assignment();
      auto assign = std::make_unique<AssignExpr>();
      assign->name = std::move(n);
      assign->value = std::move(val);
      return assign;
    }
    if (auto* ix = dynamic_cast<IndexExpr*>(expr.get())) {
      auto ai = std::make_unique<AssignIndexExpr>();
      ai->object = std::move(ix->object);
      ai->index = std::move(ix->index);
      expr.reset();
      ai->value = assignment();
      return ai;
    }
    throw ParseError(std::string("invalid assignment target (") + format_token_location(current_) + ")");
  }
  return expr;
}

std::unique_ptr<Expr> Parser::logic_or() {
  auto expr = logic_and();
  while (match(TokenKind::OrOr)) {
    auto op = previous_.kind;
    auto right = logic_and();
    auto bin = std::make_unique<BinaryExpr>();
    bin->left = std::move(expr);
    bin->op = op;
    bin->right = std::move(right);
    expr = std::move(bin);
  }
  return expr;
}

std::unique_ptr<Expr> Parser::logic_and() {
  auto expr = equality();
  while (match(TokenKind::AndAnd)) {
    auto op = previous_.kind;
    auto right = equality();
    auto bin = std::make_unique<BinaryExpr>();
    bin->left = std::move(expr);
    bin->op = op;
    bin->right = std::move(right);
    expr = std::move(bin);
  }
  return expr;
}

std::unique_ptr<Expr> Parser::equality() {
  auto expr = comparison();
  while (match(TokenKind::BangEqual) || match(TokenKind::EqualEqual)) {
    auto op = previous_.kind;
    auto right = comparison();
    auto bin = std::make_unique<BinaryExpr>();
    bin->left = std::move(expr);
    bin->op = op;
    bin->right = std::move(right);
    expr = std::move(bin);
  }
  return expr;
}

std::unique_ptr<Expr> Parser::comparison() {
  auto expr = term();
  while (match(TokenKind::Greater) || match(TokenKind::GreaterEqual) || match(TokenKind::Less) ||
         match(TokenKind::LessEqual)) {
    auto op = previous_.kind;
    auto right = term();
    auto bin = std::make_unique<BinaryExpr>();
    bin->left = std::move(expr);
    bin->op = op;
    bin->right = std::move(right);
    expr = std::move(bin);
  }
  return expr;
}

std::unique_ptr<Expr> Parser::term() {
  auto expr = factor();
  while (match(TokenKind::Minus) || match(TokenKind::Plus)) {
    auto op = previous_.kind;
    auto right = factor();
    auto bin = std::make_unique<BinaryExpr>();
    bin->left = std::move(expr);
    bin->op = op;
    bin->right = std::move(right);
    expr = std::move(bin);
  }
  return expr;
}

std::unique_ptr<Expr> Parser::factor() {
  auto expr = unary();
  while (match(TokenKind::Slash) || match(TokenKind::Star)) {
    auto op = previous_.kind;
    auto right = unary();
    auto bin = std::make_unique<BinaryExpr>();
    bin->left = std::move(expr);
    bin->op = op;
    bin->right = std::move(right);
    expr = std::move(bin);
  }
  return expr;
}

std::unique_ptr<Expr> Parser::unary() {
  if (match(TokenKind::Await)) {
    auto inner = unary();
    auto a = std::make_unique<AwaitExpr>();
    a->inner = std::move(inner);
    return a;
  }
  if (match(TokenKind::Bang) || match(TokenKind::Minus)) {
    auto op = previous_.kind;
    auto operand = unary();
    auto u = std::make_unique<UnaryExpr>();
    u->op = op;
    u->operand = std::move(operand);
    return u;
  }
  return postfix();
}

/// 后缀：(...) 调用、[...] 下标，可连续出现如 f()[0]。
std::unique_ptr<Expr> Parser::postfix() {
  auto expr = primary();
  for (;;) {
    if (match(TokenKind::LeftParen)) {
      auto* name_expr = dynamic_cast<NameExpr*>(expr.get());
      if (!name_expr) throw ParseError("can only call named functions");
      std::string callee = name_expr->name;
      std::vector<std::unique_ptr<Expr>> args;
      if (!check(TokenKind::RightParen)) {
        do {
          if (args.size() >= 255) throw ParseError("too many arguments");
          args.push_back(expression());
        } while (match(TokenKind::Comma));
      }
      consume(TokenKind::RightParen, "expect ')' after arguments");
      auto call = std::make_unique<CallExpr>();
      call->callee = std::move(callee);
      call->arguments = std::move(args);
      expr = std::move(call);
    } else if (match(TokenKind::LeftBracket)) {
      auto idx = std::make_unique<IndexExpr>();
      idx->object = std::move(expr);
      idx->index = expression();
      consume(TokenKind::RightBracket, "expect ']' after index");
      expr = std::move(idx);
    } else {
      break;
    }
  }
  return expr;
}

std::unique_ptr<Expr> Parser::primary() {
  if (match(TokenKind::False)) {
    auto e = std::make_unique<BoolExpr>();
    e->value = false;
    return e;
  }
  if (match(TokenKind::True)) {
    auto e = std::make_unique<BoolExpr>();
    e->value = true;
    return e;
  }
  if (match(TokenKind::Nil)) {
    return std::make_unique<NilExpr>();
  }
  if (match(TokenKind::Number)) {
    auto e = std::make_unique<NumberExpr>();
    e->value = std::stod(std::string(previous_.lexeme));
    return e;
  }
  if (match(TokenKind::String)) {
    auto e = std::make_unique<StringExpr>();
    std::string_view raw = previous_.lexeme;
    if (raw.size() >= 2) raw = raw.substr(1, raw.size() - 2);
    e->value.assign(raw.begin(), raw.end());
    return e;
  }
  if (match(TokenKind::LeftParen)) {
    auto e = std::make_unique<GroupExpr>();
    e->inner = expression();
    consume(TokenKind::RightParen, "expect ')' after expression");
    return e;
  }
  if (match(TokenKind::LeftBracket)) {
    auto arr = std::make_unique<ArrayExpr>();
    if (!check(TokenKind::RightBracket)) {
      do {
        arr->elements.push_back(expression());
      } while (match(TokenKind::Comma));
    }
    consume(TokenKind::RightBracket, "expect ']' after array literal");
    return arr;
  }
  if (match(TokenKind::Identifier)) {
    auto e = std::make_unique<NameExpr>();
    e->name.assign(previous_.lexeme.begin(), previous_.lexeme.end());
    return e;
  }
  throw ParseError(std::string("expect expression (") + format_token_location(current_) + ")");
}
