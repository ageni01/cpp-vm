#include "vm.h"
#include "opcode.h"
#include <iostream>
#include <stdexcept>

std::uint8_t Vm::read_byte(CallFrame& frame) {
  if (frame.ip >= frame.fn->code.size()) runtime_error("unexpected end of bytecode");
  return frame.fn->code[frame.ip++];
}

std::uint16_t Vm::read_u16(CallFrame& frame) {
  if (frame.ip + 1 >= frame.fn->code.size()) runtime_error("unexpected end of bytecode");
  std::uint8_t lo = frame.fn->code[frame.ip++];
  std::uint8_t hi = frame.fn->code[frame.ip++];
  return static_cast<std::uint16_t>(lo | (static_cast<std::uint16_t>(hi) << 8));
}

Value Vm::pop() {
  if (stack_.empty()) runtime_error("stack underflow");
  Value v = std::move(stack_.back());
  stack_.pop_back();
  return v;
}

Value Vm::peek(std::size_t distance) {
  if (stack_.size() <= distance) runtime_error("stack underflow");
  return stack_[stack_.size() - 1 - distance];
}

void Vm::push(Value v) { stack_.push_back(std::move(v)); }

void Vm::runtime_error(const std::string& msg) { throw std::runtime_error(msg); }

void Vm::run(std::shared_ptr<FunctionObject> main) {
  stack_.clear();
  frames_.clear();
  globals_.clear();

  stack_.assign(static_cast<std::size_t>(main->local_count), Value::make_nil());
  frames_.push_back(CallFrame{main.get(), 0, 0});

  while (!frames_.empty()) {
    CallFrame& frame = frames_.back();
    if (frame.ip >= frame.fn->code.size()) runtime_error("unexpected end of bytecode");

    Op op = static_cast<Op>(read_byte(frame));
    switch (op) {
      case Op::Constant: {
        std::uint16_t idx = read_u16(frame);
        if (idx >= frame.fn->constants.size()) runtime_error("bad constant index");
        push(frame.fn->constants[idx]);
        break;
      }
      case Op::Nil:
        push(Value::make_nil());
        break;
      case Op::True:
        push(Value::make_bool(true));
        break;
      case Op::False:
        push(Value::make_bool(false));
        break;
      case Op::Add: {
        Value b = pop();
        Value a = pop();
        if (a.kind == Value::Kind::Number && b.kind == Value::Kind::Number) {
          push(Value::make_number(std::get<double>(a.data) + std::get<double>(b.data)));
        } else if (a.kind == Value::Kind::String && b.kind == Value::Kind::String) {
          push(Value::make_string(std::get<std::string>(a.data) + std::get<std::string>(b.data)));
        } else {
          runtime_error("operands must be two numbers or two strings");
        }
        break;
      }
      case Op::Subtract: {
        Value b = pop();
        Value a = pop();
        if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number) {
          runtime_error("operands must be numbers");
        }
        push(Value::make_number(std::get<double>(a.data) - std::get<double>(b.data)));
        break;
      }
      case Op::Multiply: {
        Value b = pop();
        Value a = pop();
        if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number) {
          runtime_error("operands must be numbers");
        }
        push(Value::make_number(std::get<double>(a.data) * std::get<double>(b.data)));
        break;
      }
      case Op::Divide: {
        Value b = pop();
        Value a = pop();
        if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number) {
          runtime_error("operands must be numbers");
        }
        double denom = std::get<double>(b.data);
        if (denom == 0.0) runtime_error("division by zero");
        push(Value::make_number(std::get<double>(a.data) / denom));
        break;
      }
      case Op::Negate: {
        Value v = pop();
        if (v.kind != Value::Kind::Number) runtime_error("operand must be a number");
        push(Value::make_number(-std::get<double>(v.data)));
        break;
      }
      case Op::Not:
        push(Value::make_bool(!pop().is_truthy()));
        break;
      case Op::Equal: {
        Value b = pop();
        Value a = pop();
        push(Value::make_bool(values_equal(a, b)));
        break;
      }
      case Op::Greater: {
        Value b = pop();
        Value a = pop();
        if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number) {
          runtime_error("operands must be numbers");
        }
        push(Value::make_bool(std::get<double>(a.data) > std::get<double>(b.data)));
        break;
      }
      case Op::Less: {
        Value b = pop();
        Value a = pop();
        if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number) {
          runtime_error("operands must be numbers");
        }
        push(Value::make_bool(std::get<double>(a.data) < std::get<double>(b.data)));
        break;
      }
      case Op::And: {
        Value b = pop();
        Value a = pop();
        push(Value::make_bool(a.is_truthy() && b.is_truthy()));
        break;
      }
      case Op::Or: {
        Value b = pop();
        Value a = pop();
        push(Value::make_bool(a.is_truthy() || b.is_truthy()));
        break;
      }
      case Op::Print: {
        Value v = pop();
        std::cout << v.to_string() << '\n';
        break;
      }
      case Op::Pop:
        pop();
        break;
      case Op::DefineGlobal: {
        std::uint16_t name_idx = read_u16(frame);
        if (name_idx >= frame.fn->global_names.size()) runtime_error("bad global name index");
        const std::string& name = frame.fn->global_names[name_idx];
        globals_[name] = pop();
        break;
      }
      case Op::GetGlobal: {
        std::uint16_t name_idx = read_u16(frame);
        if (name_idx >= frame.fn->global_names.size()) runtime_error("bad global name index");
        const std::string& name = frame.fn->global_names[name_idx];
        auto it = globals_.find(name);
        if (it == globals_.end()) runtime_error("undefined global '" + name + "'");
        push(it->second);
        break;
      }
      case Op::SetGlobal: {
        std::uint16_t name_idx = read_u16(frame);
        if (name_idx >= frame.fn->global_names.size()) runtime_error("bad global name index");
        const std::string& name = frame.fn->global_names[name_idx];
        if (globals_.find(name) == globals_.end()) runtime_error("undefined global '" + name + "'");
        Value v = peek();
        globals_[name] = v;
        break;
      }
      case Op::GetLocal: {
        std::uint8_t slot = read_byte(frame);
        if (frame.stack_base + slot >= stack_.size()) runtime_error("bad local slot");
        push(stack_[frame.stack_base + static_cast<std::size_t>(slot)]);
        break;
      }
      case Op::SetLocal: {
        std::uint8_t slot = read_byte(frame);
        if (frame.stack_base + slot >= stack_.size()) runtime_error("bad local slot");
        Value v = pop();
        stack_[frame.stack_base + static_cast<std::size_t>(slot)] = v;
        push(std::move(v));
        break;
      }
      case Op::Jump: {
        std::uint16_t raw = read_u16(frame);
        std::int16_t offset = static_cast<std::int16_t>(raw);
        frame.ip = static_cast<std::size_t>(static_cast<std::int64_t>(frame.ip) + offset);
        break;
      }
      case Op::JumpIfFalse: {
        std::uint16_t raw = read_u16(frame);
        std::int16_t offset = static_cast<std::int16_t>(raw);
        Value cond = peek();
        if (!cond.is_truthy()) {
          pop();
          frame.ip = static_cast<std::size_t>(static_cast<std::int64_t>(frame.ip) + offset);
        } else {
          pop();
        }
        break;
      }
      case Op::Call: {
        std::uint8_t argc = read_byte(frame);
        if (stack_.size() < static_cast<std::size_t>(argc) + 1) runtime_error("stack underflow in call");
        std::vector<Value> argv(argc);
        for (int i = static_cast<int>(argc) - 1; i >= 0; --i) argv[static_cast<std::size_t>(i)] = pop();
        Value callee = pop();
        if (callee.kind != Value::Kind::Function) runtime_error("can only call functions");
        auto fn = std::get<std::shared_ptr<FunctionObject>>(callee.data);
        if (static_cast<int>(argc) != fn->arity) {
          runtime_error("wrong number of arguments for " + fn->name);
        }
        std::size_t base = stack_.size();
        stack_.resize(base + static_cast<std::size_t>(fn->local_count), Value::make_nil());
        for (int i = 0; i < argc; ++i) {
          stack_[base + static_cast<std::size_t>(i)] = std::move(argv[static_cast<std::size_t>(i)]);
        }
        frames_.push_back(CallFrame{fn.get(), 0, base});
        break;
      }
      case Op::Return: {
        Value result = pop();
        std::size_t base = frame.stack_base;
        stack_.resize(base);
        frames_.pop_back();
        if (!frames_.empty()) push(std::move(result));
        break;
      }
    }
  }
}
