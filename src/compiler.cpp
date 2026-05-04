#include "compiler.h"
#include "opcode.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace {

std::uint16_t to_u16(std::size_t v) {
  if (v > std::numeric_limits<std::uint16_t>::max()) {
    throw std::runtime_error("constant index overflow");
  }
  return static_cast<std::uint16_t>(v);
}

void emit_u16(FunctionObject* fn, std::uint16_t v) { fn->write_u16(v); }

void emit_constant(FunctionObject* fn, Value v) {
  std::size_t idx = fn->add_constant(std::move(v));
  fn->write_op(Op::Constant);
  emit_u16(fn, to_u16(idx));
}

std::size_t emit_jump(FunctionObject* fn, Op op) {
  fn->write_op(op);
  std::size_t off = fn->current_offset();
  fn->write_u16(0);
  return off;
}

void patch_jump(FunctionObject* fn, std::size_t offset_u16, std::size_t target_ip) {
  int next = static_cast<int>(offset_u16 + 2);
  int rel = static_cast<int>(target_ip) - next;
  if (rel < std::numeric_limits<std::int16_t>::min() || rel > std::numeric_limits<std::int16_t>::max()) {
    throw std::runtime_error("jump offset too large");
  }
  fn->patch_jump(offset_u16, static_cast<std::uint16_t>(static_cast<std::int16_t>(rel)));
}

void emit_loop(FunctionObject* fn, std::size_t loop_start) {
  fn->write_op(Op::Jump);
  std::size_t off = fn->current_offset();
  int next = static_cast<int>(off + 2);
  int rel = static_cast<int>(loop_start) - next;
  if (rel < std::numeric_limits<std::int16_t>::min() || rel > std::numeric_limits<std::int16_t>::max()) {
    throw std::runtime_error("loop offset too large");
  }
  fn->write_u16(static_cast<std::uint16_t>(static_cast<std::int16_t>(rel)));
}

class Compiler {
 public:
  explicit Compiler(FunctionObject* fn) : fn_(fn) {}

  void compile_block(const std::vector<std::unique_ptr<Stmt>>& stmts) {
    begin_scope();
    for (const auto& s : stmts) compile_stmt(s.get());
    end_scope();
  }

  void compile_stmt(const Stmt* stmt);
  void compile_expr(const Expr* expr);

  void declare_local(const std::string& name) {
    locals_.push_back(name);
    max_locals_ = std::max(max_locals_, static_cast<int>(locals_.size()));
  }

  void begin_scope() { scope_marks_.push_back(locals_.size()); }

  void end_scope() {
    if (scope_marks_.empty()) throw std::logic_error("scope mismatch");
    locals_.resize(scope_marks_.back());
    scope_marks_.pop_back();
  }

  int resolve_local(const std::string& name) const {
    for (int i = static_cast<int>(locals_.size()) - 1; i >= 0; --i) {
      if (locals_[static_cast<std::size_t>(i)] == name) return i;
    }
    return -1;
  }

  int max_locals() const { return max_locals_; }

 private:
  FunctionObject* fn_{};
  std::vector<std::string> locals_;
  std::vector<std::size_t> scope_marks_;
  int max_locals_{0};
  bool in_function_{false};

  void compile_function(const FuncStmt* func);
  /// Top-level (not inside `{ ... }`): `let` binds to globals.
  bool is_global_context() const { return scope_marks_.empty(); }

  void emit_binary_op(TokenKind op);
};

