// =============================================================================
// 编译器实现：AST → 字节码。
// 局部槽：每个 declare_local 占唯一 slot；begin_scope/end_scope 只收缩名字表不回收 slot。
// 闭包：子函数对父层名字的引用解析为 upvalue，写入子 FunctionObject::upvalue_descriptors。
// =============================================================================
#include "compiler.h"
#include "opcode.h"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace {

/// 常量池下标等强制落在 u16 范围内。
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

/// 写入 jmp 占位（u16 为 0），返回占位在 code 中的起始偏移，供之后 patch_jump。
std::size_t emit_jump(FunctionObject* fn, Op op) {
  fn->write_op(op);
  std::size_t off = fn->current_offset();
  fn->write_u16(0);
  return off;
}

/// 将 target_ip 相对「占位 u16 之后」的 ip 的偏移写回占位处。
void patch_jump(FunctionObject* fn, std::size_t offset_u16, std::size_t target_ip) {
  int next = static_cast<int>(offset_u16 + 2);
  int rel = static_cast<int>(target_ip) - next;
  if (rel < std::numeric_limits<std::int16_t>::min() || rel > std::numeric_limits<std::int16_t>::max()) {
    throw std::runtime_error("jump offset too large");
  }
  fn->patch_jump(offset_u16, static_cast<std::uint16_t>(static_cast<std::int16_t>(rel)));
}

/// 无条件向后跳（用于 while/for 回到循环头）。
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

/// 编译期记录的局部符号：所在块深度、固定槽号、是否被内层闭包捕获。
struct LocalEntry {
  std::string name;
  int depth{0};
  int slot{0};
  bool captured{false};
};

/// 每个正在编译的函数对应一个 Compiler；内层函数通过 enclosing_ 解析 upvalue。
class Compiler {
 public:
  Compiler(Compiler* enclosing, FunctionObject* fn) : enclosing_(enclosing), fn_(fn), in_function_(false) {}

  void compile_block(const std::vector<std::unique_ptr<Stmt>>& stmts) {
    begin_scope();
    for (const auto& s : stmts) compile_stmt(s.get());
    end_scope();
  }

  void compile_stmt(const Stmt* stmt);
  void compile_expr(const Expr* expr);

  void declare_local(const std::string& name) {
    locals_.push_back(LocalEntry{name, scope_depth_, next_slot_++, false});
    max_slots_ = std::max(max_slots_, next_slot_);
  }

  void begin_scope() { scope_depth_++; }

  void end_scope() {
    while (!locals_.empty() && locals_.back().depth == scope_depth_) {
      locals_.pop_back();
    }
    scope_depth_--;
  }

  int resolve_local(const std::string& name) const {
    for (int i = static_cast<int>(locals_.size()) - 1; i >= 0; --i) {
      if (locals_[static_cast<std::size_t>(i)].name == name) return locals_[static_cast<std::size_t>(i)].slot;
    }
    return -1;
  }

  int max_slots() const { return max_slots_; }

 private:
  Compiler* enclosing_{nullptr};
  FunctionObject* fn_{};
  std::vector<LocalEntry> locals_;
  int scope_depth_{0};
  int next_slot_{0};
  int max_slots_{0};
  bool in_function_{false};

  void compile_function(const FuncStmt* func);
  /// 顶层脚本且未进入任何块：此处的 let 生成 DefineGlobal。
  bool is_global_context() const { return scope_depth_ == 0 && !in_function_; }

  void emit_binary_op(TokenKind op);
  int resolve_upvalue(const std::string& name);
  int add_upvalue(bool is_local, std::uint8_t index);
  void mark_local_captured(int slot);
};

void Compiler::mark_local_captured(int slot) {
  if (!enclosing_) return;
  for (auto& loc : enclosing_->locals_) {
    if (loc.slot == slot) {
      loc.captured = true;
      return;
    }
  }
}

int Compiler::add_upvalue(bool is_local, std::uint8_t index) {
  for (std::size_t i = 0; i < fn_->upvalue_descriptors.size(); ++i) {
    const UpvalueDescriptor& d = fn_->upvalue_descriptors[i];
    if (d.is_local == is_local && d.index == index) return static_cast<int>(i);
  }
  fn_->upvalue_descriptors.push_back(UpvalueDescriptor{index, is_local});
  if (fn_->upvalue_descriptors.size() > 255) throw std::runtime_error("too many upvalues");
  return static_cast<int>(fn_->upvalue_descriptors.size() - 1);
}

