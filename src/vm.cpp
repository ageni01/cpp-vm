// =============================================================================
// 虚拟机：按帧执行字节码；统一操作数栈 stack_ 兼存局部变量与临时值。
// 调用约定：栈顶起依次为最后一个实参 … 第一个实参、被调用的闭包/函数。
// =============================================================================
#include "vm.h"
#include "opcode.h"
#include "task_object.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

std::uint8_t Vm::read_byte(CallFrame &frame)
{
  if (frame.ip >= frame.fn()->code.size())
    runtime_error("unexpected end of bytecode");
  return frame.fn()->code[frame.ip++];
}

std::uint16_t Vm::read_u16(CallFrame &frame)
{
  if (frame.ip + 1 >= frame.fn()->code.size())
    runtime_error("unexpected end of bytecode");
  std::uint8_t lo = frame.fn()->code[frame.ip++];
  std::uint8_t hi = frame.fn()->code[frame.ip++];
  return static_cast<std::uint16_t>(lo | (static_cast<std::uint16_t>(hi) << 8));
}

Value Vm::pop()
{
  if (stack_.empty())
    runtime_error("stack underflow");
  Value v = std::move(stack_.back());
  stack_.pop_back();
  return v;
}

Value Vm::peek(std::size_t distance)
{
  if (stack_.size() <= distance)
    runtime_error("stack underflow");
  return stack_[stack_.size() - 1 - distance];
}

void Vm::push(Value v) { stack_.push_back(std::move(v)); }

void Vm::runtime_error(const std::string &msg) { throw std::runtime_error(msg); }

/// 同一栈槽只对应一个打开中的 UpvalueObject，供多个闭包共享。
std::shared_ptr<UpvalueObject> Vm::capture_upvalue(std::size_t stack_index)
{
  for (const auto &up : open_upvalues_)
  {
    if (!up->is_closed && up->stack_index == stack_index)
      return up;
  }
  auto up = std::make_shared<UpvalueObject>();
  up->stack_index = stack_index;
  open_upvalues_.push_back(up);
  return up;
}

/// 返回时把仍指向本帧局部区的打开 upvalue 全部「关闭」为拷贝到 closed。
void Vm::close_upvalues_for_return(const CallFrame &frame)
{
  const std::size_t base = frame.stack_base;
  const std::size_t cap = base + static_cast<std::size_t>(frame.fn()->local_count);
  for (auto it = open_upvalues_.begin(); it != open_upvalues_.end();)
  {
    const auto &up = *it;
    if (!up->is_closed && up->stack_index >= base && up->stack_index < cap)
    {
      if (up->stack_index >= stack_.size())
        runtime_error("bad upvalue slot");
      up->closed = stack_[up->stack_index];
      up->is_closed = true;
      it = open_upvalues_.erase(it);
    }
    else
    {
      ++it;
    }
  }
}

/// CloseUpvalue 指令：若栈顶槽有打开 upvalue 则先关闭再 pop，否则仅 pop。
void Vm::begin_closure_call(std::shared_ptr<ClosureObject> closure, std::vector<Value> argv)
{
  const int argc = static_cast<int>(argv.size());
  if (argc != closure->proto->arity)
  {
    runtime_error("wrong number of arguments for " + closure->proto->name);
  }
  const std::size_t base = stack_.size();
  stack_.resize(base + static_cast<std::size_t>(closure->proto->local_count), Value::make_nil());
  for (int i = 0; i < argc; ++i)
  {
    stack_[base + static_cast<std::size_t>(i)] = std::move(argv[static_cast<std::size_t>(i)]);
  }
  frames_.push_back(CallFrame{std::move(closure), 0, base});
}

void Vm::close_upvalue_at_top()
{
  if (stack_.empty())
    runtime_error("stack underflow");
  const std::size_t idx = stack_.size() - 1;
  for (auto it = open_upvalues_.begin(); it != open_upvalues_.end(); ++it)
  {
    const auto &up = *it;
    if (!up->is_closed && up->stack_index == idx)
    {
      up->closed = stack_[idx];
      up->is_closed = true;
      open_upvalues_.erase(it);
      pop();
      return;
    }
  }
  pop();
}

static double read_number_index(const Value &v)
{
  if (v.kind != Value::Kind::Number)
    throw std::runtime_error("array index must be a number");
  return std::get<double>(v.data);
}