void Compiler::emit_binary_op(TokenKind op) {
  switch (op) {
    case TokenKind::Plus:
      fn_->write_op(Op::Add);
      break;
    case TokenKind::Minus:
      fn_->write_op(Op::Subtract);
      break;
    case TokenKind::Star:
      fn_->write_op(Op::Multiply);
      break;
    case TokenKind::Slash:
      fn_->write_op(Op::Divide);
      break;
    case TokenKind::EqualEqual:
      fn_->write_op(Op::Equal);
      break;
    case TokenKind::BangEqual: {
      fn_->write_op(Op::Equal);
      fn_->write_op(Op::Not);
      break;
    }
    case TokenKind::Greater:
      fn_->write_op(Op::Greater);
      break;
    case TokenKind::GreaterEqual:
      fn_->write_op(Op::Less);
      fn_->write_op(Op::Not);
      break;
    case TokenKind::Less:
      fn_->write_op(Op::Less);
      break;
    case TokenKind::LessEqual:
      fn_->write_op(Op::Greater);
      fn_->write_op(Op::Not);
      break;
    case TokenKind::AndAnd:
      fn_->write_op(Op::And);
      break;
    case TokenKind::OrOr:
      fn_->write_op(Op::Or);
      break;
    default:
      throw std::runtime_error("unknown binary operator");
  }
}

void Compiler::compile_expr(const Expr* expr) {
  if (auto* n = dynamic_cast<const NumberExpr*>(expr)) {
    emit_constant(fn_, Value::make_number(n->value));
    return;
  }
  if (auto* s = dynamic_cast<const StringExpr*>(expr)) {
    emit_constant(fn_, Value::make_string(s->value));
    return;
  }
  if (auto* b = dynamic_cast<const BoolExpr*>(expr)) {
    fn_->write_op(b->value ? Op::True : Op::False);
    return;
  }
  if (dynamic_cast<const NilExpr*>(expr)) {
    fn_->write_op(Op::Nil);
    return;
  }
  if (auto* name = dynamic_cast<const NameExpr*>(expr)) {
    int slot = resolve_local(name->name);
    if (slot >= 0) {
      fn_->write_op(Op::GetLocal);
      fn_->write_byte(static_cast<std::uint8_t>(slot));
    } else {
      std::uint16_t g = fn_->add_global_name(name->name);
      fn_->write_op(Op::GetGlobal);
      emit_u16(fn_, g);
    }
    return;
  }
  if (auto* g = dynamic_cast<const GroupExpr*>(expr)) {
    compile_expr(g->inner.get());
    return;
  }
  if (auto* u = dynamic_cast<const UnaryExpr*>(expr)) {
    compile_expr(u->operand.get());
    if (u->op == TokenKind::Minus) {
      fn_->write_op(Op::Negate);
    } else if (u->op == TokenKind::Bang) {
      fn_->write_op(Op::Not);
    } else {
      throw std::runtime_error("bad unary op");
    }
    return;
  }
  if (auto* b = dynamic_cast<const BinaryExpr*>(expr)) {
    compile_expr(b->left.get());
    compile_expr(b->right.get());
    emit_binary_op(b->op);
    return;
  }
  if (auto* a = dynamic_cast<const AssignExpr*>(expr)) {
    compile_expr(a->value.get());
    int slot = resolve_local(a->name);
    if (slot >= 0) {
      fn_->write_op(Op::SetLocal);
      fn_->write_byte(static_cast<std::uint8_t>(slot));
    } else {
      std::uint16_t g = fn_->add_global_name(a->name);
      fn_->write_op(Op::SetGlobal);
      emit_u16(fn_, g);
    }
    return;
  }
  if (auto* c = dynamic_cast<const CallExpr*>(expr)) {
    int slot = resolve_local(c->callee);
    if (slot >= 0) {
      fn_->write_op(Op::GetLocal);
      fn_->write_byte(static_cast<std::uint8_t>(slot));
    } else {
      std::uint16_t g = fn_->add_global_name(c->callee);
      fn_->write_op(Op::GetGlobal);
      emit_u16(fn_, g);
    }
    for (const auto& arg : c->arguments) compile_expr(arg.get());
    fn_->write_op(Op::Call);
    fn_->write_byte(static_cast<std::uint8_t>(c->arguments.size()));
    return;
  }
  throw std::runtime_error("unknown expression");
}