/// 在当前函数的「直接外层」里找 name：先外层局部，再外层的 upvalue，转成当前函数的 upvalue 下标。
int Compiler::resolve_upvalue(const std::string& name) {
  if (!enclosing_) return -1;
  int local = enclosing_->resolve_local(name);
  if (local != -1) {
    enclosing_->mark_local_captured(local);
    return add_upvalue(true, static_cast<std::uint8_t>(local));
  }
  int up = enclosing_->resolve_upvalue(name);
  if (up != -1) return add_upvalue(false, static_cast<std::uint8_t>(up));
  return -1;
}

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
  // ---- 字面量 ----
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
  // ---- 变量读取：本帧局部 > 闭包 upvalue > 全局 ----
  if (auto* name = dynamic_cast<const NameExpr*>(expr)) {
    int slot = resolve_local(name->name);
    if (slot >= 0) {
      fn_->write_op(Op::GetLocal);
      fn_->write_byte(static_cast<std::uint8_t>(slot));
      return;
    }
    int up = resolve_upvalue(name->name);
    if (up >= 0) {
      fn_->write_op(Op::GetUpvalue);
      fn_->write_byte(static_cast<std::uint8_t>(up));
      return;
    }
    std::uint16_t g = fn_->add_global_name(name->name);
    fn_->write_op(Op::GetGlobal);
    emit_u16(fn_, g);
    return;
  }
  if (auto* g = dynamic_cast<const GroupExpr*>(expr)) {
    compile_expr(g->inner.get());
    return;
  }
  if (auto* aw = dynamic_cast<const AwaitExpr*>(expr)) {
    compile_expr(aw->inner.get());
    fn_->write_op(Op::Await);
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
      return;
    }
    int up = resolve_upvalue(a->name);
    if (up >= 0) {
      fn_->write_op(Op::SetUpvalue);
      fn_->write_byte(static_cast<std::uint8_t>(up));
      return;
    }
    std::uint16_t g = fn_->add_global_name(a->name);
    fn_->write_op(Op::SetGlobal);
    emit_u16(fn_, g);
    return;
  }
  // ---- 下标赋值：栈顶必须是 value，故求值顺序 object、index、value ----
  if (auto* ai = dynamic_cast<const AssignIndexExpr*>(expr)) {
    compile_expr(ai->object.get());
    compile_expr(ai->index.get());
    compile_expr(ai->value.get());
    fn_->write_op(Op::SetIndex);
    return;
  }
  if (auto* ix = dynamic_cast<const IndexExpr*>(expr)) {
    compile_expr(ix->object.get());
    compile_expr(ix->index.get());
    fn_->write_op(Op::GetIndex);
    return;
  }
  if (auto* arr = dynamic_cast<const ArrayExpr*>(expr)) {
    for (const auto& el : arr->elements) compile_expr(el.get());
    fn_->write_op(Op::BuildArray);
    emit_u16(fn_, to_u16(arr->elements.size()));
    return;
  }
  if (auto* c = dynamic_cast<const CallExpr*>(expr)) {
    int slot = resolve_local(c->callee);
    if (slot >= 0) {
      fn_->write_op(Op::GetLocal);
      fn_->write_byte(static_cast<std::uint8_t>(slot));
    } else {
      int up = resolve_upvalue(c->callee);
      if (up >= 0) {
        fn_->write_op(Op::GetUpvalue);
        fn_->write_byte(static_cast<std::uint8_t>(up));
      } else {
        std::uint16_t g = fn_->add_global_name(c->callee);
        fn_->write_op(Op::GetGlobal);
        emit_u16(fn_, g);
      }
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
  // for(init; cond; inc) body  → init; L: cond? JIF exit; body; inc; jmp L; exit:
  if (auto* f = dynamic_cast<const ForStmt*>(stmt)) {
    if (f->initializer) compile_stmt(f->initializer.get());
    std::size_t loop_start = fn_->current_offset();
    std::size_t exit_jump = 0;
    bool has_exit = false;
    if (f->condition) {
      compile_expr(f->condition.get());
      exit_jump = emit_jump(fn_, Op::JumpIfFalse);
      has_exit = true;
    }
    compile_stmt(f->body.get());
    if (f->increment) {
      compile_expr(f->increment.get());
      fn_->write_op(Op::Pop);
    }
    emit_loop(fn_, loop_start);
    if (has_exit) patch_jump(fn_, exit_jump, fn_->current_offset());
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
  if (auto* func = dynamic_cast<const FuncStmt*>(stmt)) {
    compile_function(func);
    return;
  }
  throw std::runtime_error("unknown statement");
}

/// 先编译子函数体到 child，再把原型放进常量池并 emit Closure（运行时捕获 upvalue）。
void Compiler::compile_function(const FuncStmt* func) {
  auto child = std::make_shared<FunctionObject>();
  child->name = func->name;
  child->arity = static_cast<int>(func->params.size());
  child->is_async = func->is_async;

  if (!is_global_context()) {
    declare_local(func->name);
  }

  Compiler inner(this, child.get());
  inner.in_function_ = true;
  for (const auto& p : func->params) inner.declare_local(p);
  inner.compile_block(func->body->statements);
  inner.fn_->write_op(Op::Nil);
  inner.fn_->write_op(Op::Return);

  child->local_count = inner.max_slots();
  std::uint16_t cidx = to_u16(fn_->add_constant(Value::make_function(child)));
  fn_->write_op(Op::Closure);
  emit_u16(fn_, cidx);

  if (is_global_context()) {
    std::uint16_t g = fn_->add_global_name(func->name);
    fn_->write_op(Op::DefineGlobal);
    emit_u16(fn_, g);
  } else {
    int slot = resolve_local(func->name);
    fn_->write_op(Op::SetLocal);
    fn_->write_byte(static_cast<std::uint8_t>(slot));
    fn_->write_op(Op::Pop);
  }
}

}  // namespace

/// 整个脚本对应一个 <main> 函数对象，无外层 Compiler（enclosing 为 nullptr）。
std::shared_ptr<FunctionObject> compile_program(const std::vector<std::unique_ptr<Stmt>>& program) {
  auto main_fn = std::make_shared<FunctionObject>();
  main_fn->name = "<main>";
  main_fn->arity = 0;

  Compiler compiler(nullptr, main_fn.get());
  for (const auto& s : program) compiler.compile_stmt(s.get());

  main_fn->local_count = compiler.max_slots();
  main_fn->write_op(Op::Nil);
  main_fn->write_op(Op::Return);
  return main_fn;
}
