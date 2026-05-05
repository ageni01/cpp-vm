#pragma once

// =============================================================================
// 运行时值（Value）：虚拟机栈、全局表、常量池里统一存放的数据形态。
// Function = 仅原型；Closure = 原型 + 已绑定的 upvalue，可被调用。
// =============================================================================

#include <memory>
#include <string>
#include <variant>
#include <vector>

struct FunctionObject;
struct ClosureObject;
struct ArrayObject;
struct TaskObject;

struct Value {
  enum class Kind { Nil, Number, Bool, String, Function, Closure, Array, Task } kind{Kind::Nil};
  std::variant<std::monostate, double, bool, std::string, std::shared_ptr<FunctionObject>, std::shared_ptr<ClosureObject>,
               std::shared_ptr<ArrayObject>, std::shared_ptr<TaskObject>>
      data{};

  static Value make_nil() {
    Value v;
    v.kind = Kind::Nil;
    v.data = std::monostate{};
    return v;
  }
  static Value make_number(double n) {
    Value v;
    v.kind = Kind::Number;
    v.data = n;
    return v;
  }
  static Value make_bool(bool b) {
    Value v;
    v.kind = Kind::Bool;
    v.data = b;
    return v;
  }
  static Value make_string(std::string s) {
    Value v;
    v.kind = Kind::String;
    v.data = std::move(s);
    return v;
  }
  /// 编译期放入常量池的「函数原型」，执行 Closure 指令时再包成闭包。
  static Value make_function(std::shared_ptr<FunctionObject> fn) {
    Value v;
    v.kind = Kind::Function;
    v.data = std::move(fn);
    return v;
  }
  static Value make_closure(std::shared_ptr<ClosureObject> c) {
    Value v;
    v.kind = Kind::Closure;
    v.data = std::move(c);
    return v;
  }
  static Value make_array(std::shared_ptr<ArrayObject> a) {
    Value v;
    v.kind = Kind::Array;
    v.data = std::move(a);
    return v;
  }
  static Value make_task(std::shared_ptr<TaskObject> t) {
    Value v;
    v.kind = Kind::Task;
    v.data = std::move(t);
    return v;
  }

  /// 用于 if/while/JumpIfFalse：nil 与 false 为假，其余为真。
  bool is_truthy() const {
    switch (kind) {
      case Kind::Nil:
        return false;
      case Kind::Bool:
        return std::get<bool>(data);
      case Kind::Number:
        return std::get<double>(data) != 0.0;
      case Kind::String:
        return !std::get<std::string>(data).empty();
      case Kind::Function:
      case Kind::Closure:
        return true;
      case Kind::Array:
        return true;
      case Kind::Task:
        return true;
    }
    return false;
  }

  std::string to_string() const;
};

/// 数组在堆上，多份 Value 可共享同一 ArrayObject（下标写入即共享可见）。
struct ArrayObject {
  std::vector<Value> elements;
};

bool values_equal(const Value& a, const Value& b);