void Compiler::compile_stmt(const Stmt* stmt) {
  if (auto* p = dynamic_cast<const PrintStmt*>(stmt)) {
    compile_expr(p->expr.get());
    fn_->write_op(Op::Print);
    return;
  }
  if (auto* e = dynamic_cast<const ExprStmt*>(stmt)) {
    compile_expr(e->expr.get());
    fn_->write_op(Op::Pop);
    return;
  }
  if (auto* b = dynamic_cast<const BlockStmt*>(stmt)) {
    compile_block(b->statements);
    return;
  }
  if (auto* v = dynamic_cast<const VarStmt*>(stmt)) {
    if (v->initializer) {
      compile_expr(v->initializer.get());
    } else {
      fn_->write_op(Op::Nil);
    }
    if (is_global_context()) {
      std::uint16_t g = fn_->add_global_name(v->name);
      fn_->write_op(Op::DefineGlobal);
      emit_u16(fn_, g);
    } else {
      declare_local(v->name);
      int slot = resolve_local(v->name);
      fn_->write_op(Op::SetLocal);
      fn_->write_byte(static_cast<std::uint8_t>(slot));
      fn_->write_op(Op::Pop);
    }
    return;
  }
  if (auto* i = dynamic_cast<const IfStmt*>(stmt)) {
    compile_expr(i->condition.get());
    std::size_t jump_false = emit_jump(fn_, Op::JumpIfFalse);
    compile_stmt(i->then_branch.get());
    if (i->else_branch) {
      std::size_t jump_end = emit_jump(fn_, Op::Jump);
      patch_jump(fn_, jump_false, fn_->current_offset());
      compile_stmt(i->else_branch.get());
      patch_jump(fn_, jump_end, fn_->current_offset());
    } else {
      patch_jump(fn_, jump_false, fn_->current_offset());
    }
    return;
  }
  if (auto* w = dynamic_cast<const WhileStmt*>(stmt)) {
    std::size_t loop_start = fn_->current_offset();
    compile_expr(w->condition.get());
    std::size_t exit_jump = emit_jump(fn_, Op::JumpIfFalse);
    compile_stmt(w->body.get());
    emit_loop(fn_, loop_start);
    patch_jump(fn_, exit_jump, fn_->current_offset());
    return;
  }
  if (auto* r = dynamic_cast<const ReturnStmt*>(stmt)) {
    if (!in_function_) throw std::runtime_error("return outside function");
    if (r->value) {
      compile_expr(r->value.get());
    } else {
      fn_->write_op(Op::Nil);
    }
    fn_->write_op(Op::Return);
    return;
  }
  if (auto* f = dynamic_cast<const FuncStmt*>(stmt)) {
    compile_function(f);
    return;
  }
  throw std::runtime_error("unknown statement");
}

void Compiler::compile_function(const FuncStmt* func) {
  auto child = std::make_shared<FunctionObject>();
  child->name = func->name;
  child->arity = static_cast<int>(func->params.size());

  Compiler inner(child.get());
  inner.in_function_ = true;
  for (const auto& p : func->params) inner.declare_local(p);
  inner.compile_block(func->body->statements);
  inner.fn_->write_op(Op::Nil);
  inner.fn_->write_op(Op::Return);

  child->local_count = inner.max_locals();
  std::uint16_t c = to_u16(fn_->add_constant(Value::make_function(child)));
  fn_->write_op(Op::Constant);
  emit_u16(fn_, c);
  std::uint16_t g = fn_->add_global_name(func->name);
  fn_->write_op(Op::DefineGlobal);
  emit_u16(fn_, g);
}

}  // namespace

std::shared_ptr<FunctionObject> compile_program(const std::vector<std::unique_ptr<Stmt>>& program) {
  auto main_fn = std::make_shared<FunctionObject>();
  main_fn->name = "<main>";
  main_fn->arity = 0;

  Compiler compiler(main_fn.get());
  for (const auto& s : program) compiler.compile_stmt(s.get());

  main_fn->local_count = compiler.max_locals();
  main_fn->write_op(Op::Nil);
  main_fn->write_op(Op::Return);
  return main_fn;
}
