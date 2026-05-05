// Value 的展示与相等判定（含数组逐元素比较）。

#include "value.h"
#include "chunk.h"
#include "closure_object.h"
#include "task_object.h"
#include <sstream>

std::string Value::to_string() const {
  switch (kind) {
    case Kind::Nil:
      return "nil";
    case Kind::Number: {
      std::ostringstream oss;
      oss << std::get<double>(data);
      return oss.str();
    }
    case Kind::Bool:
      return std::get<bool>(data) ? "true" : "false";
    case Kind::String:
      return std::get<std::string>(data);
    case Kind::Function: {
      const auto& fn = *std::get<std::shared_ptr<FunctionObject>>(data);
      return "<fn " + fn.name + ">";
    }
    case Kind::Closure: {
      const auto& cl = *std::get<std::shared_ptr<ClosureObject>>(data);
      return "<closure " + cl.proto->name + ">";
    }
    case Kind::Array: {
      const auto& arr = *std::get<std::shared_ptr<ArrayObject>>(data);
      std::ostringstream oss;
      oss << '[';
      for (std::size_t i = 0; i < arr.elements.size(); ++i) {
        if (i) oss << ", ";
        oss << arr.elements[i].to_string();
      }
      oss << ']';
      return oss.str();
    }
    case Kind::Task: {
      const auto& t = *std::get<std::shared_ptr<TaskObject>>(data);
      return "<task " + t.closure->proto->name + ">";
    }
  }
  return "?";
}

bool values_equal(const Value& a, const Value& b) {
  if (a.kind != b.kind) return false;
  switch (a.kind) {
    case Value::Kind::Nil:
      return true;
    case Value::Kind::Number:
      return std::get<double>(a.data) == std::get<double>(b.data);
    case Value::Kind::Bool:
      return std::get<bool>(a.data) == std::get<bool>(b.data);
    case Value::Kind::String:
      return std::get<std::string>(a.data) == std::get<std::string>(b.data);
    case Value::Kind::Function:
      return std::get<std::shared_ptr<FunctionObject>>(a.data) ==
             std::get<std::shared_ptr<FunctionObject>>(b.data);
    case Value::Kind::Closure:
      return std::get<std::shared_ptr<ClosureObject>>(a.data) ==
             std::get<std::shared_ptr<ClosureObject>>(b.data);
    case Value::Kind::Array: {
      const auto& ax = *std::get<std::shared_ptr<ArrayObject>>(a.data);
      const auto& bx = *std::get<std::shared_ptr<ArrayObject>>(b.data);
      if (ax.elements.size() != bx.elements.size()) return false;
      for (std::size_t i = 0; i < ax.elements.size(); ++i) {
        if (!values_equal(ax.elements[i], bx.elements[i])) return false;
      }
      return true;
    }
    case Value::Kind::Task:
      return std::get<std::shared_ptr<TaskObject>>(a.data) == std::get<std::shared_ptr<TaskObject>>(b.data);
  }
  return false;
}