void Vm::run(std::shared_ptr<FunctionObject> main)
{
  stack_.clear();
  frames_.clear();
  globals_.clear();
  open_upvalues_.clear();

  // 主脚本也包成闭包，与函数调用路径统一（无 upvalue）。
  auto main_closure = std::make_shared<ClosureObject>();
  main_closure->proto = std::move(main);

  stack_.assign(static_cast<std::size_t>(main_closure->proto->local_count), Value::make_nil());
  frames_.push_back(CallFrame{std::move(main_closure), 0, 0});

  // 取指—译码—执行循环，直到主函数 Return 后帧栈为空。
  while (!frames_.empty())
  {
    CallFrame &frame = frames_.back();
    if (frame.ip >= frame.fn()->code.size())
      runtime_error("unexpected end of bytecode");

    Op op = static_cast<Op>(read_byte(frame));
    switch (op)
    {
    // --- 常量与字面量 ---
    case Op::Constant:
    {
      std::uint16_t idx = read_u16(frame);
      if (idx >= frame.fn()->constants.size())
        runtime_error("bad constant index");
      push(frame.fn()->constants[idx]);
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
    // --- 算术与逻辑（栈顶在右操作数）---
    case Op::Add:
    {
      Value b = pop();
      Value a = pop();
      if (a.kind == Value::Kind::Number && b.kind == Value::Kind::Number)
      {
        push(Value::make_number(std::get<double>(a.data) + std::get<double>(b.data)));
      }
      else if (a.kind == Value::Kind::String && b.kind == Value::Kind::String)
      {
        push(Value::make_string(std::get<std::string>(a.data) + std::get<std::string>(b.data)));
      }
      else
      {
        runtime_error("operands must be two numbers or two strings");
      }
      break;
    }
    case Op::Subtract:
    {
      Value b = pop();
      Value a = pop();
      if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number)
      {
        runtime_error("operands must be numbers");
      }
      push(Value::make_number(std::get<double>(a.data) - std::get<double>(b.data)));
      break;
    }
    case Op::Multiply:
    {
      Value b = pop();
      Value a = pop();
      if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number)
      {
        runtime_error("operands must be numbers");
      }
      push(Value::make_number(std::get<double>(a.data) * std::get<double>(b.data)));
      break;
    }
    case Op::Divide:
    {
      Value b = pop();
      Value a = pop();
      if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number)
      {
        runtime_error("operands must be numbers");
      }
      double denom = std::get<double>(b.data);
      if (denom == 0.0)
        runtime_error("division by zero");
      push(Value::make_number(std::get<double>(a.data) / denom));
      break;
    }
    case Op::Negate:
    {
      Value v = pop();
      if (v.kind != Value::Kind::Number)
        runtime_error("operand must be a number");
      push(Value::make_number(-std::get<double>(v.data)));
      break;
    }
    case Op::Not:
      push(Value::make_bool(!pop().is_truthy()));
      break;
    case Op::Equal:
    {
      Value b = pop();
      Value a = pop();
      push(Value::make_bool(values_equal(a, b)));
      break;
    }
    case Op::Greater:
    {
      Value b = pop();
      Value a = pop();
      if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number)
      {
        runtime_error("operands must be numbers");
      }
      push(Value::make_bool(std::get<double>(a.data) > std::get<double>(b.data)));
      break;
    }
    case Op::Less:
    {
      Value b = pop();
      Value a = pop();
      if (a.kind != Value::Kind::Number || b.kind != Value::Kind::Number)
      {
        runtime_error("operands must be numbers");
      }
      push(Value::make_bool(std::get<double>(a.data) < std::get<double>(b.data)));
      break;
    }
    case Op::And:
    {
      Value b = pop();
      Value a = pop();
      push(Value::make_bool(a.is_truthy() && b.is_truthy()));
      break;
    }
    case Op::Or:
    {
      Value b = pop();
      Value a = pop();
      push(Value::make_bool(a.is_truthy() || b.is_truthy()));
      break;
    }
    case Op::Print:
    {
      Value v = pop();
      std::cout << v.to_string() << '\n';
      break;
    }
    case Op::Pop:
      pop();
      break;
    // --- 全局变量 ---
    case Op::DefineGlobal:
    {
      std::uint16_t name_idx = read_u16(frame);
      if (name_idx >= frame.fn()->global_names.size())
        runtime_error("bad global name index");
      const std::string &name = frame.fn()->global_names[name_idx];
      globals_[name] = pop();
      break;
    }
    case Op::GetGlobal:
    {
      std::uint16_t name_idx = read_u16(frame);
      if (name_idx >= frame.fn()->global_names.size())
        runtime_error("bad global name index");
      const std::string &name = frame.fn()->global_names[name_idx];
      auto it = globals_.find(name);
      if (it == globals_.end())
        runtime_error("undefined global '" + name + "'");
      push(it->second);
      break;
    }
    case Op::SetGlobal:
    {
      std::uint16_t name_idx = read_u16(frame);
      if (name_idx >= frame.fn()->global_names.size())
        runtime_error("bad global name index");
      const std::string &name = frame.fn()->global_names[name_idx];
      if (globals_.find(name) == globals_.end())
        runtime_error("undefined global '" + name + "'");
      Value v = peek();
      globals_[name] = v;
      break;
    }
    // --- 当前帧局部槽（相对 stack_base）---
    case Op::GetLocal:
    {
      std::uint8_t slot = read_byte(frame);
      if (frame.stack_base + slot >= stack_.size())
        runtime_error("bad local slot");
      push(stack_[frame.stack_base + static_cast<std::size_t>(slot)]);
      break;
    }
    case Op::SetLocal:
    {
      std::uint8_t slot = read_byte(frame);
      if (frame.stack_base + slot >= stack_.size())
        runtime_error("bad local slot");
      Value v = pop();
      stack_[frame.stack_base + static_cast<std::size_t>(slot)] = v;
      push(std::move(v));
      break;
    }
    // --- 闭包捕获的 upvalue ---
    case Op::GetUpvalue:
    {
      std::uint8_t slot = read_byte(frame);
      if (slot >= frame.closure->upvalues.size())
        runtime_error("bad upvalue index");
      const auto &up = frame.closure->upvalues[slot];
      if (up->is_closed)
      {
        push(up->closed);
      }
      else
      {
        if (up->stack_index >= stack_.size())
          runtime_error("bad upvalue stack index");
        push(stack_[up->stack_index]);
      }
      break;
    }
    case Op::SetUpvalue:
    {
      std::uint8_t slot = read_byte(frame);
      if (slot >= frame.closure->upvalues.size())
        runtime_error("bad upvalue index");
      Value v = pop();
      const auto &up = frame.closure->upvalues[slot];
      if (up->is_closed)
      {
        const_cast<std::shared_ptr<UpvalueObject> &>(up)->closed = v;
      }
      else
      {
        stack_[up->stack_index] = v;
      }
      push(std::move(v));
      break;
    }
    // --- 控制流 ---
    case Op::Jump:
    {
      std::uint16_t raw = read_u16(frame);
      std::int16_t offset = static_cast<std::int16_t>(raw);
      frame.ip = static_cast<std::size_t>(static_cast<std::int64_t>(frame.ip) + offset);
      break;
    }
    case Op::JumpIfFalse:
    {
      std::uint16_t raw = read_u16(frame);
      std::int16_t offset = static_cast<std::int16_t>(raw);
      Value cond = peek();
      if (!cond.is_truthy())
      {
        pop();
        frame.ip = static_cast<std::size_t>(static_cast<std::int64_t>(frame.ip) + offset);
      }
      else
      {
        pop();
      }
      break;
    }
    // --- 调用与返回 ---
    case Op::Call:
    {
      std::uint8_t argc = read_byte(frame);
      if (stack_.size() < static_cast<std::size_t>(argc) + 1)
        runtime_error("stack underflow in call");
      std::vector<Value> argv(argc);
      for (int i = static_cast<int>(argc) - 1; i >= 0; --i)
        argv[static_cast<std::size_t>(i)] = pop();
      Value callee = pop();
      std::shared_ptr<ClosureObject> closure;
      if (callee.kind == Value::Kind::Closure)
      {
        closure = std::get<std::shared_ptr<ClosureObject>>(callee.data);
      }
      else if (callee.kind == Value::Kind::Function)
      {
        auto fn = std::get<std::shared_ptr<FunctionObject>>(callee.data);
        closure = std::make_shared<ClosureObject>();
        closure->proto = fn;
      }
      else
      {
        runtime_error("can only call functions or closures");
      }
      if (closure->proto->is_async)
      {
        auto task = std::make_shared<TaskObject>();
        task->closure = std::move(closure);
        task->arguments = std::move(argv);
        push(Value::make_task(std::move(task)));
      }
      else
      {
        begin_closure_call(std::move(closure), std::move(argv));
      }
      break;
    }
    case Op::Await:
    {
      Value v = pop();
      if (v.kind == Value::Kind::Task)
      {
        auto task = std::get<std::shared_ptr<TaskObject>>(std::move(v.data));
        std::shared_ptr<ClosureObject> cl = task->closure;
        std::vector<Value> args = std::move(task->arguments);
        begin_closure_call(std::move(cl), std::move(args));
      }
      else
      {
        push(std::move(v));
      }
      break;
    }
    case Op::Return:
    { // 先弹返回值，再关 upvalue，再收缩栈与弹帧
      Value result = pop();
      close_upvalues_for_return(frame);
      std::size_t base = frame.stack_base;
      stack_.resize(base);
      frames_.pop_back();
      if (!frames_.empty())
        push(std::move(result));
      break;
    }
    // --- 构造闭包：按子函数描述符从当前帧/当前闭包捕获 upvalue ---
    case Op::Closure:
    {
      std::uint16_t idx = read_u16(frame);
      if (idx >= frame.fn()->constants.size())
        runtime_error("bad closure constant");
      Value proto_val = frame.fn()->constants[idx];
      if (proto_val.kind != Value::Kind::Function)
        runtime_error("closure expects function prototype");
      auto proto = std::get<std::shared_ptr<FunctionObject>>(proto_val.data);
      auto closure = std::make_shared<ClosureObject>();
      closure->proto = proto;
      for (const UpvalueDescriptor &desc : proto->upvalue_descriptors)
      {
        if (desc.is_local)
        {
          std::size_t abs = frame.stack_base + desc.index;
          closure->upvalues.push_back(capture_upvalue(abs));
        }
        else
        {
          if (desc.index >= frame.closure->upvalues.size())
            runtime_error("bad enclosing upvalue");
          closure->upvalues.push_back(frame.closure->upvalues[desc.index]);
        }
      }
      push(Value::make_closure(std::move(closure)));
      break;
    }
    case Op::CloseUpvalue:
      close_upvalue_at_top();
      break;
    // --- 数组 ---
    case Op::BuildArray:
    {
      std::uint16_t n = read_u16(frame);
      auto arr = std::make_shared<ArrayObject>();
      arr->elements.resize(n);
      for (int i = static_cast<int>(n) - 1; i >= 0; --i)
      {
        arr->elements[static_cast<std::size_t>(i)] = pop();
      }
      push(Value::make_array(std::move(arr)));
      break;
    }
    case Op::GetIndex:
    {
      Value idxv = pop();
      Value obj = pop();
      if (obj.kind != Value::Kind::Array)
        runtime_error("indexed object must be an array");
      double di = read_number_index(idxv);
      if (di < 0 || std::floor(di) != di)
        runtime_error("array index must be a non-negative integer");
      auto arr = std::get<std::shared_ptr<ArrayObject>>(obj.data);
      auto i = static_cast<std::size_t>(di);
      if (i >= arr->elements.size())
        runtime_error("array index out of bounds");
      push(arr->elements[i]);
      break;
    }
    case Op::SetIndex:
    {
      Value val = pop();
      Value idxv = pop();
      Value obj = pop();
      if (obj.kind != Value::Kind::Array)
        runtime_error("indexed object must be an array");
      double di = read_number_index(idxv);
      if (di < 0 || std::floor(di) != di)
        runtime_error("array index must be a non-negative integer");
      auto arr = std::get<std::shared_ptr<ArrayObject>>(obj.data);
      auto i = static_cast<std::size_t>(di);
      if (i >= arr->elements.size())
        runtime_error("array index out of bounds");
      arr->elements[i] = val;
      push(std::move(val));
      break;
    }
    default:
      runtime_error("unknown opcode");
    }
  }
}
